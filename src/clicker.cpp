#include "app.h"

#include <thread>
#include <chrono>
#include <cmath>
#include <algorithm>

std::atomic<bool> g_running    {true};
std::atomic<bool> g_clicking   {false};
std::atomic<int>  g_cps_target {100};
std::atomic<int>  g_actual_cps {0};
std::atomic<int>  g_hotkey     {VK_F6};
std::atomic<bool> g_capturing        {false};
std::atomic<bool> g_skip_next_hotkey {false};
std::atomic<bool> g_paused_by_hover  {false};
std::atomic<int>  g_mouse_btn  {0};
std::atomic<bool> g_jitter     {true};
std::atomic<int>  g_jitter_pct {5};

void ClickerThread()
{
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);

    LARGE_INTEGER freq;
    QueryPerformanceFrequency(&freq);

    LARGE_INTEGER seed_qi; QueryPerformanceCounter(&seed_qi);
    unsigned long long xr = (unsigned long long)seed_qi.QuadPart ^ 0xDEADBEEFCAFEULL;
    auto rng64 = [&]() -> unsigned long long {
        xr ^= xr << 13; xr ^= xr >> 7; xr ^= xr << 17; return xr;
    };
    auto rndf = [&]() -> double {
        return (double)(rng64() >> 11) * (1.0 / (double)(1ULL << 53));
    };
    bool   bm_has_spare = false;
    double bm_spare     = 0.0;
    auto gauss = [&]() -> double {
        if (bm_has_spare) { bm_has_spare = false; return bm_spare; }
        double u, v, s;
        do { u = rndf()*2.0-1.0; v = rndf()*2.0-1.0; s = u*u+v*v; }
        while (s >= 1.0 || s == 0.0);
        double m = std::sqrt(-2.0 * std::log(s) / s);
        bm_spare     = v * m; bm_has_spare = true;
        return u * m;
    };

    // slow sine wobble on top of the gaussian noise, adding low-frequency variation to the interval distribution
    double drift_phase    = rndf() * 6.283;
    double drift_speed    = 0.008 + rndf()*0.006;
    double drift_amp      = 0.012;
    int    clicks_since_reset = 0;

    int  count     = 0;
    auto sec_start = std::chrono::steady_clock::now();

    while (g_running.load(std::memory_order_relaxed))
    {
        if (!g_clicking.load(std::memory_order_relaxed) ||
             g_paused_by_hover.load(std::memory_order_relaxed))
        {
            Sleep(1);
            count             = 0;
            clicks_since_reset = 0;
            sec_start         = std::chrono::steady_clock::now();
            g_actual_cps.store(0, std::memory_order_relaxed);
            drift_phase = rndf() * 6.283;
            drift_speed = 0.008 + rndf()*0.006;
            continue;
        }

        const int  target = g_cps_target.load(std::memory_order_relaxed);
        const bool jitter = g_jitter.load(std::memory_order_relaxed);
        const int  jpct   = g_jitter_pct.load(std::memory_order_relaxed);

        double base_ms = 1000.0 / (double)target;

        if (jitter && jpct > 0)
        {
            double sigma = base_ms * (jpct / 100.0);
            double g     = gauss();
            // soften the far tails instead of hard clamping, so the distribution keeps a smooth falloff
            if (g >  2.5) g =  2.5 + (g -  2.5) * 0.2;
            if (g < -2.5) g = -2.5 + (g + 2.5) * 0.2;
            double interval = base_ms + g * sigma;

            drift_phase += drift_speed;
            double drift  = std::sin(drift_phase) * drift_amp * base_ms;
            interval     += drift;

            if (target <= 25 && (rng64() % 180) == 0)
                interval += 15.0 + rndf() * 30.0;

            if (interval < 1.0) interval = 1.0;
            base_ms = interval;
        }

        long long base_ticks = (long long)(base_ms * (double)freq.QuadPart / 1000.0);
        if (base_ticks < 1) base_ticks = 1;

        long long hold_ticks = 0;
        if (jitter && target <= 80)
        {
            double max_hold_ms = std::min(base_ms * 0.35, 55.0);
            double hold_ms     = 8.0 + rndf() * (max_hold_ms - 8.0);
            hold_ticks = (long long)(hold_ms * (double)freq.QuadPart / 1000.0);
        }

        DWORD dn, up;
        switch (g_mouse_btn.load(std::memory_order_relaxed))
        {
        case 1:  dn = MOUSEEVENTF_RIGHTDOWN;  up = MOUSEEVENTF_RIGHTUP;  break;
        case 2:  dn = MOUSEEVENTF_MIDDLEDOWN; up = MOUSEEVENTF_MIDDLEUP; break;
        default: dn = MOUSEEVENTF_LEFTDOWN;   up = MOUSEEVENTF_LEFTUP;   break;
        }

        INPUT inp_dn = {}; inp_dn.type = INPUT_MOUSE; inp_dn.mi.dwFlags = dn;
        INPUT inp_up = {}; inp_up.type = INPUT_MOUSE; inp_up.mi.dwFlags = up;

        LARGE_INTEGER t0;
        QueryPerformanceCounter(&t0);
        SendInput(1, &inp_dn, sizeof(INPUT));

        if (hold_ticks > 0)
        {
            const long long hold_end = t0.QuadPart + hold_ticks;
            LARGE_INTEGER th;
            do {
                QueryPerformanceCounter(&th);
                if (hold_end - th.QuadPart > freq.QuadPart / 2000LL) Sleep(0);
            } while (th.QuadPart < hold_end);
        }

        SendInput(1, &inp_up, sizeof(INPUT));
        ++count;
        ++clicks_since_reset;

        auto now_tp = std::chrono::steady_clock::now();
        auto ms_elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                              now_tp - sec_start).count();
        if (ms_elapsed >= 1000)
        {
            g_actual_cps.store(count, std::memory_order_relaxed);
            count     = 0;
            sec_start = now_tp;
        }

        // Sleep() only has ~1ms resolution at best, which wrecks timing at 500+ cps.
        // So this spins on QPC and only yields (Sleep(0)) while there's >0.5ms left.
        const long long target_tick = t0.QuadPart + base_ticks;
        LARGE_INTEGER tnow;
        do {
            QueryPerformanceCounter(&tnow);
            if (target_tick - tnow.QuadPart > freq.QuadPart / 2000LL)
                Sleep(0);
        } while (tnow.QuadPart < target_tick);
    }
}

// polling GetAsyncKeyState instead of RegisterHotKey so any key works
// and no need to re-register every time the user rebinds
void HotkeyThread()
{
    while (g_running.load(std::memory_order_relaxed))
    {
        if (g_capturing.load(std::memory_order_relaxed)) { Sleep(10); continue; }

        const int key = g_hotkey.load(std::memory_order_relaxed);

        // the key used for rebinding is still held for a moment, without this it would toggle instantly
        if (g_skip_next_hotkey.load(std::memory_order_relaxed))
        {
            if (GetAsyncKeyState(key) & 0x8000) { Sleep(5); continue; }
            g_skip_next_hotkey.store(false, std::memory_order_relaxed);
            Sleep(10);
            continue;
        }

        if (GetAsyncKeyState(key) & 0x8000)
        {
            g_clicking.store(!g_clicking.load(std::memory_order_relaxed),
                             std::memory_order_relaxed);
            while (g_running.load(std::memory_order_relaxed) &&
                   (GetAsyncKeyState(key) & 0x8000))
                Sleep(5);
        }
        Sleep(10);
    }
}

#include "app.h"

#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"

#include <thread>
#include <chrono>
#include <cmath>
#include <algorithm>
#include <cstdio>
#include <string>

HWND g_hwnd = nullptr;

static constexpr int kHist = 96;
static float g_hist[kHist] = {};
static int   g_hist_i = 0;

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int)
{
    EnableDpiAwareness();
    g_dpi = GetWindowDpi(nullptr);
    g_ui  = UiScaleForDpi(g_dpi);

    timeBeginPeriod(1);
    SetPriorityClass(GetCurrentProcess(), HIGH_PRIORITY_CLASS);

    WNDCLASSEXW wc    = {};
    wc.cbSize         = sizeof(wc);
    wc.style          = CS_CLASSDC;
    wc.lpfnWndProc    = WndProc;
    wc.hInstance      = hInst;
    wc.hCursor        = LoadCursor(nullptr, IDC_ARROW);
    wc.hIcon          = LoadIconW(hInst, MAKEINTRESOURCEW(1));
    wc.hIconSm        = LoadIconW(hInst, MAKEINTRESOURCEW(1));
    wc.lpszClassName  = L"InfluClick";
    RegisterClassExW(&wc);

    const SIZE outer = CalcOuterSize();

    HWND hwnd = CreateWindowExW(
        kWinExStyle,
        wc.lpszClassName,
        L"InfluClick",
        kWinStyle,
        CW_USEDEFAULT, CW_USEDEFAULT,
        outer.cx, outer.cy,
        nullptr, nullptr, hInst, nullptr);

    // with CW_USEDEFAULT the window can land on a secondary monitor with a different dpi
    {
        UINT wdpi = GetWindowDpi(hwnd);
        if (wdpi != g_dpi)
        {
            g_dpi = wdpi;
            g_ui  = UiScaleForDpi(g_dpi);
            ApplyWindowSize(hwnd, nullptr);
        }
    }

    {
        // attribute 20 is the official one, 19 is the same thing on pre-20H1 builds
        BOOL dm = TRUE;
        if (FAILED(DwmSetWindowAttribute(hwnd, 20, &dm, sizeof(dm))))
            DwmSetWindowAttribute(hwnd, 19, &dm, sizeof(dm));
    }

    if (!InitDX11(hwnd))
    {
        MessageBoxW(hwnd, L"DirectX 11 init failed.", L"InfluClick", MB_ICONERROR);
        DestroyWindow(hwnd);
        UnregisterClassW(wc.lpszClassName, hInst);
        timeEndPeriod(1);
        return 1;
    }

    ShowWindow(hwnd, SW_SHOWDEFAULT);
    UpdateWindow(hwnd);
    g_hwnd = hwnd;

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.IniFilename   = nullptr;

    ImGui_ImplWin32_Init(hwnd);
    if (!ImGui_ImplDX11_Init(g_dev, g_ctx))
    {
        Log("ImGui_ImplDX11_Init failed");
        MessageBoxW(hwnd, L"ImGui DX11 init failed. See influclick_log.txt.", L"InfluClick", MB_ICONERROR);
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
        ShutdownDX11();
        DestroyWindow(hwnd);
        UnregisterClassW(wc.lpszClassName, hInst);
        timeEndPeriod(1);
        return 1;
    }
    Log("ImGui init OK, dpi %u, ui scale %.2f", g_dpi, g_ui);
    if (!g_rtv) Log("WARNING: render target view is null");

    std::thread t_click(ClickerThread);
    std::thread t_hotkey(HotkeyThread);

    int  ui_cps    = 100;
    int  ui_mbtn   = 0;
    bool ui_jitter = true;
    int  ui_jpct   = 5;
    bool wait_key       = false;
    int  wait_key_frames = 0;

    auto last_hist = std::chrono::steady_clock::now();
    const float CLR[4] = {0.035f, 0.035f, 0.060f, 1.f};

    MSG  msg  = {};
    bool done = false;
    while (!done)
    {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
        {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
            if (msg.message == WM_QUIT) done = true;
        }
        if (done) break;

        if (g_rebuild_ui)
        {
            RebuildUI();
            g_rebuild_ui = false;
        }

        auto now_tp = std::chrono::steady_clock::now();
        if (std::chrono::duration_cast<std::chrono::milliseconds>(
                now_tp - last_hist).count() >= 250)
        {
            g_hist[g_hist_i] = (float)g_actual_cps.load(std::memory_order_relaxed);
            g_hist_i = (g_hist_i + 1) % kHist;
            last_hist = now_tp;
        }

        // without this the clicker would hammer its own buttons whenever you move the mouse over the window
        {
            POINT pt; GetCursorPos(&pt);
            HWND hovered = WindowFromPoint(pt);
            bool on_app  = (hovered == g_hwnd || IsChild(g_hwnd, hovered));
            g_paused_by_hover.store(on_app, std::memory_order_relaxed);
        }

        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        const bool  clicking    = g_clicking.load(std::memory_order_relaxed);
        const bool  hover_pause = g_paused_by_hover.load(std::memory_order_relaxed);
        const int   acps     = g_actual_cps.load(std::memory_order_relaxed);
        const float t        = (float)ImGui::GetTime();

        ImGui::SetNextWindowPos({0, 0});
        ImGui::SetNextWindowSize(io.DisplaySize);
        ImGui::Begin("##root", nullptr,
            ImGuiWindowFlags_NoTitleBar   | ImGuiWindowFlags_NoResize  |
            ImGuiWindowFlags_NoScrollbar  | ImGuiWindowFlags_NoMove    |
            ImGuiWindowFlags_NoBringToFrontOnFocus);

        const float WW   = ImGui::GetWindowWidth();
        const float PAD  = ImGui::GetStyle().WindowPadding.x;
        const float FULL = WW - PAD * 2.f;
        const float SP   = ImGui::GetStyle().ItemSpacing.x;
        const float FPX  = ImGui::GetStyle().FramePadding.x;

        auto SectionHeader = [](const char* s) {
            ImGui::Spacing();
            ImGui::TextColored({0.55f, 0.70f, 0.88f, 1.f}, "%s", s);
        };

        {
            float pulse = 0.55f + 0.45f*(float)std::sin(t * 1.4f);
            ImVec4 titleCol = clicking
                ? ImVec4(0.f, pulse, pulse * 0.88f, 1.f)
                : ImVec4(0.55f, 0.65f, 0.82f, 1.f);
            ImGui::TextColored(titleCol, "InfluClick v2");

            const char* statusText = (clicking && hover_pause) ? "PAUSED"
                                   : clicking                  ? "ACTIVE"
                                                               : "STOPPED";
            float sw = ImGui::CalcTextSize(statusText).x + S(22.f);
            ImGui::SameLine(WW - PAD - sw);

            float sp2 = 0.40f + 0.24f*(float)std::sin(t * 3.2f);
            ImVec4 pillBg = (clicking && hover_pause)
                ? ImVec4(0.40f, 0.28f, 0.00f, 0.55f)
                : clicking
                ? ImVec4(0.f, sp2*0.55f, sp2*0.48f, 0.36f)
                : ImVec4(0.09f, 0.09f, 0.16f, 1.f);
            ImVec4 pillFg = (clicking && hover_pause)
                ? ImVec4(1.f, 0.80f, 0.20f, 1.f)
                : clicking
                ? ImVec4(0.f, 0.95f, 1.f, 1.f)
                : ImVec4(0.32f, 0.40f, 0.55f, 1.f);

            ImGui::PushStyleColor(ImGuiCol_Button,        pillBg);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, pillBg);
            ImGui::PushStyleColor(ImGuiCol_ButtonActive,  pillBg);
            ImGui::PushStyleColor(ImGuiCol_Text,          pillFg);
            ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, S(20.f));
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {S(9.f), S(3.f)});
            ImGui::Button(statusText, {sw, 0.f});
            ImGui::PopStyleVar();
            ImGui::PopStyleVar();
            ImGui::PopStyleColor(4);
        }

        ImGui::Separator();
        ImGui::Spacing();

        {
            // measure the real text instead of hardcoding, fallback fonts are wider and would overlap the graph
            const float bigW  = ImGui::CalcTextSize("1000").x;
            const float liveW = ImGui::CalcTextSize("CPS (live)").x;
            const float tgtW  = ImGui::CalcTextSize("Target:  1000").x;
            const float leftW = std::max({S(92.f), bigW, liveW, tgtW}) + SP * 1.5f;

            ImGui::BeginGroup();
            {
                char num[16];
                std::snprintf(num, sizeof(num), "%d", acps);
                ImGui::TextColored({0.f, 0.94f, 1.f, 1.f}, "%s", num);
                ImGui::TextColored({0.38f, 0.50f, 0.66f, 1.f}, "CPS (live)");
                ImGui::Spacing();
                char tgt[24];
                std::snprintf(tgt, sizeof(tgt), "Target:  %d", ui_cps);
                ImGui::TextColored({0.28f, 0.60f, 0.70f, 1.f}, "%s", tgt);
            }
            ImGui::EndGroup();

            ImGui::SameLine(PAD + leftW, 0.f);

            float gw = std::max(S(60.f), FULL - leftW);
            ImGui::PushStyleColor(ImGuiCol_FrameBg,   {0.04f,0.04f,0.08f,1.f});
            ImGui::PushStyleColor(ImGuiCol_PlotLines, {0.f,0.88f,1.f,1.f});
            float graph_max = (float)std::max(ui_cps, acps) * 1.25f;
            if (graph_max < 10.f) graph_max = 10.f;
            ImGui::PlotLines("##g", g_hist, kHist, g_hist_i,
                             nullptr, 0.f, graph_max, {gw, S(60.f)});
            ImGui::PopStyleColor(2);
        }

        ImGui::Spacing();
        ImGui::Separator();

        SectionHeader("Speed (CPS)");

        const float inW = std::max(S(74.f), ImGui::CalcTextSize("1000").x + FPX * 2.f + S(12.f));

        ImGui::PushStyleColor(ImGuiCol_SliderGrab,       {0.f,0.80f,0.92f,1.f});
        ImGui::PushStyleColor(ImGuiCol_SliderGrabActive, {0.f,1.00f,1.00f,1.f});
        ImGui::SetNextItemWidth(FULL - inW - SP);
        if (ImGui::SliderInt("##spd", &ui_cps, 1, 1000))
            g_cps_target.store(ui_cps, std::memory_order_relaxed);
        ImGui::PopStyleColor(2);

        ImGui::SameLine();
        ImGui::SetNextItemWidth(inW);
        if (ImGui::InputInt("##si", &ui_cps, 0, 0))
        {
            ui_cps = std::clamp(ui_cps, 1, 1000);
            g_cps_target.store(ui_cps, std::memory_order_relaxed);
        }

        {
            constexpr int kPS[] = {10, 50, 100, 250, 500, 1000};
            float bw = (FULL - 5.f*SP) / 6.f;
            for (int i = 0; i < 6; ++i)
            {
                if (i > 0) ImGui::SameLine();
                int  p   = kPS[i];
                bool sel = (ui_cps == p);
                if (sel) ImGui::PushStyleColor(ImGuiCol_Button, {0.f,0.48f,0.60f,0.55f});
                char lbl[8]; std::snprintf(lbl, sizeof(lbl), "%d", p);
                if (ImGui::Button(lbl, {bw, 0.f})) { ui_cps = p; g_cps_target = p; }
                if (sel) ImGui::PopStyleColor();
            }
        }

        ImGui::Dummy({0.f, S(5.f)});
        ImGui::Separator();

        SectionHeader("Mouse Button");
        {
            const char* mbtn[] = {" Left ", " Right "};
            float bw = (FULL - SP) / 2.f;
            for (int i = 0; i < 2; ++i)
            {
                if (i > 0) ImGui::SameLine();
                bool sel = (ui_mbtn == i);
                if (sel) ImGui::PushStyleColor(ImGuiCol_Button, {0.f,0.48f,0.60f,0.55f});
                if (ImGui::Button(mbtn[i], {bw, S(26.f)})) { ui_mbtn = i; g_mouse_btn = i; }
                if (sel) ImGui::PopStyleColor();
            }
        }

        ImGui::Spacing();
        ImGui::Separator();

        SectionHeader("Jitter");
        ImGui::SameLine();
        if (ImGui::Checkbox("##jit", &ui_jitter))
            g_jitter.store(ui_jitter, std::memory_order_relaxed);

        if (ui_jitter)
        {
            const float jlW = ImGui::CalcTextSize("+/-50%").x;
            ImGui::SameLine();
            const float avail = WW - PAD - ImGui::GetCursorPosX();
            ImGui::SetNextItemWidth(std::max(S(40.f), avail - SP - jlW));
            ImGui::PushStyleColor(ImGuiCol_SliderGrab, {0.f,0.80f,0.92f,1.f});
            if (ImGui::SliderInt("##jp", &ui_jpct, 1, 50))
                g_jitter_pct.store(ui_jpct, std::memory_order_relaxed);
            ImGui::PopStyleColor();
            ImGui::SameLine();
            char jbuf[10]; std::snprintf(jbuf, sizeof(jbuf), "+/-%d%%", ui_jpct);
            ImGui::TextColored({0.42f,0.56f,0.70f,1.f}, "%s", jbuf);
        }

        ImGui::Spacing();
        ImGui::Separator();

        SectionHeader("Hotkey");
        ImGui::SameLine();
        if (wait_key)
        {
            float blink = (float)std::fmod(t, 1.0) > 0.5f ? 1.f : 0.55f;
            ImGui::TextColored({1.f, 0.75f*blink, 0.f, 1.f}, "[ Press any key... ]");

            if (wait_key_frames > 0)
            {
                --wait_key_frames;
            }
            else
            {
                for (int vk = 8; vk < 256; ++vk)
                {
                    if (vk == VK_LBUTTON || vk == VK_RBUTTON || vk == VK_MBUTTON) continue;
                    SHORT state = GetAsyncKeyState(vk);
                    // 0x8000 = held right now, 0x0001 = was pressed since the last call
                    if ((state & 0x8001) == 0x8001)
                    {
                        if (vk != VK_ESCAPE)
                            g_hotkey.store(vk, std::memory_order_relaxed);
                        wait_key       = false;
                        wait_key_frames = 0;
                        g_capturing.store(false, std::memory_order_relaxed);
                        g_skip_next_hotkey.store(true, std::memory_order_relaxed);
                        break;
                    }
                }
            }
        }
        else
        {
            std::string kn = "  " + VkName(g_hotkey.load()) + "  ";
            ImGui::PushStyleColor(ImGuiCol_Button,        {0.f,0.42f,0.52f,0.28f});
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, {0.f,0.60f,0.72f,0.42f});
            if (ImGui::Button(kn.c_str())) { wait_key = true; wait_key_frames = 8; g_capturing.store(true, std::memory_order_relaxed); }
            ImGui::PopStyleColor(2);
            ImGui::SameLine();
            ImGui::TextColored({0.28f,0.36f,0.50f,1.f}, "click to change");

            const char* ssLbl = clicking ? " STOP " : " START ";
            float ssW = ImGui::CalcTextSize(ssLbl).x + S(20.f);
            ImGui::SameLine(WW - PAD - ssW);
            float pp = 0.50f + 0.22f*(float)std::sin(t * 2.6f);
            ImVec4 ssBg = clicking
                ? ImVec4(0.55f + pp*0.08f, 0.04f, 0.04f, 0.85f)
                : ImVec4(0.00f, 0.42f + pp*0.10f, 0.52f + pp*0.10f, 0.65f);
            ImVec4 ssHov = clicking
                ? ImVec4(0.80f, 0.10f, 0.10f, 0.95f)
                : ImVec4(0.00f, 0.65f, 0.78f, 0.85f);
            ImGui::PushStyleColor(ImGuiCol_Button,        ssBg);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ssHov);
            ImGui::PushStyleColor(ImGuiCol_ButtonActive,  {0.f,0.90f,1.f,1.f});
            ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, S(6.f));
            if (ImGui::Button(ssLbl))
                g_clicking.store(!clicking, std::memory_order_relaxed);
            ImGui::PopStyleVar();
            ImGui::PopStyleColor(3);
        }

        {
            float lineH = ImGui::GetTextLineHeight();
            float fh    = lineH + ImGui::GetStyle().FramePadding.y * 2.f + S(8.f);
            float ypos  = io.DisplaySize.y - ImGui::GetStyle().WindowPadding.y - fh;
            ImGui::SetCursorPosY(ypos);

            if (clicking)
            {
                float p = 0.5f + 0.5f*(float)std::sin(t * 2.2f);
                ImVec2 a = ImGui::GetCursorScreenPos();
                a.y += S(1.f);
                ImVec2 b = {a.x + FULL, a.y};
                ImU32 col = IM_COL32(0, (int)(175+80*p), (int)(205+50*p), (int)(110+110*p));
                ImGui::GetWindowDrawList()->AddLine(a, b, col, S(2.f));
            }

            ImGui::Separator();

            char foot[72];
            std::snprintf(foot, sizeof(foot),
                "Press  %s  to toggle   |   Target: %d CPS",
                VkName(g_hotkey.load()).c_str(), ui_cps);
            float fw = ImGui::CalcTextSize(foot).x;
            ImGui::SetCursorPosX(std::max(PAD, (WW - fw) * 0.5f));
            ImGui::TextColored({0.22f, 0.30f, 0.44f, 1.f}, "%s", foot);
        }

        ImGui::End();

        ImGui::Render();
        if (g_rtv)
        {
            g_ctx->OMSetRenderTargets(1, &g_rtv, nullptr);
            g_ctx->ClearRenderTargetView(g_rtv, CLR);
            ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        }
        HRESULT phr = g_sc->Present(1, 0);
        static bool first_frame_logged = false;
        if (!first_frame_logged) { Log("First frame presented, hr=0x%08X", (unsigned)phr); first_frame_logged = true; }
        if (phr == DXGI_ERROR_DEVICE_REMOVED || phr == DXGI_ERROR_DEVICE_RESET)
        {
            Log("Device lost: 0x%08X (reason 0x%08X)", (unsigned)phr,
                (unsigned)(g_dev ? g_dev->GetDeviceRemovedReason() : 0));
            MessageBoxW(hwnd, L"Graphics device was lost. See influclick_log.txt.", L"InfluClick", MB_ICONERROR);
            break;
        }
    }

    g_running.store(false,  std::memory_order_relaxed);
    g_clicking.store(false, std::memory_order_relaxed);
    t_click.join();
    t_hotkey.join();

    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    ShutdownDX11();
    DestroyWindow(hwnd);
    UnregisterClassW(wc.lpszClassName, hInst);
    timeEndPeriod(1);
    return 0;
}
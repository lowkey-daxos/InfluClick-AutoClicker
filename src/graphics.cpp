#include "app.h"

#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"

#include <cmath>
#include <cwchar>

ID3D11Device*           g_dev = nullptr;
ID3D11DeviceContext*    g_ctx = nullptr;
IDXGISwapChain*         g_sc  = nullptr;
ID3D11RenderTargetView* g_rtv = nullptr;

UINT  g_dpi        = 96;
float g_ui         = 1.10f;
bool  g_rebuild_ui = true;

static void CreateRTV()
{
    ID3D11Texture2D* bb = nullptr;
    HRESULT hr = g_sc->GetBuffer(0, IID_PPV_ARGS(&bb));
    if (FAILED(hr) || !bb) { Log("GetBuffer failed 0x%08X", (unsigned)hr); return; }
    hr = g_dev->CreateRenderTargetView(bb, nullptr, &g_rtv);
    if (FAILED(hr)) Log("CreateRenderTargetView failed 0x%08X", (unsigned)hr);
    bb->Release();
}

static void DestroyRTV() { if (g_rtv) { g_rtv->Release(); g_rtv = nullptr; } }

bool InitDX11(HWND hwnd)
{
    DXGI_SWAP_CHAIN_DESC sd  = {};
    sd.BufferCount           = 2;
    sd.BufferDesc.Format     = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferUsage           = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow          = hwnd;
    sd.SampleDesc.Count      = 1;
    sd.Windowed              = TRUE;
    sd.SwapEffect            = DXGI_SWAP_EFFECT_DISCARD;
    sd.Flags                 = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;

    D3D_FEATURE_LEVEL lvls[] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0 };
    D3D_FEATURE_LEVEL out;
    HRESULT hr = D3D11CreateDeviceAndSwapChain(
        nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
        lvls, 3, D3D11_SDK_VERSION, &sd, &g_sc, &g_dev, &out, &g_ctx);
    // some vms and pcs with broken gpu drivers can't do hardware d3d11, WARP is slow but at least it starts
    if (FAILED(hr))
    {
        Log("Hardware D3D11 failed: 0x%08X -> trying WARP", (unsigned)hr);
        hr = D3D11CreateDeviceAndSwapChain(
            nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0,
            lvls, 3, D3D11_SDK_VERSION, &sd, &g_sc, &g_dev, &out, &g_ctx);
    }
    if (FAILED(hr)) { Log("WARP failed: 0x%08X", (unsigned)hr); return false; }
    Log("D3D11 OK, feature level 0x%X", (unsigned)out);
    CreateRTV();
    return true;
}

void ShutdownDX11()
{
    DestroyRTV();
    if (g_sc)  { g_sc->Release();  g_sc  = nullptr; }
    if (g_ctx) { g_ctx->Release(); g_ctx = nullptr; }
    if (g_dev) { g_dev->Release(); g_dev = nullptr; }
}

// these dpi functions don't exist on older win10 builds, so they get loaded at runtime
// instead of linking them directly (otherwise the exe won't even start there)
template <class F>
static F User32Fn(const char* name)
{
    HMODULE u32 = GetModuleHandleW(L"user32.dll");
    return u32 ? reinterpret_cast<F>(GetProcAddress(u32, name)) : nullptr;
}

void EnableDpiAwareness()
{
    using SetCtxFn = BOOL (WINAPI*)(HANDLE);
    if (auto fn = User32Fn<SetCtxFn>("SetProcessDpiAwarenessContext"))
    {
        if (fn((HANDLE)-4)) return;
        if (fn((HANDLE)-3)) return;
    }
    SetProcessDPIAware();
}

UINT GetWindowDpi(HWND hwnd)
{
    if (hwnd)
    {
        using Fn = UINT (WINAPI*)(HWND);
        if (auto fn = User32Fn<Fn>("GetDpiForWindow"))
            if (UINT d = fn(hwnd)) return d;
    }
    using SysFn = UINT (WINAPI*)();
    if (auto fn = User32Fn<SysFn>("GetDpiForSystem"))
        if (UINT d = fn()) return d;

    HDC dc = GetDC(nullptr);
    int dpi = dc ? GetDeviceCaps(dc, LOGPIXELSX) : 96;
    if (dc) ReleaseDC(nullptr, dc);
    return dpi > 0 ? (UINT)dpi : 96u;
}

SIZE CalcOuterSize()
{
    RECT rc = {0, 0, (LONG)std::lround(420.f * g_ui), (LONG)std::lround(468.f * g_ui)};
    using AdjFn = BOOL (WINAPI*)(LPRECT, DWORD, BOOL, DWORD, UINT);
    if (auto adj = User32Fn<AdjFn>("AdjustWindowRectExForDpi"))
        adj(&rc, kWinStyle, FALSE, kWinExStyle, g_dpi);
    else
        AdjustWindowRectEx(&rc, kWinStyle, FALSE, kWinExStyle);
    return { rc.right - rc.left, rc.bottom - rc.top };
}

void ApplyWindowSize(HWND hwnd, const RECT* newPos)
{
    SIZE sz = CalcOuterSize();
    UINT flags = SWP_NOZORDER | SWP_NOACTIVATE | (newPos ? 0 : SWP_NOMOVE);
    SetWindowPos(hwnd, nullptr,
                 newPos ? newPos->left : 0, newPos ? newPos->top : 0,
                 sz.cx, sz.cy, flags);
}

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND,UINT,WPARAM,LPARAM);

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, wp, lp)) return true;
    switch (msg)
    {
    case WM_SIZE:
        if (g_dev && g_sc && wp != SIZE_MINIMIZED && LOWORD(lp) > 0 && HIWORD(lp) > 0)
        {
            DestroyRTV();
            // flags must match what the swap chain was created with, otherwise this fails
            HRESULT hr = g_sc->ResizeBuffers(0, LOWORD(lp), HIWORD(lp), DXGI_FORMAT_UNKNOWN,
                                             DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH);
            if (FAILED(hr)) Log("ResizeBuffers failed: 0x%08X", (unsigned)hr);
            CreateRTV();
        }
        return 0;
    case WM_DPICHANGED:
    {
        g_dpi = (UINT)HIWORD(wp);
        g_ui  = UiScaleForDpi(g_dpi);
        // can't touch the font atlas from inside WndProc (might be mid-frame), so just set a flag
        g_rebuild_ui = true;
        const RECT* sug = reinterpret_cast<const RECT*>(lp);
        ApplyWindowSize(hwnd, sug);
        Log("DPI changed: %u -> ui scale %.2f", g_dpi, g_ui);
        return 0;
    }
    case WM_SYSCOMMAND:
        if ((wp & 0xFFF0) == SC_KEYMENU) return 0;
        break;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void ApplyNeonTheme()
{
    ImGuiStyle& s = ImGui::GetStyle();
    // reset first, ScaleAllSizes multiplies in place so it would stack up on every dpi change
    s = ImGuiStyle();

    s.WindowRounding    = 0.f;
    s.ChildRounding     = 8.f;
    s.FrameRounding     = 7.f;
    s.GrabRounding      = 7.f;
    s.PopupRounding     = 7.f;
    s.ScrollbarRounding = 7.f;
    s.TabRounding       = 7.f;
    s.WindowPadding     = {16.f, 14.f};
    s.FramePadding      = {10.f, 6.f};
    s.ItemSpacing       = {10.f, 7.f};
    s.ItemInnerSpacing  = {7.f,  5.f};
    s.WindowBorderSize  = 0.f;
    s.FrameBorderSize   = 1.f;
    s.GrabMinSize       = 12.f;
    s.ScrollbarSize     = 7.f;

    using C = ImVec4;
    ImVec4* c = s.Colors;
    c[ImGuiCol_WindowBg]          = C{0.035f,0.035f,0.060f,1.f};
    c[ImGuiCol_ChildBg]           = C{0.050f,0.050f,0.085f,1.f};
    c[ImGuiCol_PopupBg]           = C{0.040f,0.040f,0.070f,0.97f};
    c[ImGuiCol_Border]            = C{0.00f,0.72f,0.82f,0.22f};
    c[ImGuiCol_BorderShadow]      = C{0.f,0.f,0.f,0.f};
    c[ImGuiCol_FrameBg]           = C{0.08f,0.08f,0.13f,1.f};
    c[ImGuiCol_FrameBgHovered]    = C{0.00f,0.70f,0.82f,0.16f};
    c[ImGuiCol_FrameBgActive]     = C{0.00f,0.72f,0.84f,0.28f};
    c[ImGuiCol_TitleBg]           = c[ImGuiCol_WindowBg];
    c[ImGuiCol_TitleBgActive]     = c[ImGuiCol_WindowBg];
    c[ImGuiCol_TitleBgCollapsed]  = c[ImGuiCol_WindowBg];
    c[ImGuiCol_ScrollbarBg]       = C{0.03f,0.03f,0.06f,1.f};
    c[ImGuiCol_ScrollbarGrab]         = C{0.f,0.70f,0.82f,0.45f};
    c[ImGuiCol_ScrollbarGrabHovered]  = C{0.f,0.78f,0.90f,0.70f};
    c[ImGuiCol_ScrollbarGrabActive]   = C{0.f,0.90f,1.00f,1.f};
    c[ImGuiCol_CheckMark]         = C{0.f,0.90f,1.f,1.f};
    c[ImGuiCol_SliderGrab]        = C{0.f,0.78f,0.90f,0.92f};
    c[ImGuiCol_SliderGrabActive]  = C{0.f,1.00f,1.00f,1.f};
    c[ImGuiCol_Button]            = C{0.f,0.62f,0.72f,0.22f};
    c[ImGuiCol_ButtonHovered]     = C{0.f,0.72f,0.84f,0.36f};
    c[ImGuiCol_ButtonActive]      = C{0.f,0.88f,1.00f,0.55f};
    c[ImGuiCol_Header]            = C{0.f,0.62f,0.72f,0.22f};
    c[ImGuiCol_HeaderHovered]     = C{0.f,0.72f,0.84f,0.30f};
    c[ImGuiCol_HeaderActive]      = C{0.f,0.88f,1.00f,0.42f};
    c[ImGuiCol_Separator]         = C{0.f,0.60f,0.70f,0.18f};
    c[ImGuiCol_SeparatorHovered]  = C{0.f,0.75f,0.85f,0.50f};
    c[ImGuiCol_SeparatorActive]   = C{0.f,0.90f,1.00f,0.80f};
    c[ImGuiCol_ResizeGrip]        = C{0.f,0.70f,0.82f,0.18f};
    c[ImGuiCol_ResizeGripHovered] = C{0.f,0.80f,0.90f,0.50f};
    c[ImGuiCol_ResizeGripActive]  = C{0.f,0.92f,1.00f,0.80f};
    c[ImGuiCol_Tab]               = C{0.06f,0.06f,0.10f,1.f};
    c[ImGuiCol_TabHovered]        = C{0.f,0.70f,0.82f,0.30f};
    c[ImGuiCol_TabActive]         = C{0.f,0.60f,0.72f,0.45f};
    c[ImGuiCol_TabUnfocused]      = c[ImGuiCol_Tab];
    c[ImGuiCol_TabUnfocusedActive]= c[ImGuiCol_Tab];
    c[ImGuiCol_PlotLines]             = C{0.f,0.85f,0.95f,1.f};
    c[ImGuiCol_PlotLinesHovered]      = C{0.f,1.00f,1.00f,1.f};
    c[ImGuiCol_PlotHistogram]         = C{0.f,0.65f,0.78f,1.f};
    c[ImGuiCol_PlotHistogramHovered]  = C{0.f,0.88f,1.00f,1.f};
    c[ImGuiCol_Text]              = C{0.88f,0.93f,1.00f,1.f};
    c[ImGuiCol_TextDisabled]      = C{0.32f,0.40f,0.54f,1.f};
    c[ImGuiCol_NavHighlight]      = C{0.f,0.80f,0.90f,0.80f};

    s.ScaleAllSizes(g_ui);
}

static void LoadFonts(ImGuiIO& io)
{
    io.Fonts->Clear();

    wchar_t win[MAX_PATH] = {};
    UINT n = GetWindowsDirectoryW(win, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) wcscpy_s(win, L"C:\\Windows");

    const wchar_t* names[] = { L"segoeui.ttf", L"calibri.ttf", L"tahoma.ttf", L"arial.ttf" };
    for (const wchar_t* name : names)
    {
        wchar_t full[MAX_PATH];
        swprintf_s(full, L"%s\\Fonts\\%s", win, name);
        if (GetFileAttributesW(full) == INVALID_FILE_ATTRIBUTES) continue;

        char path[MAX_PATH * 3] = {};
        WideCharToMultiByte(CP_UTF8, 0, full, -1, path, (int)sizeof(path), nullptr, nullptr);
        if (io.Fonts->AddFontFromFileTTF(path, 14.5f * g_ui))
        {
            Log("Font: %ls", name);
            return;
        }
    }

    Log("No system font found, using imgui default");
    ImFontConfig fc; fc.SizePixels = 13.f * g_ui;
    io.Fonts->AddFontDefault(&fc);
}

// only call this between frames, rebuilding the atlas after NewFrame crashes imgui
void RebuildUI()
{
    ImGuiIO& io = ImGui::GetIO();
    LoadFonts(io);
    ApplyNeonTheme();
    ImGui_ImplDX11_InvalidateDeviceObjects();
    Log("UI rebuilt, dpi %u, scale %.2f", g_dpi, g_ui);
}

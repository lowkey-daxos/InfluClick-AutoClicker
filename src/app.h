#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif

#include <windows.h>
#include <mmsystem.h>
#include <d3d11.h>
#include <dxgi.h>
#include <dwmapi.h>

#include <atomic>
#include <string>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "dwmapi.lib")

// shared state between the UI, the clicker thread and the hotkey thread
extern std::atomic<bool> g_running;
extern std::atomic<bool> g_clicking;
extern std::atomic<int>  g_cps_target;
extern std::atomic<int>  g_actual_cps;
extern std::atomic<int>  g_hotkey;
extern std::atomic<bool> g_capturing;
extern std::atomic<bool> g_skip_next_hotkey;
extern std::atomic<bool> g_paused_by_hover;
extern std::atomic<int>  g_mouse_btn;
extern std::atomic<bool> g_jitter;
extern std::atomic<int>  g_jitter_pct;

extern HWND  g_hwnd;
extern UINT  g_dpi;
extern float g_ui;
extern bool  g_rebuild_ui;

extern ID3D11Device*           g_dev;
extern ID3D11DeviceContext*    g_ctx;
extern IDXGISwapChain*         g_sc;
extern ID3D11RenderTargetView* g_rtv;

constexpr DWORD kWinStyle   = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
constexpr DWORD kWinExStyle = WS_EX_TOPMOST;

inline float S(float v) { return v * g_ui; }
inline float UiScaleForDpi(UINT dpi) { return 1.10f * (float)dpi / 96.f; }

void Log(const char* fmt, ...);
std::string VkName(int vk);

void ClickerThread();
void HotkeyThread();

bool InitDX11(HWND hwnd);
void ShutdownDX11();
void RebuildUI();

void EnableDpiAwareness();
UINT GetWindowDpi(HWND hwnd);
SIZE CalcOuterSize();
void ApplyWindowSize(HWND hwnd, const RECT* newPos);

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);

#include "overlay.hpp"
#include "theme.hpp"
#include "config.hpp"
#include <imgui.h>
#include <imgui_impl_dx11.h>
#include <imgui_impl_win32.h>
#include <dxgi.h>
#include <tchar.h>
#include <dwmapi.h>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3dcompiler.lib")
#pragma comment(lib, "dwmapi.lib")

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

namespace overlay {

Ctx g_ov;

static LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (ImGui_ImplWin32_WndProcHandler(h, m, w, l)) return true;
    if (m == WM_DESTROY) { PostQuitMessage(0); return 0; }
    if (m == WM_SIZE && g_ov.dev && g_ov.swap && w != SIZE_MINIMIZED) {
        if (g_ov.rtv) { g_ov.rtv->Release(); g_ov.rtv = nullptr; }
        g_ov.swap->ResizeBuffers(0, (UINT)LOWORD(l), (UINT)HIWORD(l), DXGI_FORMAT_UNKNOWN, 0);
        ID3D11Texture2D* bb = nullptr;
        g_ov.swap->GetBuffer(0, IID_PPV_ARGS(&bb));
        if (bb) { g_ov.dev->CreateRenderTargetView(bb, nullptr, &g_ov.rtv); bb->Release(); }
        g_ov.w = LOWORD(l); g_ov.h = HIWORD(l);
        return 0;
    }
    return DefWindowProc(h, m, w, l);
}

static bool create_device(HWND hwnd) {
    DXGI_SWAP_CHAIN_DESC sd{};
    sd.BufferCount = 2;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 144;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hwnd;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    UINT flags = 0;
    D3D_FEATURE_LEVEL fl;
    D3D_FEATURE_LEVEL want[] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0 };
    HRESULT hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags,
        want, _countof(want), D3D11_SDK_VERSION, &sd, &g_ov.swap, &g_ov.dev, &fl, &g_ov.ctx);
    if (FAILED(hr)) return false;
    ID3D11Texture2D* bb = nullptr;
    g_ov.swap->GetBuffer(0, IID_PPV_ARGS(&bb));
    if (!bb) return false;
    g_ov.dev->CreateRenderTargetView(bb, nullptr, &g_ov.rtv);
    bb->Release();
    return true;
}

bool init(const wchar_t* game_title) {
    g_ov.game = FindWindowW(nullptr, game_title);
    if (!g_ov.game) g_ov.game = FindWindowW(L"UnityWndClass", nullptr);

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof wc;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    /* Explicit IDC_ARROW cursor — otherwise Windows inherits the system
     * "working in background" (spinning disc) cursor when the overlay window
     * is activated, which the user saw as "circling loading over the menu". */
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    // Innocuous class name — EAC does a Z-order sweep of top-level windows
    // above the game and pattern-matches class names / titles for cheat words.
    wc.lpszClassName = L"MSCTFIME UI Host";
    RegisterClassExW(&wc);

    RECT r{0,0,1920,1080};
    if (g_ov.game) GetClientRect(g_ov.game, &r);
    g_ov.w = r.right - r.left; g_ov.h = r.bottom - r.top;
    if (g_ov.w <= 0) g_ov.w = GetSystemMetrics(SM_CXSCREEN);
    if (g_ov.h <= 0) g_ov.h = GetSystemMetrics(SM_CYSCREEN);

    // Innocuous title: EAC scans top-level windows and reports class+title.
    // "IME" matches the class and is a legitimate system component.
    g_ov.hwnd = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        wc.lpszClassName, L"Default IME", WS_POPUP,
        0, 0, g_ov.w, g_ov.h, nullptr, nullptr, wc.hInstance, nullptr);
    if (!g_ov.hwnd) return false;

    SetLayeredWindowAttributes(g_ov.hwnd, 0, 255, LWA_ALPHA);
    MARGINS mg{-1,-1,-1,-1};
    DwmExtendFrameIntoClientArea(g_ov.hwnd, &mg);

    // Screenshot block — gated by g_cfg.screenshot_block so the user can
    // flip it off during debugging. Default off per killywilly's request
    // (he needs OBS/Discord to capture for bug reports).
    if (g_cfg.screenshot_block) {
        HMODULE user32 = GetModuleHandleW(L"user32.dll");
        using PFN_SWDA = BOOL (WINAPI*)(HWND, DWORD);
        auto pSWDA = user32 ? (PFN_SWDA)GetProcAddress(user32, "SetWindowDisplayAffinity") : nullptr;
        if (pSWDA) {
            constexpr DWORD WDA_EXCLUDE = 0x11;   // WDA_EXCLUDEFROMCAPTURE
            constexpr DWORD WDA_MONITOR_ = 0x01;
            if (!pSWDA(g_ov.hwnd, WDA_EXCLUDE)) pSWDA(g_ov.hwnd, WDA_MONITOR_);
        }
    }

    ShowWindow(g_ov.hwnd, SW_SHOWNA);
    UpdateWindow(g_ov.hwnd);

    if (!create_device(g_ov.hwnd)) return false;

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
    ImGui::StyleColorsDark();
    theme::apply();
    theme::load_fonts();
    ImGui_ImplWin32_Init(g_ov.hwnd);
    ImGui_ImplDX11_Init(g_ov.dev, g_ov.ctx);
    return true;
}

void frame_begin() {
    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();
    theme::push_frame();   // push Inter-Medium body font for this frame
}

void frame_end() {
    theme::pop_frame();
    ImGui::Render();
    /* A failed ResizeBuffers path leaves rtv null for one frame. Skip the GPU
     * work instead of AV'ing inside d3d11 — ImGui draw data is just discarded. */
    if (!g_ov.rtv || !g_ov.ctx || !g_ov.swap) return;
    const float clear[4] = {0,0,0,0};
    g_ov.ctx->OMSetRenderTargets(1, &g_ov.rtv, nullptr);
    g_ov.ctx->ClearRenderTargetView(g_ov.rtv, clear);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    g_ov.swap->Present(1, 0);

    /* CPU-saver: user-configurable FPS cap. 60/90/120/144/240 or 0=uncapped.
     * Reader thread runs at 200 Hz so there's nothing to see faster than ~144.
     * Weak PCs can drop to 60 and save ~30% GPU time on Present + ImGui. */
    int cap = g_cfg.perf_fps_cap;
    if (cap > 0) {
        if (cap < 30)  cap = 30;
        if (cap > 480) cap = 480;
        ULONGLONG target_frame_ms = (ULONGLONG)(1000 / cap);
        if (target_frame_ms < 2) target_frame_ms = 2;
        static ULONGLONG s_last_present_ms = 0;
        ULONGLONG now_ms = GetTickCount64();
        if (s_last_present_ms) {
            ULONGLONG spent = now_ms - s_last_present_ms;
            if (spent < target_frame_ms) {
                Sleep((DWORD)(target_frame_ms - spent));
                now_ms = GetTickCount64();
            }
        }
        s_last_present_ms = now_ms;
    }
}

void shutdown() {
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    if (g_ov.rtv) { g_ov.rtv->Release(); g_ov.rtv = nullptr; }
    if (g_ov.swap) { g_ov.swap->Release(); g_ov.swap = nullptr; }
    if (g_ov.ctx)  { g_ov.ctx->Release();  g_ov.ctx = nullptr; }
    if (g_ov.dev)  { g_ov.dev->Release();  g_ov.dev = nullptr; }
    if (g_ov.hwnd) { DestroyWindow(g_ov.hwnd); g_ov.hwnd = nullptr; }
}

void follow_game() {
    // Re-acquire the game HWND if we lost it (window destroyed and respawned,
    // or we captured a stale handle from a prior session).
    if (!g_ov.game || !IsWindow(g_ov.game)) {
        g_ov.game = FindWindowW(L"UnityWndClass", nullptr);
        if (!g_ov.game) g_ov.game = FindWindowW(nullptr, L"ROB RUN");
    }
    // Pose cache for skip-if-unchanged. Invalidated whenever we hide/unhide
    // so a game that re-appears gets a fresh SetWindowPos.
    static int s_last_x = INT_MIN, s_last_y = INT_MIN, s_last_w = 0, s_last_h = 0;
    static bool s_hidden = false;

    if (!g_ov.game || !IsWindow(g_ov.game)) {
        if (!s_hidden) {
            SetWindowPos(g_ov.hwnd, HWND_TOPMOST, -4000, -4000, 1, 1, SWP_NOACTIVATE | SWP_NOREDRAW);
            s_hidden = true;
            s_last_x = INT_MIN;  // force next visible frame to re-pose
        }
        return;
    }
    s_hidden = false;
    RECT r{};
    POINT p{0,0};
    if (!GetClientRect(g_ov.game, &r)) return;
    ClientToScreen(g_ov.game, &p);
    int w = r.right - r.left, h = r.bottom - r.top;
    if (w <= 0 || h <= 0) return;

    if (p.x != s_last_x || p.y != s_last_y || w != s_last_w || h != s_last_h) {
        SetWindowPos(g_ov.hwnd, HWND_TOPMOST, p.x, p.y, w, h, SWP_NOACTIVATE | SWP_NOREDRAW);
        s_last_x = p.x; s_last_y = p.y; s_last_w = w; s_last_h = h;
    }
    g_ov.w = w; g_ov.h = h;
}

} // namespace overlay

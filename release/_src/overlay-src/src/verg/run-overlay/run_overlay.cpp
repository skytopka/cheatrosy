#include "run_overlay.h"
#include "esp-cache/esp_cache.h"
#include "esp-draw/esp_draw.h"
#include "gui/gui.h"
#include "gui/lazy/lazy.h"
#include "gui/watermark/watermark.h"
#include "gui/keybinds/keybinds.h"
#include "gui/state/state.h"
#include "font/load-font/load_font.h"
#include "load-loot-font/load_loot_font.h"
#include "load-flag-font/load_flag_font.h"
#include "wnd-proc/wnd_proc.h"
#include "dx9-init/dx9_init.h"
#include "gui/preview.h"
#include "dx9-reset/dx9_reset.h"
#include "dx9-shutdown/dx9_shutdown.h"
#include "frame-pace/frame_pace.h"
#include "diag-hitch/diag_hitch.h"
#include <imgui/imgui.h>
#include <imgui/backends/imgui_impl_dx9.h>
#include <imgui/backends/imgui_impl_win32.h>
#include <dwmapi.h>
#include <timeapi.h>

void run_overlay(HWND game)
{
    g_game_hwnd.store(reinterpret_cast<std::uintptr_t>(game));
    g_esp_run.store(1);
    timeBeginPeriod(1);
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
    HANDLE cache = CreateThread(nullptr, 0, [](LPVOID) -> DWORD { esp_cache(); return 0; }, nullptr, 0, nullptr);

    ImGui_ImplWin32_EnableDpiAwareness();
    WNDCLASSEXW wc{ sizeof(wc), CS_CLASSDC, wnd_proc, 0, 0, GetModuleHandleW(nullptr), nullptr, nullptr, nullptr, nullptr, L"rob", nullptr };
    RegisterClassExW(&wc);
    RECT cr{};
    POINT origin{ 0, 0 };
    int w = 1280;
    int h = 800;
    DWORD ex = WS_EX_APPWINDOW;
    DWORD style = WS_OVERLAPPEDWINDOW;
    if (game) {
        GetClientRect(game, &cr);
        ClientToScreen(game, &origin);
        w = cr.right - cr.left;
        h = cr.bottom - cr.top;
        ex = WS_EX_LAYERED | WS_EX_TOOLWINDOW;
        style = WS_POPUP;
    } else {
        origin.x = (GetSystemMetrics(SM_CXSCREEN) - w) / 2;
        origin.y = (GetSystemMetrics(SM_CYSCREEN) - h) / 2;
    }
    HWND hwnd = CreateWindowExW(ex, wc.lpszClassName, L"gui", style, origin.x, origin.y, w, h, nullptr, nullptr, wc.hInstance, nullptr);
    if (game) {
        MARGINS margins{ -1, -1, -1, -1 };
        DwmExtendFrameIntoClientArea(hwnd, &margins);
        SetLayeredWindowAttributes(hwnd, 0, 255, LWA_ALPHA);
    }
    if (w <= 0 || h <= 0 || !dx9_init(hwnd, (unsigned)w, (unsigned)h)) {
        g_esp_run.store(0);
        if (cache) {
            WaitForSingleObject(cache, 2000);
            CloseHandle(cache);
        }
        timeEndPeriod(1);
        DestroyWindow(hwnd);
        UnregisterClassW(wc.lpszClassName, wc.hInstance);
        return;
    }
    HMODULE gdi = GetModuleHandleW(L"gdi32.dll");
    if (gdi) {
        using pri_fn = long(__stdcall*)(void*, int);
        auto pri = reinterpret_cast<pri_fn>(GetProcAddress(gdi, "D3DKMTSetProcessSchedulingPriorityClass"));
        if (pri)
            pri(GetCurrentProcess(), 5);
    }
    ShowWindow(hwnd, SW_SHOWNOACTIVATE);
    UpdateWindow(hwnd);

    ImGui::CreateContext();
    ImGui::GetIO().Fonts->TexMaxWidth = 2048;
    ImGui::GetIO().Fonts->TexMaxHeight = 2048;
    load_font();
    load_loot_font();
    load_flag_font();
    ImGui::StyleColorsDark();
    {
        ImGuiStyle& st = ImGui::GetStyle();
        st.AntiAliasedLines = true;
        st.AntiAliasedLinesUseTex = true;
        st.AntiAliasedFill = true;
        st.CircleTessellationMaxError = 0.03f;
        st.CurveTessellationMaxError = 0.25f;
        st.WindowRounding = 14.f;
        st.ChildRounding = 10.f;
        st.FrameRounding = 6.f;
        st.PopupRounding = 8.f;
        st.ScrollbarRounding = 6.f;
        st.GrabRounding = 4.f;
    }
    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX9_Init();
    preview_init();

    bool quit = false;
    LARGE_INTEGER qpf{};
    QueryPerformanceFrequency(&qpf);
    long long fps_t = 0;
    int fps_n = 0;
    int trim_n = 0;
    int trim_peak = 0;
    bool had_content = true;
    LARGE_INTEGER t_init{};
    QueryPerformanceCounter(&t_init);
    long long last_t = t_init.QuadPart;
    RECT placed{};
    int placed_ok = 0;
    bool shown = true;
    while (!quit) {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
            if (msg.message == WM_QUIT)
                quit = true;
        }
        if (quit)
            break;
        if (game) {
            if (!IsWindow(game))
                break;
            if (IsIconic(game) || !IsWindowVisible(game)) {
                if (shown) {
                    ShowWindow(hwnd, SW_HIDE);
                    shown = false;
                }
                Sleep(16);
                continue;
            }
            if (!GetClientRect(game, &cr))
                break;
            origin.x = 0;
            origin.y = 0;
            ClientToScreen(game, &origin);
            w = cr.right - cr.left;
            h = cr.bottom - cr.top;
        } else if (!GetClientRect(hwnd, &cr)) {
            break;
        } else {
            w = cr.right - cr.left;
            h = cr.bottom - cr.top;
        }
        if (w <= 0 || h <= 0) {
            Sleep(10);
            continue;
        }
        RECT r{ origin.x, origin.y, origin.x + w, origin.y + h };
        HWND fg = GetForegroundWindow();
        int pressed = GetAsyncKeyState(g_menu_key) & 1;
        int del = pressed && (fg == game || fg == hwnd);
        if (del) {
            menu_on = !menu_on;
            LONG ex = GetWindowLongW(hwnd, GWL_EXSTYLE);
            if (menu_on)
                ex &= ~WS_EX_TRANSPARENT;
            else
                ex |= WS_EX_TRANSPARENT;
            SetWindowLongW(hwnd, GWL_EXSTYLE, ex);
        }
        int moved = !placed_ok || r.left != placed.left || r.top != placed.top || r.right != placed.right || r.bottom != placed.bottom;
        HWND over = game ? GetWindow(game, GW_HWNDPREV) : nullptr;
        if (game && (moved || del || !shown || over != hwnd)) {
            UINT pos_flags = SWP_NOACTIVATE;
            HWND after = HWND_TOP;
            if (!shown)
                pos_flags |= SWP_SHOWWINDOW;
            if (del)
                pos_flags |= SWP_FRAMECHANGED;
            if (!moved)
                pos_flags |= SWP_NOMOVE | SWP_NOSIZE;
            if (over == hwnd)
                pos_flags |= SWP_NOZORDER;
            else if (over)
                after = over;
            else if (game && (GetWindowLongW(game, GWL_EXSTYLE) & WS_EX_TOPMOST))
                after = HWND_TOPMOST;
            SetWindowPos(hwnd, after, r.left, r.top, w, h, pos_flags);
            placed = r;
            placed_ok = 1;
            shown = true;
        }
        if (g_resize_w && g_resize_h) {
            ImGui_ImplDX9_InvalidateDeviceObjects();
            preview_lost();
            lazy_logo_reset();
            if (dx9_reset(g_resize_w, g_resize_h))
                preview_init();
            ImGui_ImplDX9_CreateDeviceObjects();
            g_resize_w = 0;
            g_resize_h = 0;
            had_content = true;
        }
        ImGui_ImplDX9_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();
        g_esp_w.store(w);
        g_esp_h.store(h);
        esp_draw();
        if (g_aim_tracer.load() && g_aim_tgt_on.load()) {
            ImDrawList* fg = ImGui::GetForegroundDrawList();
            ImVec2 c0t(w * 0.5f, h * 0.5f);
            ImVec2 tgt(c0t.x + g_aim_tgt_x.load(), c0t.y + g_aim_tgt_y.load());
            ImU32 tc = g_aim_tracer_col.load();
            fg->AddLine(c0t, tgt, tc, 1.5f);
            fg->AddCircleFilled(tgt, 3.f, tc);
        }
        if (menu_on)
            gui();
        watermark_bar(IM_COL32(0, 0, 0, 255), ui_face, ImVec2(menu_x, menu_y), ImVec2(menu_w, menu_h));
        keybinds_bar(IM_COL32(0, 0, 0, 255), ui_face);
        ImGui::Render();
        ImDrawData* dd = ImGui::GetDrawData();
        ImDrawList* bg = ImGui::GetBackgroundDrawList();
        bool fuse = dd->TotalVtxCount > 200000;
        g_diag[dg_vtx].store(dd->TotalVtxCount);
        g_diag[dg_idx].store(dd->TotalIdxCount);
        g_diag[dg_bg_cap].store(bg->VtxBuffer.Capacity);
        if (dd->TotalVtxCount > g_diag[dg_vtx_peak].load())
            g_diag[dg_vtx_peak].store(dd->TotalVtxCount);
        if (dd->TotalVtxCount > trim_peak)
            trim_peak = dd->TotalVtxCount;
        if (fuse)
            g_diag[dg_fuse].fetch_add(1);
        bool draw = dd->TotalVtxCount > 0 || had_content;
        had_content = dd->TotalVtxCount > 0;
        if (draw) {
            g_dx9->BeginScene();
            IDirect3DSurface9* back = nullptr;
            if (g_dx9->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back) == D3D_OK) {
                g_dx9->SetRenderTarget(0, back);
                back->Release();
            }
            D3DVIEWPORT9 vp{};
            vp.Width = (DWORD)w;
            vp.Height = (DWORD)h;
            vp.MaxZ = 1.f;
            g_dx9->SetViewport(&vp);
            g_dx9->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
            g_dx9->SetRenderState(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE | D3DCOLORWRITEENABLE_ALPHA);
            g_dx9->Clear(0, nullptr, D3DCLEAR_TARGET, game ? 0 : D3DCOLOR_XRGB(16, 16, 20), 1.f, 0);
            if (!fuse)
                ImGui_ImplDX9_RenderDrawData(dd);
            g_dx9->EndScene();
            g_dx9->Present(nullptr, nullptr, nullptr, nullptr);
        }
        trim_n++;
        if (fuse || (trim_n >= 300 && bg->VtxBuffer.Capacity > 131072 && trim_peak * 2 < bg->VtxBuffer.Capacity))
            bg->_ClearFreeMemory();
        if (trim_n >= 300) {
            trim_n = 0;
            trim_peak = 0;
        }
        LARGE_INTEGER f0{};
        QueryPerformanceCounter(&f0);
        frame_pace();
        LARGE_INTEGER now{};
        QueryPerformanceCounter(&now);
        diag_hitch((int)((now.QuadPart - last_t) * 1000000 / qpf.QuadPart), (int)((now.QuadPart - f0.QuadPart) * 1000000 / qpf.QuadPart));
        last_t = now.QuadPart;
        if (fps_t == 0)
            fps_t = now.QuadPart;
        fps_n++;
        if (now.QuadPart - fps_t >= qpf.QuadPart) {
            g_esp_fps.store(fps_n);
            fps_n = 0;
            fps_t = now.QuadPart;
        }
    }

    g_esp_run.store(0);
    if (cache) {
        WaitForSingleObject(cache, 2000);
        CloseHandle(cache);
    }
    timeEndPeriod(1);
    preview_shutdown();
    ImGui_ImplDX9_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    dx9_shutdown();
    DestroyWindow(hwnd);
    UnregisterClassW(wc.lpszClassName, wc.hInstance);
}

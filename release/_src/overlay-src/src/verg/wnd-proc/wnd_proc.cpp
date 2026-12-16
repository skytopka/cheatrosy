#include "wnd_proc.h"
#include <imgui/backends/imgui_impl_win32.h>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

unsigned g_resize_w = 0;
unsigned g_resize_h = 0;

LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, wp, lp))
        return 1;
    if (msg == WM_SIZE) {
        if (wp == SIZE_MINIMIZED)
            return 0;
        g_resize_w = LOWORD(lp);
        g_resize_h = HIWORD(lp);
        return 0;
    }
    if (msg == WM_SYSCOMMAND && (wp & 0xfff0) == SC_KEYMENU)
        return 0;
    if (msg == WM_DESTROY) {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

#include "game_window.h"

HWND game_window(unsigned long pid)
{
    struct Hit {
        unsigned long pid;
        HWND hwnd;
        LONG area;
    } hit{ pid, nullptr, 0 };
    EnumWindows([](HWND hwnd, LPARAM lp) -> BOOL {
        Hit* h = reinterpret_cast<Hit*>(lp);
        DWORD p = 0;
        GetWindowThreadProcessId(hwnd, &p);
        if (p != h->pid || !IsWindowVisible(hwnd) || GetWindow(hwnd, GW_OWNER))
            return TRUE;
        RECT r{};
        if (!GetWindowRect(hwnd, &r))
            return TRUE;
        LONG w = r.right - r.left;
        LONG t = r.bottom - r.top;
        if (w <= 0 || t <= 0)
            return TRUE;
        LONG a = w * t;
        if (a > h->area) {
            h->area = a;
            h->hwnd = hwnd;
        }
        return TRUE;
    }, reinterpret_cast<LPARAM>(&hit));
    return hit.hwnd;
}

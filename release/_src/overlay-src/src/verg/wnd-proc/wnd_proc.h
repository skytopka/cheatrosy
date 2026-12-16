#pragma once
#include <Windows.h>

LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);

extern unsigned g_resize_w;
extern unsigned g_resize_h;

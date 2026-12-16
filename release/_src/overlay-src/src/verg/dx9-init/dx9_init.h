#pragma once
#include <d3d9.h>

bool dx9_init(HWND hwnd, unsigned w, unsigned h);

extern IDirect3DDevice9Ex* g_dx9;
extern IDirect3D9Ex* g_d3d9;
extern D3DPRESENT_PARAMETERS g_dx9_pp;

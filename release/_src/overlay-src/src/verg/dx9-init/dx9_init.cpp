#include "dx9_init.h"

IDirect3DDevice9Ex* g_dx9 = nullptr;
IDirect3D9Ex* g_d3d9 = nullptr;
D3DPRESENT_PARAMETERS g_dx9_pp{};

bool dx9_init(HWND hwnd, unsigned w, unsigned h)
{
    if (Direct3DCreate9Ex(D3D_SDK_VERSION, &g_d3d9) != D3D_OK || !g_d3d9)
        return false;
    g_dx9_pp = {};
    g_dx9_pp.BackBufferWidth = w;
    g_dx9_pp.BackBufferHeight = h;
    g_dx9_pp.BackBufferFormat = D3DFMT_A8R8G8B8;
    g_dx9_pp.BackBufferCount = 2;
    g_dx9_pp.MultiSampleType = D3DMULTISAMPLE_NONE;
    g_dx9_pp.MultiSampleQuality = 0;
    g_dx9_pp.SwapEffect = D3DSWAPEFFECT_DISCARD;
    g_dx9_pp.hDeviceWindow = hwnd;
    g_dx9_pp.Windowed = TRUE;
    g_dx9_pp.EnableAutoDepthStencil = FALSE;
    g_dx9_pp.FullScreen_RefreshRateInHz = 0;
    g_dx9_pp.PresentationInterval = D3DPRESENT_INTERVAL_IMMEDIATE;
    if (g_d3d9->CreateDeviceEx(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, hwnd, D3DCREATE_HARDWARE_VERTEXPROCESSING, &g_dx9_pp, nullptr, &g_dx9) != D3D_OK || !g_dx9) {
        g_d3d9->Release();
        g_d3d9 = nullptr;
        g_dx9 = nullptr;
        return false;
    }
    g_dx9->SetMaximumFrameLatency(1);
    return true;
}

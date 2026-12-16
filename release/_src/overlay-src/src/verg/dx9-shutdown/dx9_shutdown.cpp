#include "dx9_shutdown.h"
#include "dx9-init/dx9_init.h"

void dx9_shutdown()
{
    if (g_dx9) {
        g_dx9->Release();
        g_dx9 = nullptr;
    }
    if (g_d3d9) {
        g_d3d9->Release();
        g_d3d9 = nullptr;
    }
    g_dx9_pp = {};
}

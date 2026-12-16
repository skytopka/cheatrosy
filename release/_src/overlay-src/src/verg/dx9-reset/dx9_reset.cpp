#include "dx9_reset.h"
#include "dx9-init/dx9_init.h"
#include "item-icon/item_icon.h"
#include "gui/lazy/lazy.h"

bool dx9_reset(unsigned w, unsigned h)
{
    if (!g_dx9)
        return false;
    HRESULT coop = g_dx9->TestCooperativeLevel();
    if (coop != D3D_OK && coop != D3DERR_DEVICENOTRESET)
        return false;
    item_icon(nullptr, nullptr, nullptr);
    lazy_logo_reset();
    g_dx9_pp.BackBufferWidth = w;
    g_dx9_pp.BackBufferHeight = h;
    HRESULT hr = g_dx9->Reset(&g_dx9_pp);
    if (hr == D3DERR_DEVICELOST)
        return false;
    return hr == D3D_OK;
}

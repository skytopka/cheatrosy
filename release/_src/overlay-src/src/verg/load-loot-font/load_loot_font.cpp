#include "load_loot_font.h"
#include "font/add-mem/add_mem.h"
#include "embed.h"
#include <imgui/imgui.h>
#include <imgui/misc/imgui_freetype.h>

ImFont* g_font_loot = nullptr;

bool load_loot_font()
{
    ImGuiIO& io = ImGui::GetIO();
    ImFontConfig cfg{};
    cfg.FontLoaderFlags = ImGuiFreeTypeLoaderFlags_LightHinting;
    cfg.PixelSnapH = true;
    cfg.OversampleH = 2;
    cfg.OversampleV = 2;
    cfg.RasterizerDensity = 1.f;
    cfg.FontDataOwnedByAtlas = false;
    const unsigned char* buf = nullptr;
    unsigned buf_n = 0;
    if (!embed_get(IDR_FONT_LOOT, buf, buf_n))
        return false;
    g_font_loot = add_mem(io, (void*)buf, (int)buf_n, 12.f, cfg);
    return g_font_loot != nullptr;
}

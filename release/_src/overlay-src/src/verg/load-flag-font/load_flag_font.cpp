#include "load_flag_font.h"
#include "smallest_pixel_7.h"
#include "font/add-mem/add_mem.h"
#include <imgui/imgui.h>
#include <imgui/misc/imgui_freetype.h>

ImFont* g_font_flag = nullptr;

bool load_flag_font()
{
    ImGuiIO& io = ImGui::GetIO();
    ImFontConfig cfg{};
    cfg.FontLoaderFlags = ImGuiFreeTypeLoaderFlags_LightHinting;
    cfg.PixelSnapH = true;
    cfg.OversampleH = 2;
    cfg.OversampleV = 2;
    cfg.RasterizerDensity = 1.f;
    cfg.FontDataOwnedByAtlas = false;
    g_font_flag = add_mem(io, (void*)smallest_pixel_7, smallest_pixel_7_size, 9.f, cfg);
    return g_font_flag != nullptr;
}

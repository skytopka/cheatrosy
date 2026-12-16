#include "load_font.h"
#include "font/add-mem/add_mem.h"
#include "gui/font_fs_tahoma.h"
#include "embed.h"
#include <imgui/imgui.h>
#include <imgui/misc/imgui_freetype.h>

ImFont* g_font_ui = nullptr;
ImFont* g_font_esp = nullptr;
ImFont* g_font_geist = nullptr;
ImFont* g_font_icons = nullptr;

bool load_font()
{
    ImGuiIO& io = ImGui::GetIO();
    io.Fonts->SetFontLoader(ImGuiFreeType::GetFontLoader());
    io.Fonts->FontLoaderFlags = 0;
    ImFontConfig cfg{};
    cfg.FontLoaderFlags = ImGuiFreeTypeLoaderFlags_LightHinting;
    cfg.PixelSnapH = true;
    cfg.OversampleH = 2;
    cfg.OversampleV = 2;
    cfg.RasterizerDensity = 1.f;
    cfg.FontDataOwnedByAtlas = true;
    g_font_ui = io.Fonts->AddFontFromMemoryCompressedTTF(font_fs_tahoma_compressed_data, (int)font_fs_tahoma_compressed_size, 13.f, &cfg);
    if (!g_font_ui)
        return false;
    cfg.FontDataOwnedByAtlas = false;
    const unsigned char* esp = nullptr;
    unsigned esp_n = 0;
    if (!embed_get(IDR_FONT_ESP, esp, esp_n))
        return false;
    g_font_esp = add_mem(io, (void*)esp, (int)esp_n, 13.f, cfg);
    if (!g_font_esp)
        return false;
    const unsigned char* geo = nullptr;
    unsigned geo_n = 0;
    if (embed_get(IDR_FONT_UI, geo, geo_n)) {
        static const ImWchar geist_ranges[] = { 0x0020, 0x00FF, 0x221E, 0x221E, 0 };
        ImFontConfig gc = cfg;
        gc.FontDataOwnedByAtlas = false;
        gc.FontLoaderFlags = 0;
        gc.PixelSnapH = true;
        gc.OversampleH = 3;
        gc.OversampleV = 3;
        gc.SizePixels = 13.f;
        gc.GlyphRanges = geist_ranges;
        g_font_geist = io.Fonts->AddFontFromMemoryTTF((void*)geo, (int)geo_n, 13.f, &gc);
    }
    const unsigned char* ico = nullptr;
    unsigned ico_n = 0;
    if (embed_get(IDR_FONT_ICON, ico, ico_n)) {
        static const ImWchar icon_ranges[] = { 0xe900, 0xe90c, 0 };
        ImFontConfig ic = cfg;
        ic.FontDataOwnedByAtlas = false;
        ic.FontLoaderFlags = ImGuiFreeTypeLoaderFlags_NoHinting;
        ic.PixelSnapH = false;
        ic.OversampleH = 2;
        ic.OversampleV = 2;
        ic.SizePixels = 64.f;
        ic.GlyphRanges = icon_ranges;
        g_font_icons = io.Fonts->AddFontFromMemoryTTF((void*)ico, (int)ico_n, 64.f, &ic);
    }
    return true;
}

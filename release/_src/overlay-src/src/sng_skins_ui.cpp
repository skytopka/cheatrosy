/*
 * sng_skins_ui.cpp — Visual PNG Tile Grid Skin Changer Page for Verg's New UI
 * ===========================================================================
 * Renders inside Verg's UI (Visuals -> Skins sub-tab) using Verg's live theme
 * palette (ui_accent, ui_face, ui_text, ui_muted, outlined(), lazy_icon())
 * and WIC D3D11 textures loaded from assets\skins\ and sorted_skins_assets\.
 */

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <d3d11.h>
#include <wincodec.h>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <cstdlib>

#include "imgui.h"
#include "imgui_internal.h"
#include "overlay.hpp"
#include "config.hpp"
#include "gui/state/state.h"
#include "gui/lazy/lazy.h"
#include "gui/widgets/outlined/outlined.h"
#include "rrtool/rr_skin.h"

extern "C" void sng_skin_kick(void);

#pragma comment(lib, "windowscodecs.lib")

struct sng_skin_tex_slot {
    int                       loaded;
    ID3D11ShaderResourceView* srv;
    int                       width;
    int                       height;
};

static sng_skin_tex_slot s_tex_cache[2][RR_SKIN_CATALOG_TOTAL_COUNT] = {};
static wchar_t           s_exe_dir[MAX_PATH] = {};
static int               s_exe_dir_init = 0;

static void init_exe_dir() {
    if (s_exe_dir_init) return;
    s_exe_dir_init = 1;
    DWORD len = GetModuleFileNameW(NULL, s_exe_dir, MAX_PATH);
    if (len > 0 && len < MAX_PATH) {
        wchar_t* last_slash = wcsrchr(s_exe_dir, L'\\');
        if (!last_slash) last_slash = wcsrchr(s_exe_dir, L'/');
        if (last_slash) *(last_slash + 1) = L'\0';
    }
}

static ID3D11ShaderResourceView* load_png_wic(
    ID3D11Device*  dev,
    const wchar_t* path,
    int*           out_w,
    int*           out_h
) {
    IWICImagingFactory*       factory   = nullptr;
    IWICBitmapDecoder*        decoder   = nullptr;
    IWICBitmapFrameDecode*    frame     = nullptr;
    IWICFormatConverter*      converter = nullptr;
    ID3D11Texture2D*          tex       = nullptr;
    ID3D11ShaderResourceView* srv       = nullptr;
    UINT w = 0, h = 0;
    BYTE* pixels = nullptr;
    HRESULT hr;

    if (out_w) *out_w = 0;
    if (out_h) *out_h = 0;
    if (!dev || !path || !path[0]) return nullptr;
    if (GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES) return nullptr;

    hr = CoCreateInstance(CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory));
    if (FAILED(hr) || !factory) return nullptr;

    hr = factory->CreateDecoderFromFilename(path, NULL, GENERIC_READ, WICDecodeMetadataCacheOnLoad, &decoder);
    if (SUCCEEDED(hr) && decoder) hr = decoder->GetFrame(0, &frame);
    if (SUCCEEDED(hr) && frame)   hr = frame->GetSize(&w, &h);
    if (SUCCEEDED(hr) && w > 0 && h > 0 && w <= 4096 && h <= 4096) {
        hr = factory->CreateFormatConverter(&converter);
    }
    if (SUCCEEDED(hr) && converter) {
        hr = converter->Initialize(
            frame, GUID_WICPixelFormat32bppRGBA,
            WICBitmapDitherTypeNone, NULL, 0.0f, WICBitmapPaletteTypeCustom
        );
    }
    if (SUCCEEDED(hr)) {
        UINT stride = w * 4U;
        UINT buf_size = stride * h;
        pixels = (BYTE*)std::malloc(buf_size);
        if (pixels) {
            hr = converter->CopyPixels(NULL, stride, buf_size, pixels);
            if (SUCCEEDED(hr)) {
                D3D11_TEXTURE2D_DESC td{};
                td.Width            = w;
                td.Height           = h;
                td.MipLevels        = 1;
                td.ArraySize        = 1;
                td.Format           = DXGI_FORMAT_R8G8B8A8_UNORM;
                td.SampleDesc.Count = 1;
                td.Usage            = D3D11_USAGE_DEFAULT;
                td.BindFlags        = D3D11_BIND_SHADER_RESOURCE;

                D3D11_SUBRESOURCE_DATA init_data{};
                init_data.pSysMem     = pixels;
                init_data.SysMemPitch = stride;

                hr = dev->CreateTexture2D(&td, &init_data, &tex);
                if (SUCCEEDED(hr) && tex) {
                    D3D11_SHADER_RESOURCE_VIEW_DESC sd{};
                    sd.Format              = td.Format;
                    sd.ViewDimension       = D3D11_SRV_DIMENSION_TEXTURE2D;
                    sd.Texture2D.MipLevels = 1;
                    dev->CreateShaderResourceView(tex, &sd, &srv);
                    tex->Release();
                }
            }
            std::free(pixels);
        }
    }

    if (converter) converter->Release();
    if (frame)     frame->Release();
    if (decoder)   decoder->Release();
    if (factory)   factory->Release();

    if (srv) {
        if (out_w) *out_w = (int)w;
        if (out_h) *out_h = (int)h;
    }
    return srv;
}

static const sng_skin_tex_slot* get_entry_texture(
    ID3D11Device* dev,
    uint32_t      catalog_idx,
    int           eff_gender
) {
    int g_idx = (eff_gender == 1) ? 1 : 0;
    if (catalog_idx >= RR_SKIN_CATALOG_TOTAL_COUNT) return nullptr;
    sng_skin_tex_slot* slot = &s_tex_cache[g_idx][catalog_idx];
    if (slot->loaded) return slot;
    if (!dev) return nullptr;

    slot->loaded = 1;
    init_exe_dir();
    const rr_skin_catalog_entry_t* e = &g_rr_skin_catalog[catalog_idx];

    const char* sprite_ascii = (g_idx == 1 && e->female_sprite && e->female_sprite[0])
                                   ? e->female_sprite
                                   : e->male_sprite;
    if (!sprite_ascii || !sprite_ascii[0]) return slot;

    wchar_t sprite_w[128] = {};
    MultiByteToWideChar(CP_UTF8, 0, sprite_ascii, -1, sprite_w, 127);

    const wchar_t* cat_overlay_sub = L"outfit";
    const wchar_t* cat_sorted_sub  = L"outfits_male";
    const wchar_t* g_sub           = (g_idx == 1) ? L"f" : L"m";

    switch (e->category) {
        case RR_SKIN_CAT_OUTFIT_MALE:
            cat_overlay_sub = L"outfit";
            cat_sorted_sub  = L"outfits_male";
            g_sub           = L"m";
            break;
        case RR_SKIN_CAT_OUTFIT_FEMALE:
            cat_overlay_sub = L"outfit";
            cat_sorted_sub  = L"outfits_female";
            g_sub           = L"f";
            break;
        case RR_SKIN_CAT_MASK:
            cat_overlay_sub = L"mask";
            cat_sorted_sub  = (g_idx == 1) ? L"masks_female" : L"masks_male";
            break;
        case RR_SKIN_CAT_BAG:
            cat_overlay_sub = L"bag";
            cat_sorted_sub  = (g_idx == 1) ? L"bags_female" : L"bags_male";
            break;
        case RR_SKIN_CAT_KEYCHAIN:
            cat_overlay_sub = L"keychain";
            cat_sorted_sub  = L"keychains";
            break;
        case RR_SKIN_CAT_WEAPON:
            cat_overlay_sub = L"weapons";
            cat_sorted_sub  = L"weapons\\_all";
            break;
        default:
            break;
    }

    wchar_t candidate_paths[5][MAX_PATH];
    _snwprintf_s(candidate_paths[0], MAX_PATH, _TRUNCATE, L"%sassets\\skins\\%s\\%s\\%s",
                 s_exe_dir, g_sub, cat_overlay_sub, sprite_w);
    _snwprintf_s(candidate_paths[1], MAX_PATH, _TRUNCATE, L"%sassets\\skins\\%s\\%s",
                 s_exe_dir, cat_overlay_sub, sprite_w);
    _snwprintf_s(candidate_paths[2], MAX_PATH, _TRUNCATE, L"%ssorted_skins_assets\\%s\\%s",
                 s_exe_dir, cat_sorted_sub, sprite_w);
    _snwprintf_s(candidate_paths[3], MAX_PATH, _TRUNCATE,
                 L"C:\\all projects\\very veyr secrets\\sng builds\\sng rob run cheat\\antigravity skin changer\\sorted_skins_assets\\%s\\%s",
                 cat_sorted_sub, sprite_w);
    _snwprintf_s(candidate_paths[4], MAX_PATH, _TRUNCATE,
                 L"C:\\all projects\\very veyr secrets\\sng builds\\sng rob run cheat\\antigravity skin changer\\assets\\skins\\%s\\%s",
                 cat_overlay_sub, sprite_w);

    for (int i = 0; i < 5; ++i) {
        slot->srv = load_png_wic(dev, candidate_paths[i], &slot->width, &slot->height);
        if (slot->srv) break;
    }
    return slot;
}

static const char* const k_weapon_groups[] = {
    "All", "JP-7", "DP-9", "KL-545", "M249 LMG", "CB45", "Harris 500",
    "RC 5.56", "Star-H", "SR Reaper", "PDW90", "AP Scalar", "ORDR-12",
    "LBR44", "TAG-12k", "DRM-14", "MC-10", "Vulture 50"
};

static int str_icontains(const char* hay, const char* needle) {
    if (!needle || !needle[0]) return 1;
    if (!hay) return 0;
    size_t nlen = std::strlen(needle);
    for (; *hay; ++hay) {
        if (_strnicmp(hay, needle, nlen) == 0) return 1;
    }
    return 0;
}

static void fit_image_rect(
    ImVec2 box_min,
    ImVec2 box_max,
    int    tex_w,
    int    tex_h,
    ImVec2* out_min,
    ImVec2* out_max
) {
    float bw = box_max.x - box_min.x;
    float bh = box_max.y - box_min.y;
    if (tex_w <= 0 || tex_h <= 0 || bw <= 1.0f || bh <= 1.0f) {
        *out_min = box_min;
        *out_max = box_max;
        return;
    }
    float sx = bw / (float)tex_w;
    float sy = bh / (float)tex_h;
    float scale = (sx < sy) ? sx : sy;
    float dw = (float)tex_w * scale;
    float dh = (float)tex_h * scale;
    out_min->x = box_min.x + (bw - dw) * 0.5f;
    out_min->y = box_min.y + (bh - dh) * 0.5f;
    out_max->x = out_min->x + dw;
    out_max->y = out_min->y + dh;
}

void sng_render_skins_page(
    ImDrawList* draw,
    ImVec2      pa,
    float       pw,
    float       ph,
    ImU32       accent,
    ImU32       black
) {
    static int   s_main_group     = 0; /* 0=Outfit, 1=Mask, 2=Bag, 3=Keychain, 4=Weapons, 5=Beard, 6=Hair, 7=Head, 8=Mark */
    static int   s_sub_cat        = 0;
    static int   s_gender_mode    = RR_SKIN_GENDER_AUTO;
    static int   s_selected_entry = -1;
    static float s_scroll_y[12]   = {};
    static char  s_search[64]     = "";
    static bool  s_sb_hold        = false;
    static float s_sb_grab        = 0.f;

    ID3D11Device* d3d_dev = overlay::g_ov.dev;
    ImGuiIO& io = ImGui::GetIO();
    ImVec2 mp = io.MousePos;

    int eff_gender = (s_gender_mode == RR_SKIN_GENDER_AUTO)
                         ? rr_skin_get_local_gender()
                         : s_gender_mode;

    /* 1. Top Row: Search Bar + Gender Pills (Auto / M / F) + Random Button */
    float bar_h = 24.f;
    float sw_w = pw > 380.f ? 150.f : (pw * 0.34f);
    if (sw_w < 92.f) sw_w = 92.f;

    ImVec2 sb_a(pa.x, pa.y);
    ImVec2 sb_b(pa.x + sw_w, pa.y + bar_h);
    draw->AddRectFilled(sb_a, sb_b, IM_COL32(10, 11, 14, 255), 6.f);
    draw->AddRect(sb_a, sb_b, IM_COL32(87, 97, 107, 56), 5.5f);
    lazy_icon(draw, LI_SEARCH, ImVec2(sb_a.x + 12.f, sb_a.y + 12.f), 5.2f, IM_COL32(87, 97, 107, 255));
    ImGui::SetCursorScreenPos(ImVec2(sb_a.x + 24.f, sb_a.y + 1.f));
    ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.f, 0.f, 0.f, 0.f));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.88f, 0.90f, 0.93f, 1.f));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.f, 4.f));
    ImGui::PushItemWidth(sw_w - 28.f);
    ImGui::InputText("##sng_skin_search", s_search, sizeof(s_search));
    ImGui::PopItemWidth();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(2);
    if (!s_search[0]) {
        ImVec2 ts = ImGui::CalcTextSize("Search skins...");
        draw->AddText(ImGui::GetFont(), ImGui::GetFontSize(),
                      ImVec2(IM_ROUND(sb_a.x + 24.f), IM_ROUND(sb_a.y + (bar_h - ts.y) * 0.5f)),
                      IM_COL32(87, 97, 107, 255), "Search skins...");
    }

    /* Gender selector pills + Random button on right side of top bar */
    static const char* const g_labels[3] = { "Auto", "Male", "Fem" };
    static const int g_modes[3] = { RR_SKIN_GENDER_AUTO, RR_SKIN_GENDER_MALE, RR_SKIN_GENDER_FEMALE };
    float rx = pa.x + pw;

    /* Random button */
    bool trigger_random = false;
    {
        const char* rlbl = "Random";
        ImVec2 rts = ImGui::CalcTextSize(rlbl);
        float rw = rts.x + 14.f;
        rx -= rw;
        ImVec2 ra(rx, pa.y), rb(rx + rw, pa.y + bar_h);
        ImGui::SetCursorScreenPos(ra);
        if (ImGui::InvisibleButton("##sng_skin_rand", ImVec2(rw, bar_h))) {
            trigger_random = true;
        }
        bool rhot = ImGui::IsItemHovered();
        if (rhot) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        draw->AddRectFilled(ra, rb, rhot ? IM_COL32(28, 30, 38, 255) : IM_COL32(14, 15, 20, 255), 6.f);
        draw->AddRect(ra, rb, rhot ? accent : IM_COL32(87, 97, 107, 56), 5.5f);
        outlined(draw, black, ImVec2(IM_ROUND(ra.x + 7.f), IM_ROUND(ra.y + (bar_h - rts.y) * 0.5f)),
                 rhot ? accent : ui_text, rlbl);
        rx -= 4.f;
    }

    for (int g = 2; g >= 0; --g) {
        ImVec2 gts = ImGui::CalcTextSize(g_labels[g]);
        float gw = gts.x + 12.f;
        rx -= gw;
        ImVec2 ga(rx, pa.y), gb(rx + gw, pa.y + bar_h);
        ImGui::SetCursorScreenPos(ga);
        char gid[24];
        ImFormatString(gid, sizeof(gid), "##sng_sgen_%d", g);
        if (ImGui::InvisibleButton(gid, ImVec2(gw, bar_h))) {
            s_gender_mode = g_modes[g];
            g_cfg.skin_gender = (s_gender_mode == RR_SKIN_GENDER_FEMALE) ? 1 : 0;
        }
        bool ghot = ImGui::IsItemHovered();
        if (ghot) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        bool gon = (s_gender_mode == g_modes[g]);
        draw->AddRectFilled(ga, gb, gon ? IM_COL32(34, 30, 12, 255) : (ghot ? IM_COL32(22, 24, 30, 255) : IM_COL32(12, 13, 17, 255)), 6.f);
        draw->AddRect(ga, gb, gon ? accent : IM_COL32(87, 97, 107, 56), 5.5f);
        outlined(draw, black, ImVec2(IM_ROUND(ga.x + 6.f), IM_ROUND(ga.y + (bar_h - gts.y) * 0.5f)),
                 gon ? accent : (ghot ? ui_text : ui_muted), g_labels[g]);
        rx -= 4.f;
    }

    /* 2. Category Pill Row */
    static const char* const cat_labels[5] = {
        "Outfit", "Mask", "Bag", "Keychain", "Weapons"
    };
    float cy = pa.y + bar_h + 6.f;
    float cx = pa.x;
    float c_h = 22.f;
    for (int i = 0; i < 5; ++i) {
        ImVec2 cts = ImGui::CalcTextSize(cat_labels[i]);
        float cw = cts.x + 16.f;
        if (cx + cw > pa.x + pw) {
            cx = pa.x;
            cy += c_h + 4.f;
        }
        ImVec2 ca(cx, cy), cb(cx + cw, cy + c_h);
        ImGui::SetCursorScreenPos(ca);
        char cid[24];
        ImFormatString(cid, sizeof(cid), "##sng_scat_%d", i);
        if (ImGui::InvisibleButton(cid, ImVec2(cw, c_h))) {
            s_main_group = i;
        }
        bool chot = ImGui::IsItemHovered();
        if (chot) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        bool con = (s_main_group == i);
        draw->AddRectFilled(ca, cb, con ? IM_COL32(34, 30, 12, 255) : (chot ? IM_COL32(22, 24, 30, 255) : IM_COL32(12, 13, 17, 255)), 5.5f);
        draw->AddRect(ca, cb, con ? accent : IM_COL32(87, 97, 107, 56), 5.5f);
        outlined(draw, black, ImVec2(IM_ROUND(ca.x + 8.f), IM_ROUND(ca.y + (c_h - cts.y) * 0.5f)),
                 con ? accent : (chot ? ui_text : ui_muted), cat_labels[i]);
        cx += cw + 5.f;
    }

    rr_skin_category_t active_cat;
    switch (s_main_group) {
        case 0: active_cat = (eff_gender == 1) ? RR_SKIN_CAT_OUTFIT_FEMALE : RR_SKIN_CAT_OUTFIT_MALE; break;
        case 1: active_cat = RR_SKIN_CAT_MASK;     break;
        case 2: active_cat = RR_SKIN_CAT_BAG;      break;
        case 3: active_cat = RR_SKIN_CAT_KEYCHAIN; break;
        default: active_cat = RR_SKIN_CAT_WEAPON;  break;
    }

    float grid_y0 = cy + c_h + 6.f;

    /* 3. Optional Weapon Filter Strip when Weapons tab is active */
    if (active_cat == RR_SKIN_CAT_WEAPON) {
        float wx = pa.x;
        float wy = grid_y0;
        int w_count = (int)(sizeof(k_weapon_groups) / sizeof(k_weapon_groups[0]));
        for (int w = 0; w < w_count; ++w) {
            ImVec2 wts = ImGui::CalcTextSize(k_weapon_groups[w]);
            float ww = wts.x + 10.f;
            if (wx + ww > pa.x + pw) {
                wx = pa.x;
                wy += 20.f;
            }
            ImVec2 wa(wx, wy), wb(wx + ww, wy + 18.f);
            ImGui::SetCursorScreenPos(wa);
            char wid[24];
            ImFormatString(wid, sizeof(wid), "##sng_swpn_%d", w);
            if (ImGui::InvisibleButton(wid, ImVec2(ww, 18.f))) {
                s_sub_cat = w;
                s_scroll_y[active_cat] = 0.f;
            }
            bool whot = ImGui::IsItemHovered();
            if (whot) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            bool won = (s_sub_cat == w);
            draw->AddRectFilled(wa, wb, won ? IM_COL32(34, 30, 12, 255) : (whot ? IM_COL32(22, 24, 30, 255) : IM_COL32(12, 13, 17, 255)), 4.5f);
            draw->AddRect(wa, wb, won ? accent : IM_COL32(87, 97, 107, 45), 4.5f);
            outlined(draw, black, ImVec2(IM_ROUND(wa.x + 5.f), IM_ROUND(wa.y + (18.f - wts.y) * 0.5f)),
                     won ? accent : (whot ? ui_text : ui_muted), k_weapon_groups[w]);
            wx += ww + 3.f;
        }
        grid_y0 = wy + 22.f;
    }

    /* 4. Filter Catalog Entries */
    uint32_t filtered[RR_SKIN_CATALOG_TOTAL_COUNT];
    int filtered_n = 0;
    for (uint32_t i = 0; i < RR_SKIN_CATALOG_TOTAL_COUNT; ++i) {
        const rr_skin_catalog_entry_t* e = &g_rr_skin_catalog[i];
        if (e->category != active_cat) continue;
        if (active_cat == RR_SKIN_CAT_WEAPON && s_sub_cat > 0) {
            const char* wanted_w = k_weapon_groups[s_sub_cat];
            if (!e->weapon_group || std::strcmp(e->weapon_group, wanted_w) != 0) continue;
        }
        if (s_search[0] != '\0') {
            if (!str_icontains(e->display_name, s_search) &&
                !str_icontains(e->field_id, s_search) &&
                !str_icontains(e->runtime_id, s_search)) {
                continue;
            }
        }
        filtered[filtered_n++] = i;
    }

    if (trigger_random && filtered_n > 0) {
        int pick = (int)(GetTickCount() % (DWORD)filtered_n);
        uint32_t cidx = filtered[pick];
        s_selected_entry = (int)cidx;
        rr_skin_request_apply_ex(active_cat, g_rr_skin_catalog[cidx].field_id, s_gender_mode);
        sng_skin_kick();
        if (s_main_group >= 0 && s_main_group < 8) {
            strncpy_s(g_cfg.skin_last_id[s_main_group], sizeof(g_cfg.skin_last_id[s_main_group]),
                      g_rr_skin_catalog[cidx].field_id, _TRUNCATE);
            g_cfg.save();
        }
    }

    /* 5. Visual PNG Tile Grid */
    const int   cols       = 4;
    const float gap        = 8.f;
    const float footer_h   = 22.f;
    const float grid_h     = (pa.y + ph - footer_h - 4.f) - grid_y0;
    const float grid_w     = pw - 8.f;
    const float tile_w     = (grid_w - gap * (cols - 1)) / (float)cols;
    const float tile_h     = tile_w * 1.12f;
    const int   total_rows = (filtered_n + cols - 1) / cols;
    const float content_h  = (total_rows > 0) ? (total_rows * (tile_h + gap) - gap) : 0.f;
    const float max_scroll = (content_h > grid_h && grid_h > 0.f) ? (content_h - grid_h) : 0.f;

    ImVec2 gmin(pa.x, grid_y0);
    ImVec2 gmax(pa.x + grid_w, grid_y0 + (grid_h > 24.f ? grid_h : 24.f));

    if (max_scroll > 0.f && mp.x >= gmin.x && mp.x <= pa.x + pw && mp.y >= gmin.y && mp.y <= gmax.y && io.MouseWheel != 0.f) {
        s_scroll_y[active_cat] -= io.MouseWheel * (tile_h + gap) * 0.65f;
        io.MouseWheel = 0.f;
    }
    if (s_scroll_y[active_cat] < 0.f)        s_scroll_y[active_cat] = 0.f;
    if (s_scroll_y[active_cat] > max_scroll) s_scroll_y[active_cat] = max_scroll;

    draw->PushClipRect(gmin, gmax, true);

    for (int idx = 0; idx < filtered_n; ++idx) {
        uint32_t cat_idx = filtered[idx];
        const rr_skin_catalog_entry_t* e = &g_rr_skin_catalog[cat_idx];
        int r = idx / cols;
        int c = idx % cols;

        ImVec2 tp(gmin.x + c * (tile_w + gap), gmin.y + r * (tile_h + gap) - s_scroll_y[active_cat]);
        ImVec2 tb(tp.x + tile_w, tp.y + tile_h);

        if (tb.y < gmin.y) continue;
        if (tp.y > gmax.y) break;

        bool selected = (s_selected_entry == (int)cat_idx);
        bool hovered  = (mp.x >= tp.x && mp.x <= tb.x && mp.y >= tp.y && mp.y <= tb.y && mp.y >= gmin.y && mp.y <= gmax.y);

        ImU32 tbg = selected ? IM_COL32(28, 26, 15, 255) : (hovered ? IM_COL32(20, 22, 28, 255) : IM_COL32(12, 13, 17, 255));
        ImU32 tbd = selected ? accent : (hovered ? IM_COL32(120, 130, 145, 115) : IM_COL32(87, 97, 107, 45));
        draw->AddRectFilled(tp, tb, tbg, 6.f);
        draw->AddRect(tp, tb, tbd, 5.5f, 0, selected ? 1.6f : 1.f);

        const sng_skin_tex_slot* tex = get_entry_texture(d3d_dev, cat_idx, eff_gender);
        ImVec2 img_min(tp.x + 6.f, tp.y + 5.f);
        ImVec2 img_max(tb.x - 6.f, tb.y - 24.f);
        if (tex && tex->srv) {
            ImVec2 im0, im1;
            fit_image_rect(img_min, img_max, tex->width, tex->height, &im0, &im1);
            draw->AddImage((ImTextureID)tex->srv, im0, im1, ImVec2(0, 0), ImVec2(1, 1), IM_COL32(255, 255, 255, 255));
        }

        if (e->is_new) {
            ImVec2 nb0(tb.x - 32.f, tp.y + 5.f);
            ImVec2 nb1(tb.x - 4.f, tp.y + 18.f);
            draw->AddRectFilled(nb0, nb1, IM_COL32(16, 48, 24, 240), 3.5f);
            draw->AddRect(nb0, nb1, IM_COL32(72, 235, 110, 200), 3.5f);
            ImVec2 nts = ImGui::CalcTextSize("NEW");
            outlined(draw, black, ImVec2(nb0.x + (28.f - nts.x) * 0.5f, nb0.y + (13.f - nts.y) * 0.5f),
                     IM_COL32(72, 235, 110, 255), "NEW");
        }

        char label[64] = "";
        if (e->weapon_group && active_cat == RR_SKIN_CAT_WEAPON && s_sub_cat == 0) {
            std::snprintf(label, sizeof(label), "%s: %s", e->weapon_group, e->display_name);
        } else {
            strncpy_s(label, sizeof(label), e->display_name, _TRUNCATE);
        }
        ImVec2 lsz = ImGui::CalcTextSize(label);
        float max_tw = tile_w - 8.f;
        while (lsz.x > max_tw && std::strlen(label) > 4) {
            label[std::strlen(label) - 1] = '\0';
            lsz = ImGui::CalcTextSize(label);
        }
        outlined(draw, black, ImVec2(IM_ROUND(tp.x + (tile_w - lsz.x) * 0.5f), IM_ROUND(tb.y - 19.f)),
                 selected ? accent : ui_text, label);

        ImGui::SetCursorScreenPos(tp);
        char hit_id[32];
        ImFormatString(hit_id, sizeof(hit_id), "##sng_stile_%u", cat_idx);
        if (ImGui::InvisibleButton(hit_id, ImVec2(tile_w, tile_h))) {
            s_selected_entry = (int)cat_idx;
            rr_skin_request_apply_ex(active_cat, e->field_id, s_gender_mode);
            sng_skin_kick();
            if (s_main_group >= 0 && s_main_group < 8) {
                strncpy_s(g_cfg.skin_last_id[s_main_group], sizeof(g_cfg.skin_last_id[s_main_group]),
                          e->field_id, _TRUNCATE);
                g_cfg.save();
            }
        }
        if (hovered) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    }

    draw->PopClipRect();

    /* 6. Scrollbar */
    if (max_scroll > 0.f) {
        float sb_x0 = pa.x + pw - 5.f;
        float sb_x1 = pa.x + pw - 1.f;
        float list_h = gmax.y - gmin.y;
        float th_h = list_h * (list_h / content_h);
        if (th_h < 18.f) th_h = 18.f;
        if (th_h > list_h) th_h = list_h;
        float th_y = gmin.y + (list_h - th_h) * (s_scroll_y[active_cat] / max_scroll);
        bool on_sb = mp.x >= sb_x0 - 2.f && mp.x <= sb_x1 + 2.f && mp.y >= gmin.y && mp.y <= gmax.y;
        if (s_sb_hold) {
            if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
                float span = list_h - th_h;
                if (span < 1.f) span = 1.f;
                s_scroll_y[active_cat] = (mp.y - s_sb_grab - gmin.y) / span * max_scroll;
                if (s_scroll_y[active_cat] < 0.f) s_scroll_y[active_cat] = 0.f;
                if (s_scroll_y[active_cat] > max_scroll) s_scroll_y[active_cat] = max_scroll;
            } else {
                s_sb_hold = false;
            }
        } else if (on_sb && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            s_sb_hold = true;
            s_sb_grab = mp.y - th_y;
        }
        th_y = gmin.y + (list_h - th_h) * (s_scroll_y[active_cat] / max_scroll);
        draw->AddRectFilled(ImVec2(sb_x0, gmin.y), ImVec2(sb_x1, gmax.y), ui_face, 2.f);
        draw->AddRectFilled(ImVec2(sb_x0, th_y), ImVec2(sb_x1, th_y + th_h), (s_sb_hold || on_sb) ? accent : ui_held, 2.f);
    }

    /* 7. Footer Status Bar */
    {
        char status_msg[160] = "";
        rr_skin_status_t st = rr_skin_get_status_detail(status_msg, sizeof(status_msg));
        ImU32 st_col = ui_muted;
        if (st == RR_SKIN_STATUS_APPLIED_VERIFIED) st_col = IM_COL32(72, 235, 110, 255);
        else if (st == RR_SKIN_STATUS_APPLIED_LOADING || st == RR_SKIN_STATUS_PENDING_CONTEXT) st_col = accent;
        else if (st < 0) st_col = IM_COL32(255, 110, 120, 255);

        /* Per-category init dots. Upper case = that description class is
         * materialised and the tab applies instantly; lower case = IL2CPP has
         * not run Class::Init for it yet, so a click queues instead of
         * appearing to do nothing. Order matches rr_skin_category_t. */
        static const char k_warm_ch[6] = { 'O', 'F', 'M', 'B', 'K', 'W' };
        static const char k_cold_ch[6] = { 'o', 'f', 'm', 'b', 'k', 'w' };
        uint32_t warm = rr_skin_get_warm_mask();
        char dots[16];
        int di;
        for (di = 0; di < 6; ++di) {
            dots[di * 2]     = (warm & (1u << di)) ? k_warm_ch[di] : k_cold_ch[di];
            dots[di * 2 + 1] = (di == 5) ? '\0' : ' ';
        }
        dots[12] = '\0';

        uint32_t pend = rr_skin_get_pending_ms();
        char wait_txt[24];
        if (pend > 0) {
            std::snprintf(wait_txt, sizeof(wait_txt), "  %us", (unsigned)(pend / 1000u));
        } else {
            wait_txt[0] = '\0';
        }

        char full_footer[300];
        std::snprintf(full_footer, sizeof(full_footer),
                      "Items: %d   |   %s   |   init %s%s   |   %s",
                      filtered_n, eff_gender == 1 ? "Female" : "Male", dots, wait_txt,
                      status_msg[0] ? status_msg : "Idle (click any tile to apply)");
        outlined(draw, black, ImVec2(pa.x, pa.y + ph - 18.f), st_col, full_footer);
    }
}

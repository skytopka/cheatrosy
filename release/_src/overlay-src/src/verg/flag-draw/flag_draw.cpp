#include "flag_draw.h"
#include "flag-read/flag_read.h"
#include "load-flag-font/load_flag_font.h"
#include <cmath>

void flag_draw(ImDrawList* dl, float x, float y, float bottom, unsigned flags, unsigned mask, unsigned col, int team)
{
    ImFont* font = g_font_flag ? g_font_flag : ImGui::GetFont();
    float size = 9.f;
    static const char* name[11] = {
        "knocked", "reload", "armor", "melee", "cuffing",
        "cuffed", "arrest", "surrender", "crouch", "sprint", "vehicle"
    };
    static const unsigned bit[11] = {
        fl_knocked, fl_reload, fl_armor, fl_melee, fl_cuffing,
        fl_cuffed, fl_arrest, fl_surrender, fl_crouch, fl_sprint, fl_vehicle
    };
    unsigned show = flags & mask;
    if ((!show && !team) || !font)
        return;
    ImFontBaked* baked = font->GetFontBaked(size);
    ImU32 c = IM_COL32(col & 255, (col >> 8) & 255, (col >> 16) & 255, col >> 24);
    ImU32 k = IM_COL32(0, 0, 0, col >> 24);
    float yy = 0.f;
    bool placed = false;
    auto row = [&](const char* text) {
        float gx = 0.f;
        float gy = 0.f;
        float gy1 = 0.f;
        bool any = false;
        for (const char* p = text; *p; p++) {
            const ImFontGlyph* g = baked->FindGlyph((ImWchar)(unsigned char)*p);
            if (!g || !g->Visible)
                continue;
            if (!any || g->X0 < gx)
                gx = g->X0;
            if (!any || g->Y0 < gy)
                gy = g->Y0;
            if (!any || g->Y1 > gy1)
                gy1 = g->Y1;
            any = true;
        }
        float tx = floorf(x + 3.f - gx + 0.5f);
        float at = placed ? yy : floorf(y + 1.f - gy + 0.5f);
        if (at + gy1 > bottom)
            return;
        if (!placed) {
            yy = at;
            placed = true;
        }
        dl->AddText(font, size, ImVec2(tx + 1.f, yy), k, text);
        dl->AddText(font, size, ImVec2(tx - 1.f, yy), k, text);
        dl->AddText(font, size, ImVec2(tx, yy + 1.f), k, text);
        dl->AddText(font, size, ImVec2(tx, yy - 1.f), k, text);
        dl->AddText(font, size, ImVec2(tx + 1.f, yy + 1.f), k, text);
        dl->AddText(font, size, ImVec2(tx - 1.f, yy - 1.f), k, text);
        dl->AddText(font, size, ImVec2(tx + 1.f, yy - 1.f), k, text);
        dl->AddText(font, size, ImVec2(tx - 1.f, yy + 1.f), k, text);
        dl->AddText(font, size, ImVec2(tx, yy), c, text);
        yy += size;
    };
    if (team == 2)
        row("friend");
    else if (team)
        row("teammate");
    for (int i = 0; i < 11; i++) {
        if (!(show & bit[i]))
            continue;
        row(name[i]);
    }
}

#include "world_label.h"
#include <cmath>

void world_label(ImDrawList* dl, ImFont* f, float sz, const wl_plan& p, const world_cfg& c, float x, float y, float am)
{
    auto fade = [&](unsigned col) {
        unsigned a = (unsigned)((float)(col >> 24) * am);
        if (a > 255)
            a = 255;
        return (col & 0x00ffffffu) | (a << 24);
    };
    auto snap = [](float v) {
        return floorf(v + 0.5f);
    };
    float lh = sz + (float)c.spacing;
    if (c.plate)
        dl->AddRectFilled(ImVec2(snap(x) - 3.f, snap(y) - 1.f), ImVec2(snap(x + p.w) + 3.f, snap(y + p.h) + 1.f), fade(c.plate_col));
    auto put = [&](float tx, float ty, unsigned col, const char* s) {
        unsigned k = fade(0xff000000u);
        if (c.outline == 2) {
            dl->AddText(f, sz, ImVec2(tx - 1.f, ty), k, s);
            dl->AddText(f, sz, ImVec2(tx + 1.f, ty), k, s);
            dl->AddText(f, sz, ImVec2(tx, ty - 1.f), k, s);
            dl->AddText(f, sz, ImVec2(tx, ty + 1.f), k, s);
        } else if (c.outline == 1) {
            dl->AddText(f, sz, ImVec2(tx + 1.f, ty + 1.f), k, s);
        }
        dl->AddText(f, sz, ImVec2(tx, ty), fade(col), s);
    };
    float gap = sz * 0.45f;
    for (int i = 0; i < p.n; i++) {
        const wl_line& L = p.l[i];
        float ly = snap(y + (float)i * lh);
        float lx = snap(c.align == 0 ? x + (p.w - L.w) * 0.5f : x);
        if (L.dot) {
            float dy = ly + snap((sz - 4.f) * 0.5f);
            dl->AddRectFilled(ImVec2(lx - 1.f, dy - 1.f), ImVec2(lx + 5.f, dy + 5.f), fade(0xff000000u));
            dl->AddRectFilled(ImVec2(lx, dy), ImVec2(lx + 4.f, dy + 4.f), fade(L.dot_col));
            lx += sz * 0.7f;
        }
        for (int k = 0; k < L.n; k++) {
            put(lx, ly, L.s[k].col, L.s[k].t);
            lx += L.s[k].w + gap;
        }
    }
}

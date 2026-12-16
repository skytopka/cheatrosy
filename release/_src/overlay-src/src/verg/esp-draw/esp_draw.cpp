#include "esp_draw.h"
#include "world-draw/world_draw.h"
#include "diag-hitch/diag_hitch.h"
#include "esp-cache/esp_cache.h"
#include "esp-snap-get/esp_snap_get.h"
#include "esp-project/esp_project.h"
#include "font/load-font/load_font.h"
#include "item-icon/item_icon.h"
#include "flag-draw/flag_draw.h"
#include "radar-draw/radar_draw.h"
#include "arrow-draw/arrow_draw.h"
#include "dx9-init/dx9_init.h"
#include "flag-read/flag_read.h"
#include "cam-mod/cam_mod.h"
#include <imgui/imgui.h>
#include <imgui/imgui_internal.h>
#include <Windows.h>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstring>

static void map_esp_draw(const esp_frame* fr, const cam_map_state& ms, int sw, int sh)
{
    if (sw <= 0 || sh <= 0 || ms.cam_size < 1.f)
        return;

    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    ImFont* font = g_font_ui ? g_font_ui : ImGui::GetFont();
    float ui_scale = (float)sh / 1080.f;
    if (ui_scale < 0.8f) ui_scale = 0.8f;
    if (ui_scale > 2.0f) ui_scale = 2.0f;

    float margin = ui_scale * 6.f;
    float max_y = (float)sh * 0.9462963f;
    float scale = ((float)sh * 0.5f) / ms.cam_size;
    float rad = ms.rot_deg * 0.0174532924f;
    float sr = sinf(rad);
    float cr = cosf(rad);
    float half_w = (float)sw * 0.5f;
    float half_h = (float)sh * 0.5f;

    auto project_xz = [&](float wx, float wz, float& sx, float& sy) -> bool {
        if (wx != wx || wz != wz)
            return false;
        float dx = wx - ms.cx;
        float dz = wz - ms.cz;
        sx = ((dx * cr) - (dz * sr)) * scale + half_w;
        sy = half_h - (((dz * cr) + (dx * sr)) * scale);
        return sx >= margin && sx <= (float)sw - margin && sy >= margin && sy <= max_y;
    };

    auto paint = [&](float x, float y, const char* txt, float fsz, ImU32 col) {
        if (!font || !txt || !txt[0])
            return;
        ImU32 blk = IM_COL32(0, 0, 0, 235);
        dl->AddText(font, fsz, ImVec2(x - 1.f, y), blk, txt);
        dl->AddText(font, fsz, ImVec2(x + 1.f, y), blk, txt);
        dl->AddText(font, fsz, ImVec2(x, y - 1.f), blk, txt);
        dl->AddText(font, fsz, ImVec2(x, y + 1.f), blk, txt);
        dl->AddText(font, fsz, ImVec2(x, y), col, txt);
    };

    auto col_u32 = [](unsigned c) {
        return IM_COL32(c & 255, (c >> 8) & 255, (c >> 16) & 255, (c >> 24) ? (c >> 24) : 255);
    };

    if (!fr)
        return;

    float ref_x = fr->pos[0], ref_y = fr->pos[1], ref_z = fr->pos[2];
    bool has_ref = (ref_x == ref_x && ref_z == ref_z && (ref_x != 0.f || ref_z != 0.f));

    unsigned who = g_scr_radar_who.load();
    unsigned mask = g_scr_radar_mask.load();
    float dot_r = 3.6f * ui_scale;
    float fsz = 12.f * ui_scale;
    if (fsz < 10.f) fsz = 10.f;
    if (fsz > 18.f) fsz = 18.f;

    for (int i = 0; i < fr->n; i++) {
        const esp_ent& e = fr->e[i];
        bool manual_fr = esp_friend_has(e.id, e.name);
        bool team = (g_esp_friend.load() && e.mate != 0);
        if (!manual_fr) {
            if (team && g_esp_friend_mode.load() == 0)
                continue;
            int bit = e.role == 1 ? 1 : (e.role == 2 ? 2 : 4);
            if ((who & (unsigned)bit) == 0)
                continue;
        }

        float sx = 0.f, sy = 0.f;
        if (!project_xz(e.fx, e.fz, sx, sy))
            continue;

        int ri = e.role == 1 ? 0 : (e.role == 2 ? 1 : 2);
        ImU32 dc = col_u32(g_esp_fac_box[ri].load());
        if (manual_fr)
            dc = IM_COL32(95, 245, 130, 255);
        else if (team && g_esp_friend_mode.load() == 1)
            dc = col_u32(g_esp_friend_col.load());
        else if (e.flags & fl_knocked)
            dc = IM_COL32(255, 85, 85, 235);

        if (mask & 1u) {
            dl->AddCircleFilled(ImVec2(sx, sy), dot_r + 1.4f, IM_COL32(0, 0, 0, 220), 14);
            dl->AddCircleFilled(ImVec2(sx, sy), dot_r, dc, 14);
            if (e.flags & fl_vehicle)
                dl->AddCircle(ImVec2(sx, sy), dot_r + 2.5f, IM_COL32(255, 200, 60, 220), 14, 1.3f);
        }

        float tx = sx + dot_r + 4.f;
        float ty = sy - fsz * 0.5f;
        if ((mask & 8u) && e.name[0]) {
            paint(tx, ty, e.name, fsz, dc);
            ty += fsz;
        }
        if ((mask & 2u)) {
            const char* rname = e.role == 1 ? "Cop" : (e.role == 2 ? "Robber" : "Citizen");
            paint(tx, ty, rname, fsz * 0.9f, IM_COL32(220, 225, 235, 230));
            ty += fsz * 0.9f;
        }
        if ((mask & 16u) && e.item[0]) {
            paint(tx, ty, e.item, fsz * 0.9f, IM_COL32(215, 215, 215, 225));
            ty += fsz * 0.9f;
        }
        if ((mask & 4u) && has_ref) {
            float ddx = e.fx - ref_x, ddy = e.fy - ref_y, ddz = e.fz - ref_z;
            int dm = (int)(sqrtf(ddx * ddx + ddy * ddy + ddz * ddz) + 0.5f);
            char dtxt[16];
            std::snprintf(dtxt, sizeof dtxt, "%dm", dm);
            paint(tx, ty, dtxt, fsz * 0.9f, IM_COL32(200, 205, 215, 220));
        }
    }

    if (has_ref) {
        float sx = 0.f, sy = 0.f;
        if (project_xz(ref_x, ref_z, sx, sy)) {
            dl->AddCircleFilled(ImVec2(sx, sy), dot_r + 1.5f, IM_COL32(0, 0, 0, 230), 14);
            dl->AddCircleFilled(ImVec2(sx, sy), dot_r, IM_COL32(90, 255, 110, 255), 14);
        }
    }
}

void esp_draw()
{
    esp_frame fr{};
    bool have_fr = esp_snap_get(fr);
    {
        cam_map_state ms{};
        if (g_map_esp_on.load() && cam_mod_map_get(ms) && ms.active) {
            map_esp_draw(have_fr ? &fr : nullptr, ms, g_esp_w.load(), g_esp_h.load());
            return;
        }
    }
    if (g_aim_fov.load() && g_esp_w.load() > 0) {
        unsigned fc = g_aim_fov_col.load();
        ImU32 col = IM_COL32(fc & 255, (fc >> 8) & 255, (fc >> 16) & 255, fc >> 24);
        ImU32 edge = IM_COL32(0, 0, 0, fc >> 24);
        ImDrawList* dl = ImGui::GetBackgroundDrawList();
        ImVec2 c(g_esp_w.load() * 0.5f, g_esp_h.load() * 0.5f);
        float rad = (float)g_aim_fov_r.load();
        int style = g_aim_fov_style.load();
        auto poly = [&](float r, ImU32 ccol, float rot, bool fill) {
            if (r < 1.f)
                return;
            ImVec2 p[10];
            for (int i = 0; i < 10; i++) {
                float a = rot + i * 6.2831853f / 10.f;
                p[i] = ImVec2(c.x + cosf(a) * r, c.y + sinf(a) * r);
            }
            if (fill)
                dl->AddConvexPolyFilled(p, 10, ccol);
            dl->AddPolyline(p, 10, ccol, ImDrawFlags_Closed, 1.f);
        };
        if (style == 1) {
            dl->AddCircle(c, rad + 1.f, edge, 64, 1.f);
            dl->AddCircle(c, rad, col, 64, 1.f);
            dl->AddCircle(c, rad - 1.f, edge, 64, 1.f);
        } else {
            float rot = style == 2 ? (float)ImGui::GetTime() * 1.2f : -1.5707963f;
            bool fill = style == 2;
            poly(rad + 1.f, edge, rot, false);
            poly(rad, col, rot, fill);
            poly(rad - 1.f, edge, rot, false);
        }
    }
    esp_cam_sample cam{};
    bool have_cam = have_fr && fr.fov >= 5.f && fr.fov <= 170.f;
    if (have_cam) {
        std::memcpy(cam.cam, fr.cam, sizeof cam.cam);
        std::memcpy(cam.fwd, fr.fwd, sizeof cam.fwd);
        std::memcpy(cam.right, fr.right, sizeof cam.right);
        std::memcpy(cam.up, fr.up, sizeof cam.up);
        cam.fov = fr.fov;
        cam.qpc = fr.qpc;
    }
    world_draw(have_cam ? &cam : nullptr);
    if (!have_fr || !have_cam) {
        if (g_scr_radar.load())
            radar_draw(nullptr, nullptr);
        return;
    }
    LARGE_INTEGER qpf, now;
    QueryPerformanceFrequency(&qpf);
    QueryPerformanceCounter(&now);
    int snap_age = fr.qpc && qpf.QuadPart ? (int)((now.QuadPart - fr.qpc) * 1000 / qpf.QuadPart) : 0;
    int cam_age = cam.qpc && qpf.QuadPart ? (int)((now.QuadPart - cam.qpc) * 1000 / qpf.QuadPart) : 0;
    g_diag[dg_cam_age].store(cam_age);
    g_diag[dg_snap_age].store(snap_age);
    if (!fr.qpc || !qpf.QuadPart) {
        if (g_scr_radar.load())
            radar_draw(&cam, nullptr);
        return;
    }
    esp_frame& cur = fr;
    constexpr float head_up = 0.08f;
    constexpr float head_r = 0.11f;
    int box = g_esp_box.load();
    int fill = g_esp_fill.load();
    int skel = g_esp_skel.load();
    int nick = g_esp_name.load();
    int cat = g_esp_cat.load();
    int head = g_esp_head.load();
    int dbg = g_esp_dbg.load();
    int item = g_esp_item.load();
    int item_mode = g_esp_item_mode.load();
    int dist_on = g_esp_dist.load();
    int cham = g_cham_on.load();
    int cham_w = g_cham_wall.load();
    int sw = g_esp_w.load();
    int sh = g_esp_h.load();
    if (g_scr_radar.load())
        radar_draw(&cam, &cur);
    if (g_scr_arrow.load())
        arrow_draw(cam, cur);
    if ((!box && !fill && !skel && !nick && !cat && !head && !dbg && !item && !dist_on && !cham && !cham_w && !g_esp_flag_mask.load() && esp_friend_count() <= 0) || sw <= 0 || sh <= 0 || !cur.n)
        return;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    auto col = [](unsigned c) {
        return IM_COL32(c & 255, (c >> 8) & 255, (c >> 16) & 255, (c >> 24) & 255);
    };
    auto snap = [](float v) {
        return floorf(v + 0.5f);
    };
    static const signed char up[19][3] = {
        { -1, -1, -1 }, { 0, -1, -1 }, { 1, 0, -1 }, { 2, 1, 0 }, { 3, 2, 1 },
        { -1, -1, -1 }, { -1, -1, -1 }, { 3, 2, 1 }, { 3, 2, 1 },
        { 7, -1, -1 }, { 8, -1, -1 }, { 9, -1, -1 }, { 10, -1, -1 },
        { 0, -1, -1 }, { 0, -1, -1 }, { 13, -1, -1 }, { 14, -1, -1 }, { 15, -1, -1 }, { 16, -1, -1 }
    };
    static const float oct[8][2] = {
        { 0.9239f, 0.3827f }, { 0.3827f, 0.9239f }, { -0.3827f, 0.9239f }, { -0.9239f, 0.3827f },
        { -0.9239f, -0.3827f }, { -0.3827f, -0.9239f }, { 0.3827f, -0.9239f }, { 0.9239f, -0.3827f }
    };
    unsigned boxc = g_esp_box_col.load();
    unsigned fillc = g_esp_fill_col.load();
    unsigned namec = g_esp_name_col.load();
    unsigned skelc = g_esp_skel_col.load();
    unsigned headc = g_esp_head_col.load();
    unsigned itemc = g_esp_item_col.load();
    unsigned cham_raw_col = cham ? g_cham_col.load() : g_cham_wall_col.load();
    float cham_px_scale = 0.5f * (float)sh / tanf((cam.fov >= 5.f ? cam.fov : 60.f) * 3.14159265f / 360.f);
    ImU32 bc = col(boxc);
    ImU32 fc = col(fillc);
    ImU32 kc = IM_COL32(0, 0, 0, boxc >> 24);
    ImU32 nc = col(namec);
    ImU32 nk = IM_COL32(0, 0, 0, namec >> 24);
    ImU32 sc = col(skelc);
    ImU32 sk = IM_COL32(0, 0, 0, skelc >> 24);
    ImU32 hc = col(headc);
    ImU32 hk = IM_COL32(0, 0, 0, headc >> 24);
    ImU32 ic = col(itemc);
    ImU32 ik = IM_COL32(0, 0, 0, itemc >> 24);
    ImFont* font = g_font_esp ? g_font_esp : ImGui::GetFont();
    ImFont* px = g_font_ui ? g_font_ui : ImGui::GetFont();
    float fsz = font->LegacySize;
    float psz = px->LegacySize;
    float tsz = fsz - 3.f;
    const ImFontGlyph* cap = font->GetFontBaked(tsz)->FindGlyph((ImWchar)'H');
    auto extent = [&](const char* s, float* y0, float* y1) {
        ImFontBaked* baked = font->GetFontBaked(tsz);
        const char* end = s + strlen(s);
        bool any = false;
        for (const char* p = s; p < end;) {
            unsigned int c = 0;
            int n = ImTextCharFromUtf8(&c, p, end);
            if (n <= 0)
                break;
            p += n;
            const ImFontGlyph* g = c ? baked->FindGlyph((ImWchar)c) : nullptr;
            if (!g || !g->Visible)
                continue;
            if (!any || g->Y0 < *y0)
                *y0 = g->Y0;
            if (!any || g->Y1 > *y1)
                *y1 = g->Y1;
            any = true;
        }
        return any;
    };
    if (dbg) {
        long long newest = 0;
        for (int i = 0; i < cur.n; i++) {
            if (cur.e[i].ts > newest)
                newest = cur.e[i].ts;
        }
        const char* tag[3] = { "R", "S", "B" };
        const ImU32 dc[3] = { IM_COL32(255, 0, 0, 255), IM_COL32(0, 255, 0, 255), IM_COL32(0, 160, 255, 255) };
        for (int i = 0; i < cur.n; i++) {
            const esp_ent& e = cur.e[i];
            const float* p[3] = { e.rep, e.sm, e.root };
            auto dd = [&](int a, int b) {
                if (!((e.src >> a) & 1) || !((e.src >> b) & 1))
                    return -1.f;
                float dx = p[a][0] - p[b][0], dy = p[a][1] - p[b][1], dz = p[a][2] - p[b][2];
                return sqrtf(dx * dx + dy * dy + dz * dz);
            };
            float lx = 0.f, ly = 0.f;
            bool lab = false;
            for (int k = 0; k < 3; k++) {
                float px, py;
                if (!((e.src >> k) & 1) || !esp_project(cam, sw, sh, p[k][0], p[k][1], p[k][2], px, py))
                    continue;
                dl->AddCircleFilled(ImVec2(px, py), 4.f, dc[k]);
                dl->AddCircle(ImVec2(px, py), 4.f, IM_COL32(0, 0, 0, 255));
                dl->AddText(font, fsz, ImVec2(px + 6.f, py - 6.f), dc[k], tag[k]);
                if (!lab) {
                    lx = px;
                    ly = py;
                    lab = true;
                }
            }
            if (!lab)
                continue;
            char tx[112];
            snprintf(tx, sizeof tx, "%s sr %.1f sb %.1f rb %.1f age %lld", e.name, dd(1, 0), dd(1, 2), dd(0, 2), (e.src & 2) ? newest - e.ts : -1ll);
            dl->AddText(font, fsz, ImVec2(lx + 7.f, ly + 7.f), IM_COL32(0, 0, 0, 255), tx);
            dl->AddText(font, fsz, ImVec2(lx + 6.f, ly + 6.f), IM_COL32(255, 255, 0, 255), tx);
        }
    }
    int ord[48];
    float key[48];
    for (int i = 0; i < cur.n; i++) {
        const esp_ent& e = cur.e[i];
        float dx = e.fx - cam.cam[0], dy = e.fy - cam.cam[1], dz = e.fz - cam.cam[2];
        float d = dx * dx + dy * dy + dz * dz;
        int j = i;
        while (j > 0 && key[j - 1] > d) {
            key[j] = key[j - 1];
            ord[j] = ord[j - 1];
            j--;
        }
        key[j] = d;
        ord[j] = i;
    }
    int rect_left = 15000;
    int rect_used = 0;
    int clipped = 0;
    for (int oi = 0; oi < cur.n; oi++) {
        const esp_ent& e = cur.e[ord[oi]];
        if (e.src & 8)
            continue;
        {
            int maxd = g_esp_max_dist.load();
            if (maxd > 0) {
                float ddx = e.fx - cam.cam[0], ddy = e.fy - cam.cam[1], ddz = e.fz - cam.cam[2];
                if (ddx * ddx + ddy * ddy + ddz * ddz > (float)maxd * maxd)
                    continue;
            }
        }
        int ri = e.role == 1 ? 0 : e.role == 2 ? 1 : 2;
        bool manual_fr = esp_friend_has(e.id, e.name);
        if (!manual_fr) {
            if (g_esp_skip_fac.load() && e.role && e.role == g_esp_self_role.load())
                continue;
            if (g_esp_friend.load() && e.mate && g_esp_friend_mode.load() == 0)
                continue;
            if (!g_esp_fac_on[ri].load())
                continue;
        }
        unsigned el = manual_fr ? 63u : g_esp_fac_el[ri].load();
        int fbox = box && (el & fe_box);
        int ffill = fill && (el & fe_fill);
        int fskel = skel && (el & fe_skel);
        int fhead = head && (el & fe_head);
        int fnick = nick && (el & fe_name);
        int fitem = item && (el & fe_item);
        if (manual_fr && !fbox && !ffill && !fskel && !fhead && !fnick && !fitem && !dist_on) {
            fbox = 1;
            fnick = 1;
        }
        auto mul = [](unsigned a, unsigned b) {
            auto ch = [](unsigned x, unsigned y, int s) {
                return ((x >> s) & 255) * ((y >> s) & 255) / 255;
            };
            return ch(a, b, 0) | (ch(a, b, 8) << 8) | (ch(a, b, 16) << 16) | (ch(a, b, 24) << 24);
        };
        unsigned fbox_c = g_esp_fac_box[ri].load();
        unsigned fname_c = g_esp_fac_name[ri].load();
        unsigned pbox = mul(boxc, fbox_c);
        unsigned pfill = mul(fillc, fbox_c);
        unsigned pskel = mul(skelc, fbox_c);
        unsigned phead = mul(headc, fbox_c);
        unsigned pname = mul(namec, fname_c);
        unsigned pitem = mul(itemc, fname_c);
        ImU32 bbc = col(pbox);
        ImU32 bnk = IM_COL32(0, 0, 0, pbox >> 24);
        ImU32 nnc = col(pname);
        ImU32 nnk = IM_COL32(0, 0, 0, pname >> 24);
        int team = 0;
        unsigned team_col = 0;
        ImU32 dfc = col(pfill);
        ImU32 dsc = col(pskel);
        ImU32 dhc = col(phead);
        ImU32 dic = col(pitem);
        ImU32 dik = IM_COL32(0, 0, 0, pitem >> 24);
        if (g_esp_friend.load() && e.mate && g_esp_friend_mode.load() == 1) {
            unsigned c = g_esp_friend_col.load();
            ImU32 u = col(c);
            ImU32 k = IM_COL32(0, 0, 0, c >> 24);
            team = 1;
            team_col = c;
            bbc = u;
            bnk = k;
            nnc = u;
            nnk = k;
            dfc = u;
            dsc = u;
            dhc = u;
            dic = u;
            dik = k;
        }
        int target_id = g_aim_target_id.load();
        if (!manual_fr && g_esp_target_hl.load() && target_id >= 0 && e.id == target_id) {
            unsigned c = g_esp_target_col.load();
            ImU32 u = col(c);
            ImU32 k = IM_COL32(0, 0, 0, c >> 24);
            bbc = u;
            bnk = k;
            nnc = u;
            nnk = k;
            dfc = u;
            dsc = u;
            dhc = u;
            dic = u;
            dik = k;
        }
        if (manual_fr) {
            unsigned c = 0xff6eeb48u;
            unsigned fa = (fillc >> 24) ? (fillc >> 24) : 0x59u;
            ImU32 u = col(c);
            ImU32 k = IM_COL32(0, 0, 0, 255);
            team = 2;
            team_col = c;
            bbc = u;
            bnk = k;
            nnc = u;
            nnk = k;
            dfc = IM_COL32(72, 235, 110, fa);
            dsc = u;
            dhc = u;
            dic = u;
            dik = k;
        }
        float x[19], y[19];
        bool ok[19];
        int np = 0;
        float l = FLT_MAX, t = FLT_MAX, r = -FLT_MAX, b = -FLT_MAX;
        for (int k = 0; k < 19; k++) {
            ok[k] = ((e.mask >> k) & 1) && esp_project(cam, sw, sh, e.sk[k][0], e.sk[k][1], e.sk[k][2], x[k], y[k]);
            if (!ok[k])
                continue;
            np++;
            l = fminf(l, x[k]);
            r = fmaxf(r, x[k]);
            t = fminf(t, y[k]);
            b = fmaxf(b, y[k]);
        }
        float hcx = 0.f, hcy = 0.f, hr = 0.f;
        bool hd = false;
        if ((e.mask >> 4) & 1) {
            float dx = 0.f, dy = 1.f, dz = 0.f;
            if ((e.mask >> 3) & 1) {
                float vx = e.sk[4][0] - e.sk[3][0];
                float vy = e.sk[4][1] - e.sk[3][1];
                float vz = e.sk[4][2] - e.sk[3][2];
                float len = sqrtf(vx * vx + vy * vy + vz * vz);
                if (len > 0.01f) {
                    dx = vx / len;
                    dy = vy / len;
                    dz = vz / len;
                }
            }
            float wx = e.sk[4][0] + dx * head_up;
            float wy = e.sk[4][1] + dy * head_up;
            float wz = e.sk[4][2] + dz * head_up;
            float ux, uy;
            hd = esp_project(cam, sw, sh, wx, wy, wz, hcx, hcy) && esp_project(cam, sw, sh, wx + cam.up[0] * head_r, wy + cam.up[1] * head_r, wz + cam.up[2] * head_r, ux, uy);
            if (hd) {
                hr = fmaxf(sqrtf((ux - hcx) * (ux - hcx) + (uy - hcy) * (uy - hcy)), 2.f);
                hcx = floorf(hcx) + 0.5f;
                hcy = floorf(hcy) + 0.5f;
            }
        }
        if (np) {
            if (fskel) {
                l -= 2.f;
                r += 2.f;
                t -= 2.f;
                b += 2.f;
            }
            if (fhead && hd) {
                float o = hr + 2.f;
                l = fminf(l, hcx - o);
                r = fmaxf(r, hcx + o);
                t = fminf(t, hcy - o);
                b = fmaxf(b, hcy + o);
            }
            l = snap(l - 2.f);
            r = snap(r + 2.f);
            t = snap(t - 2.f);
            b = snap(b + 2.f);
        } else {
            float fx, fy, tx, ty;
            if (!esp_project(cam, sw, sh, e.fx, e.fy, e.fz, fx, fy) || !esp_project(cam, sw, sh, e.hx, e.hy, e.hz, tx, ty))
                continue;
            float hpx = fabsf(ty - fy);
            float wpx = hpx * 0.45f;
            l = snap(fx - wpx * 0.5f);
            r = snap(fx + wpx * 0.5f);
            t = snap(ty < fy ? ty : fy);
            b = snap(ty < fy ? fy : ty);
            if (hpx < 4.f || r - l < 2.f || b - t < 2.f)
                continue;
        }
        float flag_px = 9.f;
        float box_top = t - 1.f;
        float need_bot = box_top + flag_px * 2.f;
        if (b + 1.f < need_bot)
            b = need_bot - 1.f;
        if (r < -8.f || l > (float)sw + 8.f || b < -8.f || t > (float)sh + 8.f)
            continue;
        if (cham || cham_w) {
            unsigned ch_raw = team ? team_col : ((!manual_fr && g_esp_target_hl.load() && target_id >= 0 && e.id == target_id) ? g_esp_target_col.load() : cham_raw_col);
            unsigned ch_a = ch_raw >> 24;
            if (!ch_a)
                ch_a = 180u;
            ImU32 ch_fill = IM_COL32(ch_raw & 255, (ch_raw >> 8) & 255, (ch_raw >> 16) & 255, ch_a);
            ImU32 ch_rim = IM_COL32(0, 0, 0, (ch_a * 3u) / 4u);
            if (np >= 4) {
                struct ch_seg { signed char a, b; float ra, rb; };
                static constexpr ch_seg segs[] = {
                    { 3, 2, 0.085f, 0.17f },  { 2, 1, 0.17f, 0.16f },   { 1, 0, 0.16f, 0.16f },
                    { 3, 7, 0.085f, 0.065f }, { 3, 8, 0.085f, 0.065f },
                    { 7, 0, 0.10f, 0.10f },   { 8, 0, 0.10f, 0.10f },
                    { 7, 9, 0.065f, 0.055f }, { 9, 11, 0.055f, 0.045f },
                    { 8, 10, 0.065f, 0.055f },{ 10, 12, 0.055f, 0.045f },
                    { 0, 13, 0.12f, 0.105f }, { 0, 14, 0.12f, 0.105f },
                    { 13, 15, 0.105f, 0.082f},{ 15, 17, 0.082f, 0.058f },
                    { 14, 16, 0.105f, 0.082f},{ 16, 18, 0.082f, 0.058f }
                };
                float vz[19]{};
                for (int k = 0; k < 19; k++) {
                    if (!ok[k])
                        continue;
                    float dx = e.sk[k][0] - cam.cam[0], dy = e.sk[k][1] - cam.cam[1], dz = e.sk[k][2] - cam.cam[2];
                    vz[k] = fmaxf(dx * cam.fwd[0] + dy * cam.fwd[1] + dz * cam.fwd[2], 0.25f);
                }
                dl->Flags |= ImDrawListFlags_AntiAliasedLines | ImDrawListFlags_AntiAliasedFill;
                for (int pass = 0; pass < 2; pass++) {
                    float pad = pass == 0 ? 1.5f : 0.f;
                    ImU32 sc = pass == 0 ? ch_rim : ch_fill;
                    for (const auto& s : segs) {
                        if (!ok[s.a] || !ok[s.b])
                            continue;
                        float ra = fmaxf(s.ra * cham_px_scale / vz[s.a], 1.5f) + pad;
                        float rb = fmaxf(s.rb * cham_px_scale / vz[s.b], 1.5f) + pad;
                        float ax = x[s.a], ay = y[s.a], bx = x[s.b], by = y[s.b];
                        float dx = bx - ax, dy = by - ay;
                        float len = sqrtf(dx * dx + dy * dy);
                        if (len > 0.5f) {
                            float nx = -dy / len, ny = dx / len;
                            dl->AddQuadFilled(
                                ImVec2(ax + nx * ra, ay + ny * ra),
                                ImVec2(ax - nx * ra, ay - ny * ra),
                                ImVec2(bx - nx * rb, by - ny * rb),
                                ImVec2(bx + nx * rb, by + ny * rb), sc);
                        }
                        dl->AddCircleFilled(ImVec2(ax, ay), ra, sc, 10);
                        dl->AddCircleFilled(ImVec2(bx, by), rb, sc, 10);
                    }
                    if (hd)
                        dl->AddCircleFilled(ImVec2(hcx, hcy), hr * 1.14f + pad, sc, 16);
                }
            } else {
                // Distant/partial rig fallback matches minimal triangle-quad silhouette when bone count < 4.
                dl->AddRectFilled(ImVec2(l - 1.f, t - 1.f), ImVec2(r + 2.f, b + 2.f), ch_rim);
                dl->AddRectFilled(ImVec2(l, t), ImVec2(r + 1.f, b + 1.f), ch_fill);
            }
        }
        if (ffill) {
            float fx1 = l;
            float fy1 = t;
            float fx2 = r + 1.f;
            float fy2 = b + 1.f;
            if (fx2 > fx1 + 2.f && fy2 > fy1 + 2.f)
                dl->AddRectFilled(ImVec2(fx1 + 1.f, fy1 + 1.f), ImVec2(fx2, fy2), dfc);
        }
        if ((fskel && np) || (fhead && hd)) {
            dl->Flags |= ImDrawListFlags_AntiAliasedLines | ImDrawListFlags_AntiAliasedLinesUseTex | ImDrawListFlags_AntiAliasedFill;
            if (fskel && np) {
                int pa[19];
                for (int k = 0; k < 19; k++) {
                    pa[k] = -1;
                    for (int j = 0; j < 3 && ok[k] && pa[k] < 0; j++) {
                        int p = up[k][j];
                        if (p >= 0 && ok[p])
                            pa[k] = p;
                    }
                }
                if (fhead && hd && pa[4] >= 0) {
                    float ax = x[pa[4]];
                    float ay = y[pa[4]];
                    float bx = x[4];
                    float by = y[4];
                    float dx = bx - hcx;
                    float dy = by - hcy;
                    float dist_c = sqrtf(dx * dx + dy * dy);
                    if (dist_c < hr) {
                        float rdx = bx - ax;
                        float rdy = by - ay;
                        float rlen = sqrtf(rdx * rdx + rdy * rdy);
                        if (rlen > hr && rlen > 0.001f) {
                            x[4] = hcx - (rdx / rlen) * hr;
                            y[4] = hcy - (rdy / rlen) * hr;
                        }
                    }
                }
                for (int k = 1; k < 19; k++) {
                    if (pa[k] >= 0) {
                        ImVec2 p0(x[pa[k]], y[pa[k]]);
                        ImVec2 p1(x[k], y[k]);
                        dl->AddLine(p0, p1, sk, 3.0f);
                        dl->AddLine(p0, p1, dsc, 1.5f);
                    }
                }
            }
            if (fhead && hd) {
                dl->AddCircle(ImVec2(hcx, hcy), hr, hk, 32, 3.0f);
                dl->AddCircle(ImVec2(hcx, hcy), hr, dhc, 32, 1.5f);
            }
        }
        if (fbox) {
            float x1 = l;
            float y1 = t;
            float x2 = r + 1.f;
            float y2 = b + 1.f;
            if (fbox && !g_esp_box_type.load()) {
                dl->AddRect(ImVec2(x1 - 1.f, y1 - 1.f), ImVec2(x2 + 1.f, y2 + 1.f), bnk, 0.f, 0, 1.f);
                dl->AddRect(ImVec2(x1, y1), ImVec2(x2, y2), bbc, 0.f, 0, 1.f);
                dl->AddRect(ImVec2(x1 + 1.f, y1 + 1.f), ImVec2(x2 - 1.f, y2 - 1.f), bnk, 0.f, 0, 1.f);
            } else if (fbox) {
                float w = x2 - x1;
                float h = y2 - y1;
                float side = w < h ? w : h;
                float len = floorf(side * 0.25f);
                if (len < 2.f)
                    len = 2.f;
                float lim = floorf(side * 0.5f);
                if (lim >= 2.f && len > lim)
                    len = lim;
                auto solid_h = [&](float ax, float bx, float y, ImU32 c) {
                    if (bx < ax) {
                        float t = ax;
                        ax = bx;
                        bx = t;
                    }
                    dl->AddRectFilled(ImVec2(ax, y), ImVec2(bx, y + 1.f), c);
                };
                auto solid_v = [&](float x, float ay, float by, ImU32 c) {
                    if (by < ay) {
                        float t = ay;
                        ay = by;
                        by = t;
                    }
                    dl->AddRectFilled(ImVec2(x, ay), ImVec2(x + 1.f, by), c);
                };
                auto elbow = [&](float x, float y, int dx, int dy, ImU32 c, bool outline) {
                    float hx0 = dx > 0 ? x : x - len + 1.f;
                    float hx1 = dx > 0 ? x + len : x + 1.f;
                    float vy0 = dy > 0 ? y : y - len + 1.f;
                    float vy1 = dy > 0 ? y + len : y + 1.f;
                    solid_h(hx0, hx1, y, c);
                    solid_v(x, vy0, vy1, c);
                    if (!outline)
                        return;
                    solid_h(dx > 0 ? x - 1.f : hx0, dx > 0 ? hx1 : x + 2.f, y - (float)dy, c);
                    solid_v(x - (float)dx, dy > 0 ? y - 1.f : vy0, dy > 0 ? vy1 : y + 2.f, c);
                    solid_h(dx > 0 ? x + 1.f : hx0, dx > 0 ? hx1 : x, y + (float)dy, c);
                    solid_v(x + (float)dx, dy > 0 ? y + 1.f : vy0, dy > 0 ? vy1 : y, c);
                    solid_v(dx > 0 ? x + len : x - len, y - 1.f, y + 2.f, c);
                    solid_h(x - 1.f, x + 2.f, dy > 0 ? y + len : y - len, c);
                };
                auto corn = [&](ImU32 c, bool outline) {
                    elbow(x1, y1, 1, 1, c, outline);
                    elbow(x2, y1, -1, 1, c, outline);
                    elbow(x1, y2, 1, -1, c, outline);
                    elbow(x2, y2, -1, -1, c, outline);
                };
                corn(bnk, true);
                corn(bbc, false);
            }
        }
        float ny = t - 3.f - (cap ? cap->Y1 : tsz);
        if (fnick && e.name[0]) {
            ImVec2 ts = font->CalcTextSizeA(tsz, FLT_MAX, 0.f, e.name);
            float nx = snap((l + r + 1.f) * 0.5f - ts.x * 0.5f);
            dl->AddText(font, tsz, ImVec2(nx - 1.f, ny), nnk, e.name);
            dl->AddText(font, tsz, ImVec2(nx + 1.f, ny), nnk, e.name);
            dl->AddText(font, tsz, ImVec2(nx, ny - 1.f), nnk, e.name);
            dl->AddText(font, tsz, ImVec2(nx, ny + 1.f), nnk, e.name);
            dl->AddText(font, tsz, ImVec2(nx, ny), nnc, e.name);
        }
        if (cat && e.role) {
            const char* rt = e.role == 1 ? "Cop" : e.role == 2 ? "Robber" : "Citizen";
            unsigned base_rc = e.role == 1 ? 0xffff8c40u : e.role == 2 ? 0xff1e96ffu : 0xffffffffu;
            unsigned prc = fname_c != 0xffffffffu ? fname_c : mul(base_rc, fname_c);
            ImU32 rc = col(prc);
            ImU32 rk = IM_COL32(0, 0, 0, prc >> 24);
            if (team) {
                rc = col(team_col);
                rk = IM_COL32(0, 0, 0, team_col >> 24);
            }
            float r0 = 0.f, r1 = 0.f;
            ImFontBaked* pb = px->GetFontBaked(psz);
            bool any = false;
            for (const char* p = rt; *p; p++) {
                const ImFontGlyph* g = pb->FindGlyph((ImWchar)(unsigned char)*p);
                if (!g || !g->Visible)
                    continue;
                if (!any || g->Y0 < r0)
                    r0 = g->Y0;
                if (!any || g->Y1 > r1)
                    r1 = g->Y1;
                any = true;
            }
            if (any) {
                float n0 = cap ? cap->Y0 : 0.f, n1 = 0.f;
                if (fnick && e.name[0])
                    extent(e.name, &n0, &n1);
                float ry = snap(floorf(ny) + n0 - 3.f - r1);
                ImVec2 rs = px->CalcTextSizeA(psz, FLT_MAX, 0.f, rt);
                float rx = snap((l + r + 1.f) * 0.5f - rs.x * 0.5f);
                dl->AddText(px, psz, ImVec2(rx - 1.f, ry), rk, rt);
                dl->AddText(px, psz, ImVec2(rx + 1.f, ry), rk, rt);
                dl->AddText(px, psz, ImVec2(rx, ry - 1.f), rk, rt);
                dl->AddText(px, psz, ImVec2(rx, ry + 1.f), rk, rt);
                dl->AddText(px, psz, ImVec2(rx, ry), rc, rt);
            }
        }
        if (fitem && e.item[0] && (item_mode & 3)) {
            float mid = (l + r + 1.f) * 0.5f;
            float iy = b + 3.f;
            int iw = 0, ih = 0;
            void* tex = (item_mode & 1) ? item_icon(e.item, &iw, &ih) : nullptr;
            if (tex && iw > 0 && ih > 0) {
                /* sng: gun icon scale 0.65 -> 0.325 (50% smaller per user request). */
                float dw = floorf((float)iw * 0.325f + 0.5f);
                float dh = floorf((float)ih * 0.325f + 0.5f);
                if (dw < 4.f) dw = 4.f;
                if (dh < 4.f) dh = 4.f;
                float x0 = snap(mid - dw * 0.5f);
                float y0 = snap(iy);
                dl->AddImage((ImTextureID)(intptr_t)tex, ImVec2(x0, y0), ImVec2(x0 + dw, y0 + dh), ImVec2(0, 0), ImVec2(1, 1), dic);
                iy = y0 + dh;
            }
            if (item_mode & 2) {
                char shown[24];
                char b[40];
                int n = 0;
                for (int k = 0; e.item[k] && n < 39; k++) {
                    char c = e.item[k];
                    if (c == '_' || c == '-')
                        continue;
                    if (c >= 'A' && c <= 'Z')
                        c = (char)(c + 32);
                    b[n++] = c;
                }
                int cut = n;
                int k = n - 1;
                while (k >= 0 && b[k] >= '0' && b[k] <= '9')
                    k--;
                if (k >= 0 && k < n - 1 && (b[k] == 'm' || b[k] == 's'))
                    cut = (b[k] == 'm' && k > 0 && b[k - 1] == 'l') ? k - 1 : k;
                if (cut <= 0)
                    cut = n;
                if (cut > 23)
                    cut = 23;
                std::memcpy(shown, b, cut);
                shown[cut] = 0;
                if (tex && iw > 0 && ih > 0) {
                    float top = 0.f;
                    ImFontBaked* baked = px->GetFontBaked(psz);
                    bool any = false;
                    for (const char* p = shown; *p; p++) {
                        const ImFontGlyph* g = baked->FindGlyph((ImWchar)(unsigned char)*p);
                        if (!g || !g->Visible)
                            continue;
                        if (!any || g->Y0 < top)
                            top = g->Y0;
                        any = true;
                    }
                    iy = iy + 2.f - top;
                }
                ImVec2 ts = px->CalcTextSizeA(psz, FLT_MAX, 0.f, shown);
                float nx = snap(mid - ts.x * 0.5f);
                dl->AddText(px, psz, ImVec2(nx - 1.f, iy), dik, shown);
                dl->AddText(px, psz, ImVec2(nx + 1.f, iy), dik, shown);
                dl->AddText(px, psz, ImVec2(nx, iy - 1.f), dik, shown);
                dl->AddText(px, psz, ImVec2(nx, iy + 1.f), dik, shown);
                dl->AddText(px, psz, ImVec2(nx, iy), dic, shown);
                iy += ts.y + 1.f;
            }
            if (dist_on) {
                float ddx = e.fx - cam.cam[0], ddy = e.fy - cam.cam[1], ddz = e.fz - cam.cam[2];
                int dm = (int)(sqrtf(ddx * ddx + ddy * ddy + ddz * ddz) + 0.5f);
                char dstr[24];
                std::snprintf(dstr, sizeof dstr, "%dm", dm);
                unsigned pdc = team ? team_col : mul(g_esp_dist_col.load(), fname_c);
                ImU32 dcc = col(pdc);
                ImU32 dck = IM_COL32(0, 0, 0, pdc >> 24);
                ImVec2 ts = px->CalcTextSizeA(psz, FLT_MAX, 0.f, dstr);
                float nx = snap(mid - ts.x * 0.5f);
                dl->AddText(px, psz, ImVec2(nx - 1.f, iy), dck, dstr);
                dl->AddText(px, psz, ImVec2(nx + 1.f, iy), dck, dstr);
                dl->AddText(px, psz, ImVec2(nx, iy - 1.f), dck, dstr);
                dl->AddText(px, psz, ImVec2(nx, iy + 1.f), dck, dstr);
                dl->AddText(px, psz, ImVec2(nx, iy), dcc, dstr);
            }
        } else if (dist_on) {
            float mid = (l + r + 1.f) * 0.5f;
            float iy = b + 3.f;
            float ddx = e.fx - cam.cam[0], ddy = e.fy - cam.cam[1], ddz = e.fz - cam.cam[2];
            int dm = (int)(sqrtf(ddx * ddx + ddy * ddy + ddz * ddz) + 0.5f);
            char dstr[24];
            std::snprintf(dstr, sizeof dstr, "%dm", dm);
            unsigned pdc = team ? team_col : mul(g_esp_dist_col.load(), fname_c);
            ImU32 dcc = col(pdc);
            ImU32 dck = IM_COL32(0, 0, 0, pdc >> 24);
            ImVec2 ts = px->CalcTextSizeA(psz, FLT_MAX, 0.f, dstr);
            float nx = snap(mid - ts.x * 0.5f);
            dl->AddText(px, psz, ImVec2(nx - 1.f, iy), dck, dstr);
            dl->AddText(px, psz, ImVec2(nx + 1.f, iy), dck, dstr);
            dl->AddText(px, psz, ImVec2(nx, iy - 1.f), dck, dstr);
            dl->AddText(px, psz, ImVec2(nx, iy + 1.f), dck, dstr);
            dl->AddText(px, psz, ImVec2(nx, iy), dcc, dstr);
        }
        float box_right = (fbox && g_esp_box_type.load()) ? r + 2.f : r + 1.f;
        unsigned fcol = team ? team_col : g_esp_flag_col.load();
        flag_draw(dl, box_right, t - 1.f, b + 1.f, e.flags, g_esp_flag_mask.load(), fcol, team);
    }
    g_diag[dg_rects].store(rect_used);
    g_diag[dg_clip].store(clipped);
}

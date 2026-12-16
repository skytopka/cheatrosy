#include "world_draw.h"
#include "esp-snap-put/esp_snap_put.h"
#include "world-snap-get/world_snap_get.h"
#include "esp-project/esp_project.h"
#include "esp-cache/esp_cache.h"
#include "font/load-font/load_font.h"
#include "load-loot-font/load_loot_font.h"
#include "diag-hitch/diag_hitch.h"
#include "world-cfg-get/world_cfg_get.h"
#include "world-plan/world_plan.h"
#include "world-label/world_label.h"
#include "place-watch/place_watch.h"
#include <imgui/imgui.h>
#include <Windows.h>
#include <cmath>
#include <cstring>

void world_draw(const esp_cam_sample* cam_in)
{
    world_cfg c;
    world_cfg_get(c);
    bool on = false;
    for (int i = 0; i < wc_cat_n; i++)
        on = on || c.cat_on[i] != 0;
    if (!on)
        return;
    static world_frame next;
    static long long applied = 0;
    struct slot {
        world_ent e;
        int miss;
        int used;
    };
    static slot box[world_cap];
    static int place_seen = 0;
    int gen = g_place_gen.load();
    if (gen != place_seen) {
        place_seen = gen;
        applied = 0;
        for (int h = 0; h < world_cap; h++)
            box[h].used = 0;
    }
    int fresh = 0;
    if (world_snap_get(next) && next.n > 0 && next.qpc != applied) {
        applied = next.qpc;
        fresh = 1;
    }
    if (fresh) {
        unsigned char hit[world_cap]{};
        for (int i = 0; i < next.n && i < world_cap; i++) {
            const world_ent& e = next.e[i];
            int s = -1;
            int free_s = -1;
            for (int h = 0; h < world_cap; h++) {
                if (box[h].used && box[h].e.uid == e.uid) {
                    s = h;
                    break;
                }
                if (free_s < 0 && !box[h].used)
                    free_s = h;
            }
            if (s < 0)
                s = free_s;
            if (s < 0)
                continue;
            world_ent neu = e;
            if (!neu.owner[0] && box[s].used && box[s].e.owner[0])
                std::memcpy(neu.owner, box[s].e.owner, sizeof neu.owner);
            box[s].e = neu;
            box[s].miss = 0;
            box[s].used = 1;
            hit[s] = 1;
        }
        for (int h = 0; h < world_cap; h++) {
            if (!box[h].used || hit[h])
                continue;
            if (++box[h].miss >= 4)
                box[h].used = 0;
        }
        LARGE_INTEGER qpf, now;
        QueryPerformanceFrequency(&qpf);
        QueryPerformanceCounter(&now);
        if (qpf.QuadPart && next.qpc)
            g_diag[dg_world_age].store((int)((now.QuadPart - next.qpc) * 1000 / qpf.QuadPart));
    }
    esp_cam_sample cam{};
    if (cam_in && cam_in->fov >= 5.f && cam_in->fov <= 170.f)
        cam = *cam_in;
    else if (next.fov >= 5.f && next.fov <= 170.f) {
        std::memcpy(cam.cam, next.cam, sizeof cam.cam);
        std::memcpy(cam.fwd, next.fwd, sizeof cam.fwd);
        std::memcpy(cam.right, next.right, sizeof cam.right);
        std::memcpy(cam.up, next.up, sizeof cam.up);
        cam.fov = next.fov;
        cam.qpc = next.qpc;
    } else
        return;
    int sw = g_esp_w.load();
    int sh = g_esp_h.load();
    if (sw <= 0 || sh <= 0)
        return;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    ImFont* f = c.font == 1 ? (g_font_ui ? g_font_ui : ImGui::GetFont()) : (g_font_loot ? g_font_loot : g_font_esp ? g_font_esp : ImGui::GetFont());
    float sz = (float)(c.size < 8 ? 8 : c.size > 24 ? 24 : c.size);
    float gd = (float)(c.dist < 10 ? 10 : c.dist);
    struct cand {
        float d2;
        float sx;
        float sy;
        int s;
    };
    static cand cs[world_cap];
    int nc = 0;
    for (int s = 0; s < world_cap; s++) {
        if (!box[s].used)
            continue;
        const world_ent& e = box[s].e;
        int cat = wk_cat_of[e.kind];
        if (!c.cat_on[cat])
            continue;
        float dx = e.x - cam.cam[0];
        float dy = e.y - cam.cam[1];
        float dz = e.z - cam.cam[2];
        if (dx * cam.fwd[0] + dy * cam.fwd[1] + dz * cam.fwd[2] < 0.f)
            continue;
        float d2 = dx * dx + dy * dy + dz * dz;
        float lim = c.cat_dist[cat] > 0 ? (float)c.cat_dist[cat] : gd;
        if (d2 > lim * lim)
            continue;
        float sx, sy;
        if (!esp_project(cam, sw, sh, e.x, e.y, e.z, sx, sy))
            continue;
        if (sx < -200.f || sx > (float)sw + 200.f || sy < -60.f || sy > (float)sh + 60.f)
            continue;
        if (nc >= world_cap)
            break;
        int j = nc++;
        while (j > 0 && cs[j - 1].d2 > d2) {
            cs[j] = cs[j - 1];
            j--;
        }
        cs[j] = { d2, sx, sy, s };
    }
    int labels = c.labels < 1 ? 1 : c.labels;
    if (labels > nc)
        labels = nc;
    static wl_plan plan;
    struct rc {
        float x0, y0, x1, y1;
    };
    static rc placed[world_cap];
    int np = 0;
    for (int i = 0; i < labels; i++) {
        const world_ent& e = box[cs[i].s].e;
        float dist = std::sqrt(cs[i].d2);
        float am = (float)(c.alpha < 0 ? 0 : c.alpha > 100 ? 100 : c.alpha) / 100.f;
        if (c.fade) {
            float a = (float)c.fade_a;
            float b = (float)(c.fade_b > c.fade_a ? c.fade_b : c.fade_a + 1);
            if (dist > a) {
                float k = 1.f - (dist - a) / (b - a);
                am *= k < 0.15f ? 0.15f : k;
            }
        }
        world_plan(plan, e, c, f, sz, dist);
        if (!plan.n)
            continue;
        float x0 = floorf(cs[i].sx - plan.w * 0.5f + 0.5f);
        float y0 = floorf(cs[i].sy - plan.h + (float)c.yoff + 0.5f);
        if (c.declutter) {
            for (int tries = 0; tries < 8; tries++) {
                bool overlap = false;
                for (int k = 0; k < np; k++) {
                    if (x0 + plan.w + 2.f > placed[k].x0 && x0 - 2.f < placed[k].x1 && y0 + plan.h + 1.f > placed[k].y0 && y0 - 1.f < placed[k].y1) {
                        y0 = placed[k].y0 - plan.h - 2.f;
                        overlap = true;
                        break;
                    }
                }
                if (!overlap)
                    break;
            }
        }
        world_label(dl, f, sz, plan, c, x0, y0, am);
        if (np < world_cap)
            placed[np++] = { x0 - 2.f, y0 - 1.f, x0 + plan.w + 2.f, y0 + plan.h + 1.f };
    }
}

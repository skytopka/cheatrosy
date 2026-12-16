// esp — Neverlose-style render of the RR_PLAYER list produced by rr_game.
//
// All projection is delegated to game_w2s (the proven RRTool math). Our job is
// pixel-correct, opinionated drawing: clean boxes, outlined text, skeleton via
// the actual bone transforms rr_game publishes.

#include "esp.hpp"
#include "overlay.hpp"
#include "config.hpp"
#include "verg/world-cfg/world_cfg.h"
#include <imgui.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <windows.h>

#include "image.hpp"
#include <unordered_map>
#include <string>

bool esp_friend_has(int id, const char* name);

extern "C" {
    #include "rrtool/rr_cham_types.h"
    #include "rrtool/rr_cham_anchors.h"
    #include "rrtool/rr_rig_map.h"
    #include "rrtool/menu_bridge.h"
    int rr_bush_snapshot(RR_V3* pos, int* tier, int* mature, int max);
    int weapon_lookup(const char* raw_id, const char** name_out, const char** kind_out, int* tier_out);
    int weapon_icon_basename(const char* raw_id, char* out, int out_sz);
}

// Lazy-loaded weapon icon cache. Keyed by the raw weapon id (short string),
// value holds the DX11 SRV (or nullptr for "tried, failed") and natural texture
// dimensions so ESP icons keep their exact original aspect ratio.
struct WeaponIconEntry {
    ID3D11ShaderResourceView* srv = nullptr;
    int w = 0;
    int h = 0;
};
static std::unordered_map<std::string, WeaponIconEntry> g_icon_cache;

// Skeleton cache — holds the last valid full-rig bone palette per player.
// Used by draw_skeleton / draw_chams to survive single-frame bone misses
// (rr_game rebuilds the mesh view on scene transitions and drops bones for
// 1-2 frames; without the cache we flicker between stick-figure and nothing).
struct SkelCacheEntry {
    float bone[RR_CHAM_BONES][3];
    uint32_t stamp_ms;
};
static std::unordered_map<uint64_t, SkelCacheEntry> g_skel_cache;

// Pull the best bones to draw: live if the player has them this frame, else
// cached if < 300 ms old. Returns pointer to an RR_PLAYER-shaped float[94][3].
// Caller must not mutate the returned pointer.
static const float (*best_bones(const RR_PLAYER& p))[3] {
    if (!p.addr) return nullptr;
    uint32_t now = GetTickCount();
    if (p.nbones == RR_CHAM_BONES && p.full_rig) {
        SkelCacheEntry& e = g_skel_cache[p.addr];
        std::memcpy(e.bone, p.bone, sizeof(e.bone));
        e.stamp_ms = now;
        return p.bone;
    }
    auto it = g_skel_cache.find(p.addr);
    if (it != g_skel_cache.end() && (now - it->second.stamp_ms) < 300) {
        return it->second.bone;
    }
    return nullptr;
}

// Purge old skeleton cache entries every ~2 s so the map doesn't grow after
// many unique players walk through a session.
static void skel_cache_gc() {
    static uint32_t s_last_gc = 0;
    uint32_t now = GetTickCount();
    if (now - s_last_gc < 2000) return;
    s_last_gc = now;
    for (auto it = g_skel_cache.begin(); it != g_skel_cache.end(); ) {
        if (now - it->second.stamp_ms > 1500) it = g_skel_cache.erase(it);
        else ++it;
    }
}

// Exe-relative path. CWD is unreliable (Explorer, task scheduler, batch
// spawns all give different CWDs); the exe directory is the only stable
// reference we have for shipped assets.
static std::wstring exe_relative_w(const wchar_t* rel) {
    static std::wstring exe_dir;
    if (exe_dir.empty()) {
        wchar_t buf[MAX_PATH];
        DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
        if (n == 0 || n == MAX_PATH) { exe_dir = L".\\"; }
        else {
            exe_dir.assign(buf, n);
            size_t slash = exe_dir.find_last_of(L"\\/");
            if (slash != std::wstring::npos) exe_dir.resize(slash + 1);
            else exe_dir = L".\\";
        }
    }
    return exe_dir + rel;
}

// Bush icon — single shared PNG/webp used for both growing and mature stages,
// tinted by rarity. Loaded lazily; null-cached on failure.
static ID3D11ShaderResourceView* get_bush_icon() {
    static ID3D11ShaderResourceView* s_srv = nullptr;
    static bool s_tried = false;
    if (s_tried) return s_srv;
    s_tried = true;
    if (!overlay::g_ov.dev) return nullptr;
    std::wstring png = exe_relative_w(L"assets\\bushes\\growing.png");
    s_srv = load_image_srv(overlay::g_ov.dev, png.c_str());
    if (!s_srv) {
        std::wstring wp = exe_relative_w(L"assets\\bushes\\growing.webp");
        s_srv = load_image_srv(overlay::g_ov.dev, wp.c_str());
    }
    return s_srv;
}

// 1 ok, -1 load failed, 0 not tried yet. Fires once, caches.
int weapon_icon_probe() {
    static int s_probe = 0;
    if (s_probe != 0) return s_probe;
    if (!overlay::g_ov.dev) return 0;
    std::wstring path = exe_relative_w(L"assets\\guns\\jp7_m1.png");
    ID3D11ShaderResourceView* srv = load_image_srv(overlay::g_ov.dev, path.c_str());
    if (srv) { srv->Release(); s_probe = 1; }
    else s_probe = -1;
    return s_probe;
}

static ID3D11ShaderResourceView* get_weapon_icon(const char* raw_id, int* out_w = nullptr, int* out_h = nullptr) {
    if (out_w) *out_w = 0;
    if (out_h) *out_h = 0;
    if (!raw_id || !raw_id[0] || !overlay::g_ov.dev) return nullptr;
    auto it = g_icon_cache.find(raw_id);
    if (it != g_icon_cache.end()) {
        if (out_w) *out_w = it->second.w;
        if (out_h) *out_h = it->second.h;
        return it->second.srv;
    }

    auto build_path = [&](const char* stem, const char* ext) {
        wchar_t rel[128]; int n = 0;
        const char* pref = "assets\\guns\\";
        for (const char* p = pref; *p && n < 120; ++p) rel[n++] = (wchar_t)*p;
        for (const char* p = stem; *p && n < 123; ++p) rel[n++] = (wchar_t)*p;
        for (const char* p = ext;  *p && n < 127; ++p) rel[n++] = (wchar_t)*p;
        rel[n] = 0;
        return exe_relative_w(rel);
    };
    auto try_load = [&](const char* stem) -> ID3D11ShaderResourceView* {
        ID3D11ShaderResourceView* s = load_image_srv(overlay::g_ov.dev,
                                                    build_path(stem, ".png").c_str());
        if (!s) s = load_image_srv(overlay::g_ov.dev, build_path(stem, ".webp").c_str());
        return s;
    };

    ID3D11ShaderResourceView* srv = nullptr;

    // 1) Rules-based mapping (Jp7M1 -> jp7_m1, ArmorPlate1 -> armor_plate_1).
    char base[32];
    if (weapon_icon_basename(raw_id, base, sizeof base) && base[0]) {
        srv = try_load(base);
    }

    // 2) Raw id lowercased, as a direct filename (handles already-snake_case
    //    strings like "dp9_m1" and weird ids outside the Mk convention).
    if (!srv) {
        char lower[32]; int n = 0;
        for (const char* p = raw_id; *p && n < 31; ++p) {
            char c = *p;
            if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
            lower[n++] = c;
        }
        lower[n] = 0;
        if (lower[0]) srv = try_load(lower);
    }

    // 3) Lowercase + underscore before trailing m1/m2/m3 if not already there.
    if (!srv) {
        char under[32]; int n = 0;
        for (const char* p = raw_id; *p && n < 31; ++p) {
            char c = *p;
            if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
            under[n++] = c;
        }
        under[n] = 0;
        int len = n;
        if (len >= 3 && under[len-2] == 'm' && under[len-1] >= '1' && under[len-1] <= '3'
            && under[len-3] != '_' && len < 30) {
            under[len+1] = 0;
            under[len]   = under[len-1];
            under[len-1] = under[len-2];
            under[len-2] = '_';
            srv = try_load(under);
        }
    }

    WeaponIconEntry entry{};
    entry.srv = srv;
    if (srv) {
        ID3D11Resource* res = nullptr;
        srv->GetResource(&res);
        if (res) {
            ID3D11Texture2D* tex = nullptr;
            if (SUCCEEDED(res->QueryInterface(__uuidof(ID3D11Texture2D), (void**)&tex)) && tex) {
                D3D11_TEXTURE2D_DESC td{};
                tex->GetDesc(&td);
                entry.w = (int)td.Width;
                entry.h = (int)td.Height;
                tex->Release();
            }
            res->Release();
        }
    }
    g_icon_cache[raw_id] = entry;
    if (out_w) *out_w = entry.w;
    if (out_h) *out_h = entry.h;
    return srv;
}

// Per-rarity color — matches the Rob Run in-game palette killywilly observed:
//   1 common    -> gray
//   2 uncommon  -> green
//   3 rare      -> blue
//   4 epic      -> pink / magenta
//   5 legendary -> yellow
//   6 exotic    -> red
static ImU32 rarity_color(int tier) {
    switch (tier) {
        case 6: return IM_COL32(255,  60,  60, 255);  // exotic red
        case 5: return IM_COL32(255, 213,   0, 255);  // legendary yellow
        case 4: return IM_COL32(255, 110, 200, 255);  // epic pink
        case 3: return IM_COL32( 90, 170, 255, 255);  // rare blue
        case 2: return IM_COL32( 74, 222, 128, 255);  // uncommon green
        default:return IM_COL32(200, 205, 212, 255);  // common gray
    }
}

// Corner-bracket box — four short L shapes anchored at each corner. Matches
// the native Rob Run look (see example3.png) and is what every popular paid
// cheat ships. Len is as a fraction of the shorter side so brackets scale
// cleanly with distance.
static void draw_corner_box(ImDrawList* dl, ImVec2 p0, ImVec2 p1,
                            ImU32 col_, ImU32 ol_, float thick, bool outline) {
    float w  = p1.x - p0.x;
    float h  = p1.y - p0.y;
    float lx = w * 0.25f;        // bracket arm length X
    float ly = h * 0.18f;        // bracket arm length Y
    if (lx < 4.f) lx = 4.f;
    if (ly < 4.f) ly = 4.f;

    auto L = [&](ImVec2 a, ImVec2 b, ImU32 c, float t) {
        dl->AddLine(a, b, c, t);
    };

    // 8 segments total. Outline first (black, thicker), then color on top.
    auto corners = [&](ImU32 c, float t) {
        // top-left
        L(ImVec2(p0.x, p0.y),     ImVec2(p0.x + lx, p0.y), c, t);
        L(ImVec2(p0.x, p0.y),     ImVec2(p0.x, p0.y + ly), c, t);
        // top-right
        L(ImVec2(p1.x - lx, p0.y),ImVec2(p1.x, p0.y),      c, t);
        L(ImVec2(p1.x, p0.y),     ImVec2(p1.x, p0.y + ly), c, t);
        // bot-left
        L(ImVec2(p0.x, p1.y - ly),ImVec2(p0.x, p1.y),      c, t);
        L(ImVec2(p0.x, p1.y),     ImVec2(p0.x + lx, p1.y), c, t);
        // bot-right
        L(ImVec2(p1.x, p1.y - ly),ImVec2(p1.x, p1.y),      c, t);
        L(ImVec2(p1.x - lx, p1.y),ImVec2(p1.x, p1.y),      c, t);
    };
    if (outline) corners(ol_, thick + 2.0f);
    corners(col_, thick);
}

// Facing triangle above the head (matches example2's yellow compass arrow).
// Rotated by p.rot_yaw; points in the direction the player's body faces.
static void draw_facing_triangle(ImDrawList* dl, float cx, float cy,
                                 float yaw_deg, ImU32 col_, ImU32 ol_) {
    float rad = yaw_deg * 0.017453293f;
    float s = std::sin(rad), c = std::cos(rad);
    const float r = 8.f;
    // Triangle pointing along +Y in local space, so (0,-r) is the tip.
    ImVec2 tip (cx + ( 0.f) * c - (-r      ) * s, cy + ( 0.f) * s + (-r      ) * c);
    ImVec2 left(cx + (-r*.6f)* c - ( r*0.4f) * s, cy + (-r*.6f)* s + ( r*0.4f) * c);
    ImVec2 right(cx + (r*.6f)* c - ( r*0.4f) * s, cy + ( r*.6f)* s + ( r*0.4f) * c);
    dl->AddTriangle(tip, left, right, ol_, 2.2f);
    dl->AddTriangleFilled(tip, left, right, col_);
}

namespace esp {

static ImU32 col(const float c[4]) {
    return ImGui::ColorConvertFloat4ToU32(ImVec4(c[0], c[1], c[2], c[3]));
}

static void text_outlined(ImDrawList* dl, ImVec2 p, ImU32 c, const char* s) {
    dl->AddText(ImVec2(p.x-1, p.y),   IM_COL32_BLACK, s);
    dl->AddText(ImVec2(p.x+1, p.y),   IM_COL32_BLACK, s);
    dl->AddText(ImVec2(p.x,   p.y-1), IM_COL32_BLACK, s);
    dl->AddText(ImVec2(p.x,   p.y+1), IM_COL32_BLACK, s);
    dl->AddText(p, c, s);
}

// Smaller outlined text — used for enemy name + role so it doesn't dominate.
static void text_outlined_s(ImDrawList* dl, ImVec2 p, ImU32 c, const char* s, float size) {
    ImFont* f = ImGui::GetFont();
    dl->AddText(f, size, ImVec2(p.x-1, p.y),   IM_COL32_BLACK, s);
    dl->AddText(f, size, ImVec2(p.x+1, p.y),   IM_COL32_BLACK, s);
    dl->AddText(f, size, ImVec2(p.x,   p.y-1), IM_COL32_BLACK, s);
    dl->AddText(f, size, ImVec2(p.x,   p.y+1), IM_COL32_BLACK, s);
    dl->AddText(f, size, p, c, s);
}

static bool w2s(const RR_CAMERA& cam, const RR_V3& wp, float sw, float sh, float& sx, float& sy) {
    int w = (int)sw, h = (int)sh;
    return game_w2s(&cam, &wp, w, h, &sx, &sy) != 0;
}

// Skeleton edges. We draw whatever subset rr_game resolved, no NaN guards —
// game_snapshot sets NaN only for missing joints and the renderer skips those.
static const int kBones[][2] = {
    {RR_RIG_M_HEAD_1_JNT,   RR_RIG_M_NECK_JNT},
    {RR_RIG_M_NECK_JNT,     RR_RIG_M_SPINE_3_JNT},
    {RR_RIG_M_SPINE_3_JNT,  RR_RIG_M_SPINE_2_JNT},
    {RR_RIG_M_SPINE_2_JNT,  RR_RIG_M_SPINE_1_JNT},
    {RR_RIG_M_SPINE_1_JNT,  RR_RIG_L_LEG_1_JNT},
    {RR_RIG_M_SPINE_1_JNT,  RR_RIG_R_LEG_1_JNT},
    {RR_RIG_L_LEG_1_JNT,    RR_RIG_L_LEG_2_JNT},
    {RR_RIG_L_LEG_2_JNT,    RR_RIG_L_LEG_3_JNT},
    {RR_RIG_L_LEG_3_JNT,    RR_RIG_L_FOOT_1_JNT},
    {RR_RIG_R_LEG_1_JNT,    RR_RIG_R_LEG_2_JNT},
    {RR_RIG_R_LEG_2_JNT,    RR_RIG_R_LEG_3_JNT},
    {RR_RIG_R_LEG_3_JNT,    RR_RIG_R_FOOT_1_JNT},
    {RR_RIG_M_NECK_JNT,     RR_RIG_L_ARM_0_JNT},
    {RR_RIG_L_ARM_0_JNT,    RR_RIG_L_ARM_1_JNT},
    {RR_RIG_L_ARM_1_JNT,    RR_RIG_L_ARM_2_JNT},
    {RR_RIG_L_ARM_2_JNT,    RR_RIG_L_ARM_3_JNT},
    {RR_RIG_M_NECK_JNT,     RR_RIG_R_ARM_0_JNT},
    {RR_RIG_R_ARM_0_JNT,    RR_RIG_R_ARM_1_JNT},
    {RR_RIG_R_ARM_1_JNT,    RR_RIG_R_ARM_2_JNT},
    {RR_RIG_R_ARM_2_JNT,    RR_RIG_R_ARM_3_JNT},
};

static void draw_skeleton(ImDrawList* dl, const RR_CAMERA& cam, const RR_PLAYER& p,
                          float sw, float sh, ImU32 col_, float thick) {
    const float (*bones)[3] = best_bones(p);
    if (!bones) return;
    for (auto& e : kBones) {
        int a = e[0], b = e[1];
        if (a < 0 || a >= RR_CHAM_BONES || b < 0 || b >= RR_CHAM_BONES) continue;
        RR_V3 va = { bones[a][0], bones[a][1], bones[a][2] };
        RR_V3 vb = { bones[b][0], bones[b][1], bones[b][2] };
        if (!std::isfinite(va.x) || !std::isfinite(vb.x)) continue;
        float ax, ay, bx, by;
        if (!w2s(cam, va, sw, sh, ax, ay)) continue;
        if (!w2s(cam, vb, sw, sh, bx, by)) continue;
        dl->AddLine(ImVec2(ax, ay), ImVec2(bx, by), col_, thick);
    }
}

// Chams — MI5-style fat bright bone render. Same bone graph as the skeleton
// but drawn thicker with a black outline underneath for readability, and a
// head sphere. We don't have mesh triangle data, so this is a "wire cham".
// The overlay already draws on top of the game's framebuffer, so there's no
// depth test to defeat — any bone we project is visible through walls.
// MI5-style cham: skinned-mesh anchor set. Each anchor is a bind-space point
// multiplied through cham_skin to get world. Gives 12 reliable anchors even
// when p.bone[] is partial. Head sphere + skeleton overlay + silhouette rect.
static void anchor_world(const RR_PLAYER& p, int idx, RR_V3* out) {
    const RR_CHAM_ANCHOR* a = &rr_cham_anchors[idx];
    const float* m = p.cham_skin[a->bone];
    out->x = m[0]*a->p[0] + m[1]*a->p[1] + m[2]*a->p[2] + m[3];
    out->y = m[4]*a->p[0] + m[5]*a->p[1] + m[6]*a->p[2] + m[7];
    out->z = m[8]*a->p[0] + m[9]*a->p[1] + m[10]*a->p[2] + m[11];
}

// Simple pos-and-head cham: project player feet + player head position into
// screen, draw a vertical-bar silhouette. Guaranteed to work for any player
// where pos is finite (every snapshot provides pos). No bone-graph dependency
// — kills the "blue ball" problem for good.
static void draw_cham_simple(ImDrawList* dl, const RR_CAMERA& cam, const RR_PLAYER& p,
                             float sw, float sh) {
    if (!std::isfinite(p.pos.x) || !std::isfinite(p.pos.y) || !std::isfinite(p.pos.z)) return;
    // Head position: use measured head bone if available, else estimate from
    // feet + crouch-adjusted height.
    RR_V3 feet = p.pos;
    RR_V3 head = p.pos;
    bool head_measured = false;
    if (p.nbones >= 5) {
        int h = RR_RIG_M_HEAD_1_JNT;
        if (h >= 0 && h < p.nbones && std::isfinite(p.bone[h][0])) {
            head.x = p.bone[h][0]; head.y = p.bone[h][1]; head.z = p.bone[h][2];
            head_measured = true;
        }
    }
    if (!head_measured) {
        float ht = (p.crouch == 1) ? 1.10f : 1.75f;
        head.y += ht;
    }
    float fx, fy, hx, hy;
    if (!w2s(cam, feet, sw, sh, fx, fy)) return;
    if (!w2s(cam, head, sw, sh, hx, hy)) return;
    float h_px = fy - hy;
    if (h_px < 8.f) return;    // too far / behind cam — skip
    float w_px = h_px * 0.35f;
    if (w_px < 6.f) w_px = 6.f;
    float cx = (fx + hx) * 0.5f;
    ImU32 fill = col(g_cfg.cham_col);
    ImU32 ol   = IM_COL32(0, 0, 0, 220);
    ImU32 fsoft = (fill & 0x00FFFFFF) | 0x66000000u;
    ImVec2 p0(cx - w_px * 0.5f, hy - 2.f);
    ImVec2 p1(cx + w_px * 0.5f, fy + 2.f);
    dl->AddRectFilled(p0, p1, fsoft, 3.f);
    dl->AddRect(p0, p1, ol, 3.f, 0, 1.f);
    dl->AddRect(p0, p1, fill, 3.f, 0, 1.f);
    // Head dot
    float r = h_px * 0.08f;
    if (r < 3.f) r = 3.f; if (r > 12.f) r = 12.f;
    dl->AddCircleFilled(ImVec2(hx, hy + r * 0.5f), r + 1.2f, ol, 16);
    dl->AddCircleFilled(ImVec2(hx, hy + r * 0.5f), r,        fill, 16);
}

static void draw_chams(ImDrawList* dl, const RR_CAMERA& cam, const RR_PLAYER& p,
                       float sw, float sh) {
    // Preferred path: skinned-anchor cham. 12 world-space anchors driven by
    // the mesh's cham_skin matrices. Renders as thick skeleton + head sphere
    // that actually tracks the body (not just a box).
    if (p.cham_valid && p.nbones > 0) {
        RR_V3 w[12]; ImVec2 s[12]; bool ok[12] = {false};
        int n_ok = 0;
        for (int i = 0; i < 12; ++i) {
            anchor_world(p, i, &w[i]);
            if (!std::isfinite(w[i].x) || !std::isfinite(w[i].y) || !std::isfinite(w[i].z)) continue;
            float sx_, sy_;
            if (!w2s(cam, w[i], sw, sh, sx_, sy_)) continue;
            s[i] = ImVec2(sx_, sy_); ok[i] = true; ++n_ok;
        }
        if (n_ok >= 4) {
            ImU32 fill = col(g_cfg.cham_col);
            ImU32 ol   = IM_COL32(0, 0, 0, 220);
            /* Thick skeleton: head→neck→spine3→spine1, arms, legs. */
            static const int edges[][2] = {
                {0,1},{1,2},{2,3},
                {1,4},{4,5},  // L arm
                {1,6},{6,7},  // R arm
                {3,8},{8,9},  // L leg
                {3,10},{10,11} // R leg
            };
            for (auto& e : edges) {
                if (!ok[e[0]] || !ok[e[1]]) continue;
                dl->AddLine(s[e[0]], s[e[1]], ol,   5.f);
                dl->AddLine(s[e[0]], s[e[1]], fill, 3.f);
            }
            // Torso fill polygon: spine3 → L_arm1 → L_leg1 → R_leg1 → R_arm1
            // Filled quad gives a mass to the figure without overlap.
            if (ok[2] && ok[4] && ok[8] && ok[10] && ok[6]) {
                ImU32 fsoft = (fill & 0x00FFFFFF) | 0x70000000u;
                ImVec2 poly[5] = { s[2], s[6], s[10], s[8], s[4] };
                dl->AddConvexPolyFilled(poly, 5, fsoft);
            }
            // Head sphere
            if (ok[0]) {
                float r = 2600.f / (p.dist + 1.f);
                if (r < 3.f) r = 3.f; if (r > 14.f) r = 14.f;
                dl->AddCircleFilled(s[0], r + 1.2f, ol, 18);
                dl->AddCircleFilled(s[0], r,        fill, 18);
            }
            return;
        }
    }
    /* Fallback: simple bar silhouette when cham_skin isn't ready. */
    draw_cham_simple(dl, cam, p, sw, sh);
    return;
    // Prefer cham_skin anchors (what MI5 used, 12 anchors always finite when
    // cham_valid is true). Fall back to p.bone[] rig if cham_skin isn't ready.
    if (p.cham_valid) {
        ImVec2 sp[12]; int ok = 0;
        float min_x = INFINITY, min_y = INFINITY, max_x = -INFINITY, max_y = -INFINITY;
        for (int i = 0; i < 12; ++i) {
            RR_V3 w; anchor_world(p, i, &w);
            if (!std::isfinite(w.x) || !std::isfinite(w.y) || !std::isfinite(w.z)) continue;
            float sx_, sy_;
            if (!w2s(cam, w, sw, sh, sx_, sy_)) continue;
            if (!std::isfinite(sx_) || !std::isfinite(sy_)) continue;
            sp[i] = ImVec2(sx_, sy_);
            if (sx_ < min_x) min_x = sx_; if (sx_ > max_x) max_x = sx_;
            if (sy_ < min_y) min_y = sy_; if (sy_ > max_y) max_y = sy_;
            ok |= (1 << i);
        }
        if (!ok) return;
        float w = max_x - min_x, h = max_y - min_y;
        if (w < 3.f || h < 6.f) return;
        ImU32 fill = col(g_cfg.cham_col);
        ImU32 ol   = IM_COL32(0, 0, 0, 220);
        ImU32 fsoft = (fill & 0x00FFFFFF) | 0x50000000u;
        dl->AddRectFilled(ImVec2(min_x - 1, min_y - 1), ImVec2(max_x + 1, max_y + 1), fsoft, 2.f);
        dl->AddRect(ImVec2(min_x - 1, min_y - 1), ImVec2(max_x + 1, max_y + 1), ol, 2.f, 0, 1.f);
        // Anchor skeleton — pairs we know are connected in the bind palette.
        // 0=head 1=neck 2=spine3 3=spine1 4=L_arm1 5=L_arm2 6=R_arm1 7=R_arm2
        // 8=L_leg1 9=L_leg2 10=R_leg1 11=R_leg2
        static const int edges[][2] = {
            {0,1},{1,2},{2,3},{1,4},{4,5},{1,6},{6,7},
            {3,8},{8,9},{3,10},{10,11}
        };
        for (auto& e : edges) {
            if (!((ok >> e[0]) & 1) || !((ok >> e[1]) & 1)) continue;
            dl->AddLine(sp[e[0]], sp[e[1]], ol,   4.f);
            dl->AddLine(sp[e[0]], sp[e[1]], fill, 2.f);
        }
        if ((ok & 1) && std::isfinite(sp[0].x)) {
            float r = 2600.f / (p.dist + 1.f);
            if (r < 4.f) r = 4.f; if (r > 16.f) r = 16.f;
            dl->AddCircleFilled(sp[0], r + 1.2f, ol, 16);
            dl->AddCircleFilled(sp[0], r,         fill, 16);
        }
        return;
    }
    // Fallback: cham_skin not ready. Try p.bone[] rig via best_bones.
    const float (*bones)[3] = best_bones(p);
    if (!bones) return;
    // Bone-blob guard: compute the rig bounding-box extent in world space.
    // A healthy standing human is ~1.8 m tall; crouched ~1.0 m; a ragdoll on
    // the ground piles into a sub-0.3 m blob. Skip when the extent collapses.
    float lo_x = INFINITY, lo_y = INFINITY, lo_z = INFINITY;
    float hi_x = -INFINITY, hi_y = -INFINITY, hi_z = -INFINITY;
    int finite_n = 0;
    for (int i = 0; i < RR_CHAM_BONES; ++i) {
        float x = bones[i][0], y = bones[i][1], z = bones[i][2];
        if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z)) continue;
        ++finite_n;
        if (x < lo_x) lo_x = x; if (x > hi_x) hi_x = x;
        if (y < lo_y) lo_y = y; if (y > hi_y) hi_y = y;
        if (z < lo_z) lo_z = z; if (z > hi_z) hi_z = z;
    }
    if (finite_n < 8) return;
    float ext_y = hi_y - lo_y;
    float ext_x = hi_x - lo_x;
    float ext_z = hi_z - lo_z;
    float horiz_ext = (ext_x > ext_z) ? ext_x : ext_z;
    // Too short (ragdoll collapse) or sideways-only (fallen over)? Bail — the
    // render would be a single sphere. The caller falls back to skeleton line
    // draw, which handles this case gracefully.
    if (ext_y < 0.6f && horiz_ext < 0.6f) return;
    ImU32 fill = col(g_cfg.cham_col);
    const ImU32 ol = IM_COL32(0, 0, 0, 220);

    // Projection-first approach: project every finite bone, draw convex-hull
    // style with alpha fill. A simple screen bbox + skeleton overlay reads as
    // a solid silhouette without depending on specific bone pair indices.
    ImVec2 pts[RR_CHAM_BONES]; int np = 0;
    float min_x = INFINITY, min_y = INFINITY, max_x = -INFINITY, max_y = -INFINITY;
    for (int i = 0; i < RR_CHAM_BONES; ++i) {
        float wx = bones[i][0], wy = bones[i][1], wz = bones[i][2];
        if (!std::isfinite(wx)) continue;
        RR_V3 v = { wx, wy, wz };
        float sx_, sy_;
        if (!w2s(cam, v, sw, sh, sx_, sy_)) continue;
        if (!std::isfinite(sx_) || !std::isfinite(sy_)) continue;
        pts[np++] = ImVec2(sx_, sy_);
        if (sx_ < min_x) min_x = sx_; if (sx_ > max_x) max_x = sx_;
        if (sy_ < min_y) min_y = sy_; if (sy_ > max_y) max_y = sy_;
    }
    if (np < 3) return;
    float w = max_x - min_x, h2 = max_y - min_y;
    // Final screen-space collapse guard: at >150m a real human is ~10 px tall
    // on 1080p; anything flatter than 3 px is garbage.
    if (w < 3.f || h2 < 6.f) return;

    // Draw filled bbox in cham color at 40% alpha for solid-shape read.
    ImU32 fill_soft = (fill & 0x00FFFFFF) | 0x50000000u;  // force alpha=0x50
    dl->AddRectFilled(ImVec2(min_x - 1, min_y - 1), ImVec2(max_x + 1, max_y + 1),
                      fill_soft, 2.f);
    dl->AddRect(ImVec2(min_x - 1, min_y - 1), ImVec2(max_x + 1, max_y + 1),
                ol, 2.f, 0, 1.f);
    // Overlay all skeleton edges we can resolve on top in the cham color.
    for (auto& e : kBones) {
        int a = e[0], b = e[1];
        if (a < 0 || a >= RR_CHAM_BONES || b < 0 || b >= RR_CHAM_BONES) continue;
        float ax = bones[a][0], ay = bones[a][1], az = bones[a][2];
        float bx = bones[b][0], by = bones[b][1], bz = bones[b][2];
        if (!std::isfinite(ax) || !std::isfinite(bx)) continue;
        RR_V3 va = { ax, ay, az }, vb = { bx, by, bz };
        float sx1, sy1, sx2, sy2;
        if (!w2s(cam, va, sw, sh, sx1, sy1)) continue;
        if (!w2s(cam, vb, sw, sh, sx2, sy2)) continue;
        dl->AddLine(ImVec2(sx1, sy1), ImVec2(sx2, sy2), ol,   4.f);
        dl->AddLine(ImVec2(sx1, sy1), ImVec2(sx2, sy2), fill, 2.f);
    }
    // Head dot — only if the head bone projected (small reinforcement).
    int hb = RR_RIG_M_HEAD_1_JNT;
    if (hb >= 0 && hb < RR_CHAM_BONES && std::isfinite(bones[hb][0])) {
        RR_V3 hv = { bones[hb][0], bones[hb][1], bones[hb][2] };
        float hx, hy;
        if (w2s(cam, hv, sw, sh, hx, hy)) {
            float r = 2600.f / (p.dist + 1.f);
            if (r < 4.f) r = 4.f; if (r > 14.f) r = 14.f;
            dl->AddCircleFilled(ImVec2(hx, hy), r + 1.2f, ol, 14);
            dl->AddCircleFilled(ImVec2(hx, hy), r,          fill, 14);
        }
    }
}

void draw(const RR_CAMERA& cam, const std::vector<RR_PLAYER>& players) {
    if (!g_cfg.esp_enable || !cam.valid) return;
    skel_cache_gc();
    float sw = (float)overlay::g_ov.w;
    float sh = (float)overlay::g_ov.h;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    ImU32 default_c = col(g_cfg.esp_box_col);
    ImU32 txt_c = col(g_cfg.esp_text_col);
    ImU32 ol_c  = IM_COL32(0, 0, 0, 220);
    float thick = g_cfg.esp_box_thickness;

    char buf[96];

    for (const auto& p : players) {
        if (!p.valid || p.dead) continue;
        if (p.local && !g_cfg.show_self) continue;
        if (p.is_loot || p.is_vehicle) continue; // loot handled elsewhere
        if (!std::isfinite(p.dist) || p.dist > g_cfg.esp_max_dist) continue;

        // Relationship filters: hide clan / police unless their toggle is on.
        if ((p.relationships & 1u) && !g_cfg.show_clan)   continue;  // RR_REL_CLAN
        if ((p.relationships & 2u) && !g_cfg.show_police) continue;  // RR_REL_POLICE

        // Per-role color driven by the IL2CPP PlayerRoleDescription string
        // rr_game publishes in p.role. MI5's palette:
        //   Cop                 -> blue   + "cop"
        //   Citizen             -> white  + "citizen"
        //   Robber (criminal)   -> red    + "criminal"
        //   ClanBattleMember    -> green  + "clan"
        //   anything else       -> default box color + role label passthrough
        ImU32 box_c = default_c;
        const char* role_label = p.role[0] ? p.role : "player";
        if (p.role[0]) {
            if (!_stricmp(p.role, "Cop")) {
                box_c = IM_COL32( 90, 170, 255, 255);
                role_label = "cop";
            } else if (!_stricmp(p.role, "Citizen")) {
                box_c = IM_COL32(230, 230, 230, 255);
                role_label = "citizen";
            } else if (!_stricmp(p.role, "Robber")) {
                box_c = default_c;                          // user's red
                role_label = "criminal";
            } else if (!_stricmp(p.role, "ClanBattleMember")) {
                box_c = IM_COL32( 80, 220, 120, 255);
                role_label = "clan";
            } else if (!_stricmp(p.role, "Hubber")) {
                box_c = IM_COL32(200, 200, 200, 255);
                role_label = "hubber";
            } else if (!_stricmp(p.role, "Prisoner")) {
                box_c = IM_COL32(255, 180,  60, 255);
                role_label = "prisoner";
            } else if (!_stricmp(p.role, "Settler")) {
                box_c = IM_COL32(180, 140,  90, 255);
                role_label = "settler";
            }
        } else if (p.relationships & 1u) {
            box_c = IM_COL32( 80, 220, 120, 255);
            role_label = "clan";
        }
        if (esp_friend_has(p.id, p.name)) {
            box_c = IM_COL32( 72, 235, 110, 255);
            role_label = "friend";
        }

        // Head screen pos for box top, feet (pos) for bottom.
        float fx, fy, hx, hy;
        RR_V3 feet = p.pos;
        RR_V3 head = p.head;
        if (!w2s(cam, feet, sw, sh, fx, fy)) continue;
        if (!w2s(cam, head, sw, sh, hx, hy)) continue;

        // Players in vehicles: head bone and p.pos are sampled at different
        // rates and reference different anchors (seat socket vs car origin),
        // so (fy - hy) blows up when the car is moving and the box drifts
        // above the vehicle. Force distance-based box for in-car targets.
        float top_y, bot_y, h_px;
        if (!p.inveh && fy > hy && (fy - hy) > 4.f &&
            (fy - hy) < 400.f) {
            top_y = hy; bot_y = fy; h_px = fy - hy;
        } else {
            h_px = 1800.f / (p.dist + 1.f);
            if (h_px < 24.f) h_px = 24.f;
            if (h_px > 400.f) h_px = 400.f;
            // In a car, feet projection is unreliable — anchor on the HEAD
            // screen point and extend box DOWN from there. Head bone is live.
            if (p.inveh) {
                top_y = hy - h_px * 0.15f;
                bot_y = hy + h_px * 0.85f;
                fx    = hx;  // center on head too
            } else {
                top_y = fy - h_px; bot_y = fy;
            }
        }
        float w_px = h_px * 0.45f;
        ImVec2 p0(fx - w_px * 0.5f, top_y);
        ImVec2 p1(fx + w_px * 0.5f, bot_y);

        if (g_cfg.esp_box) {
            if (g_cfg.esp_filled) {
                ImU32 fill = (box_c & 0x00FFFFFF) | (0x40u << 24);
                dl->AddRectFilled(p0, p1, fill);
            }
            // Corner-bracket box per screenshot 3 — the native Rob Run look.
            draw_corner_box(dl, p0, p1, box_c, ol_c, thick, g_cfg.esp_outline);
        }

        // Chams first (underneath skeleton so they don't hide the thin bones).
        // Skip skeleton/chams when target is tiny on screen — unreadable + CPU.
        // Also skip past perf_detail_dist for weak PCs (default 150m).
        bool big_enough = (h_px >= 20.f);
        bool in_detail_range = (p.dist <= g_cfg.perf_detail_dist);
        if (g_cfg.esp_cham      && big_enough && in_detail_range) draw_chams   (dl, cam, p, sw, sh);
        if (g_cfg.esp_skeleton  && big_enough && in_detail_range) draw_skeleton(dl, cam, p, sw, sh, box_c, thick);

        // Head dot at the projected head bone (independent of skeleton toggle).
        if (g_cfg.esp_head_dot) {
            float dot_r = h_px * 0.055f;
            if (dot_r < 2.f) dot_r = 2.f;
            if (dot_r > 6.f) dot_r = 6.f;
            dl->AddCircle(ImVec2(hx, hy), dot_r + 1.f, ol_c, 10, 2.f);
            dl->AddCircleFilled(ImVec2(hx, hy), dot_r, box_c, 10);
        }

        // Facing triangle above the head (matches example2 compass arrow).
        if (g_cfg.esp_facing_triangle && std::isfinite(p.rot_yaw)) {
            float tri_y = p0.y - 14.f;
            draw_facing_triangle(dl, fx, tri_y, p.rot_yaw,
                                 IM_COL32(255, 200, 60, 255), ol_c);
        }

        // Snapline from screen origin to the feet of the box.
        if (g_cfg.esp_tracer) {
            float ox = sw * 0.5f;
            float oy = (g_cfg.tracer_origin == 0) ? 0.f
                     : (g_cfg.tracer_origin == 1) ? sh * 0.5f
                                                  : sh;
            dl->AddLine(ImVec2(ox, oy), ImVec2(fx, bot_y), box_c, 1.0f);
        }

        // Text layout. Above box (lowest→highest stack): role, then name.
        // Below box (top→down): distance, then weapon (icon/name). Everything
        // is TIGHT — 1px gaps — because any slack reads as "something is
        // wrong" with the ESP.
        if (g_cfg.esp_name && p.name[0]) {
            // Smaller text so the name doesn't dominate on close enemies.
            const float small_sz = 11.f;
            ImFont* fnt = ImGui::GetFont();
            ImVec2 ns = fnt->CalcTextSizeA(small_sz, FLT_MAX, 0.0f, p.name);
            // Inline "name | ROLE" tag: name, thin separator, role pill. Width
            // laid out so the whole block is centered above the box, matching
            // the mobile Rob Run look in the reference screenshot.
            if (g_cfg.esp_role_pill && role_label && *role_label) {
                char role_up[32]{};
                { int i = 0; for ( ; role_label[i] && i < 31; ++i)
                    role_up[i] = (char)std::toupper((unsigned char)role_label[i]); }
                ImVec2 rs = fnt->CalcTextSizeA(small_sz, FLT_MAX, 0.0f, role_up);
                const float sep_w   = 5.f;
                const float total_w = ns.x + sep_w + rs.x;
                ImVec2 origin(fx - total_w * 0.5f, top_y - ns.y - 2.f);
                text_outlined_s(dl, origin, txt_c, p.name, small_sz);
                float sep_x = origin.x + ns.x + sep_w * 0.5f;
                dl->AddText(fnt, small_sz, ImVec2(sep_x - 1.f, origin.y), IM_COL32(0,0,0,220), "|");
                dl->AddText(fnt, small_sz, ImVec2(sep_x,       origin.y), (box_c & 0x00FFFFFF) | 0xE0000000u, "|");
                text_outlined_s(dl, ImVec2(origin.x + ns.x + sep_w, origin.y), box_c, role_up, small_sz);
            } else {
                // Classic stacked: name immediately above box, role above name.
                ImVec2 t(fx - ns.x * 0.5f, top_y - ns.y - 1.f);
                text_outlined(dl, t, txt_c, p.name);
                if (role_label && *role_label) {
                    ImVec2 rs = ImGui::CalcTextSize(role_label);
                    ImVec2 rt(fx - rs.x * 0.5f, t.y - rs.y - 1.f);
                    text_outlined(dl, rt, box_c, role_label);
                }
            }
        }

        // In-car indicator — small "[CAR]" after distance if enabled.
        float next_bot_y = bot_y + 1.f;
        if (g_cfg.esp_dist) {
            if (g_cfg.esp_show_in_car && p.inveh)
                std::snprintf(buf, sizeof(buf), "%.0fm [CAR]", p.dist);
            else
                std::snprintf(buf, sizeof(buf), "%.0fm", p.dist);
            ImVec2 sz = ImGui::CalcTextSize(buf);
            ImVec2 t(fx - sz.x * 0.5f, next_bot_y);
            ImU32 dc = (g_cfg.esp_show_in_car && p.inveh)
                           ? IM_COL32(255, 180, 60, 255) : txt_c;
            text_outlined(dl, t, dc, buf);
            next_bot_y = t.y + sz.y + 1.f;
        }
        if (g_cfg.esp_weapon && p.weapon[0]) {
            const char* fname = p.weapon;
            int tier = 1;
            weapon_lookup(p.weapon, &fname, nullptr, &tier);
            ImU32 wc = rarity_color(tier);

            bool want_icon = (g_cfg.esp_weapon_display == 1 || g_cfg.esp_weapon_display == 2);
            bool want_name = (g_cfg.esp_weapon_display == 0 || g_cfg.esp_weapon_display == 2);

            int iw = 0, ih = 0;
            ID3D11ShaderResourceView* icon = want_icon ? get_weapon_icon(p.weapon, &iw, &ih) : nullptr;
            float icon_h = 18.f;
            float icon_w = (iw > 0 && ih > 0) ? (icon_h * ((float)iw / (float)ih)) : (icon_h * 1.6f);
            if (icon_w > 54.f) {
                icon_h *= 54.f / icon_w;
                icon_w = 54.f;
            }
            ImVec2 name_sz = want_name ? ImGui::CalcTextSize(fname) : ImVec2(0,0);
            float gap = (icon && want_name) ? 4.f : 0.f;
            float total_w = (icon ? icon_w : 0.f) + gap + name_sz.x;
            float x = fx - total_w * 0.5f;
            float y = next_bot_y;   // tight — just under the distance line

            if (icon) {
                dl->AddImage((ImTextureID)icon,
                             ImVec2(x, y),
                             ImVec2(x + icon_w, y + icon_h));
                x += icon_w + gap;
            }
            if (want_name) {
                ImVec2 tp(x, y + (icon_h - name_sz.y) * 0.5f);
                text_outlined(dl, tp, wc, fname);
            }
        }
    }
}

void draw_bushes(const RR_CAMERA& cam) {
    if (!g_cfg.bushes_enable || !cam.valid) return;
    if (g_wcfg_ui.cat_on[wc_cargo] || g_wcfg_ui.cat_on[wc_bcargo]) return;
    float sw = (float)overlay::g_ov.w;
    float sh = (float)overlay::g_ov.h;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();

    constexpr int MAX_B = 128;
    RR_V3 pos[MAX_B];
    int   tier[MAX_B];
    int   mature[MAX_B];
    int n = rr_bush_snapshot(pos, tier, mature, MAX_B);

    ImU32 ol = IM_COL32(0, 0, 0, 220);

    for (int i = 0; i < n; ++i) {
        if (!mature[i] && !g_cfg.bushes_growing) continue;
        if ( mature[i] && !g_cfg.bushes_mature)  continue;

        // Project the bush base and a point roughly "one bush tall" above it.
        // The height-above-base pair gives us a real box that scales with
        // distance the same way the ESP box does for players.
        RR_V3 top3 = { pos[i].x, pos[i].y + 1.2f, pos[i].z };
        float bx, by, tx, ty;
        if (!game_w2s(&cam, &pos[i],  (int)sw, (int)sh, &bx, &by)) continue;
        if (!game_w2s(&cam, &top3,    (int)sw, (int)sh, &tx, &ty)) continue;

        float dx = pos[i].x - cam.pos.x;
        float dy = pos[i].y - cam.pos.y;
        float dz = pos[i].z - cam.pos.z;
        float d = std::sqrt(dx*dx + dy*dy + dz*dz);
        if (d > g_cfg.bushes_max_dist) continue;

        // Rarity color (T1 green, T2 purple, T3 gold). Flip if game uses
        // different mapping — same bush name strings either way.
        ImU32 c = (tier[i] == 3) ? IM_COL32(255, 200,  60, 255)
                : (tier[i] == 2) ? IM_COL32(190, 110, 255, 255)
                                 : IM_COL32( 80, 220, 120, 255);

        // Build a plausible box: top uses the projected elevated point, box
        // width proportional to its visible height. Floors to a readable size.
        float box_top_y = ty;
        float box_bot_y = by;
        if (box_top_y > box_bot_y) {
            float tmp = box_top_y; box_top_y = box_bot_y; box_bot_y = tmp;
        }
        float h = box_bot_y - box_top_y;
        if (h < 14.f) h = 14.f;
        if (h > 300.f) h = 300.f;
        float w_px = h * 0.55f;
        ImVec2 p0(bx - w_px * 0.5f, box_top_y);
        ImVec2 p1(bx + w_px * 0.5f, box_top_y + h);

        // Outlined rarity-color box.
        dl->AddRect(ImVec2(p0.x - 1, p0.y - 1), ImVec2(p1.x + 1, p1.y + 1), ol, 0.f, 0, 2.2f);
        dl->AddRect(p0, p1, c, 0.f, 0, 1.3f);

        // Icon above the box, name above the icon. Icon tinted by rarity.
        ID3D11ShaderResourceView* icon = get_bush_icon();
        float icon_sz = 22.f;
        float label_bot = p0.y - 2.f;
        if (icon) {
            ImVec2 ip(bx - icon_sz * 0.5f, p0.y - icon_sz - 2.f);
            ImVec2 ip2(ip.x + icon_sz, ip.y + icon_sz);
            dl->AddImage((ImTextureID)icon, ip, ip2,
                         ImVec2(0,0), ImVec2(1,1), c);
            label_bot = ip.y - 1.f;
        }
        const char* name = mature[i] ? "MATURE BUSH" : "GROWING BUSH";
        ImVec2 ns = ImGui::CalcTextSize(name);
        ImVec2 np(bx - ns.x * 0.5f, label_bot - ns.y);
        text_outlined(dl, np, c, name);

        // Rarity below the box, in its own color.
        const char* rar = (tier[i] == 3) ? "LEGENDARY"
                       : (tier[i] == 2) ? "EPIC"
                                        : "COMMON";
        char line[48];
        std::snprintf(line, sizeof line, "%s  %.0fm", rar, d);
        ImVec2 rs = ImGui::CalcTextSize(line);
        ImVec2 rp(bx - rs.x * 0.5f, p1.y + 2.f);
        text_outlined(dl, rp, c, line);
    }
}

// Death bags: RandomLootObjectModel bags that appeared AFTER session start.
// Static trash bins (garbage1-4, cargo*, carcargo*) are RandomLootObjectModel
// too but have existed since the map streamed in — they fail the age gate.
// A death bag spawns mid-match and ticks down from 5:00. When the first-seen
// timestamp hits (now - 5min) the entry ages out of the ESP.
void draw_death_bags(const RR_CAMERA& cam, const std::vector<RR_PLAYER>& players) {
    if (!g_cfg.show_dropped_loot || !cam.valid) return;
    constexpr uint64_t BAG_LIFE_MS = 5ULL * 60ULL * 1000ULL;  // 5 min countdown
    constexpr size_t   CACHE_SZ    = 512;
    struct BagSeen { uint64_t addr; uint64_t first_ms; };
    static BagSeen s_seen[CACHE_SZ] = {};
    static uint64_t s_warm_ms = 0;
    uint64_t now = GetTickCount64();
    // 3-second warmup grace: on overlay start every current bag addr is
    // "new" to us but may be a pre-existing trash bin. Register all addrs
    // during warmup as if they were already 5min old so they never label.
    if (s_warm_ms == 0) s_warm_ms = now;
    bool in_warmup = (now - s_warm_ms) < 3000ULL;

    float sw = (float)overlay::g_ov.w;
    float sh = (float)overlay::g_ov.h;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    ImU32 fill = IM_COL32(255, 185,  70, 240);
    ImU32 ol   = IM_COL32(  0,   0,   0, 220);
    ImU32 txt  = IM_COL32(245, 230, 200, 255);
    for (const auto& p : players) {
        if (!p.valid) continue;
        /* Only kind 5 = WorldEntitiesModel._loots (actual death-drop bags).
         * Kind 2 was a legacy "loot node" from a different dict scan that
         * labelled unrelated map loot as "BodyBag" — drop it. */
        if (p.is_loot != 5) continue;
        if (!p.addr) continue;
        float rng = g_cfg.death_bag_range > 0.f ? g_cfg.death_bag_range : g_cfg.loot_max_dist;
        if (!std::isfinite(p.dist) || p.dist > rng) continue;

        // Lookup or insert in open-addressed cache (linear probe, 8 slots).
        size_t h = (size_t)((p.addr * 2654435761ULL) % CACHE_SZ);
        BagSeen* slot = nullptr;
        for (int probe = 0; probe < 8; ++probe) {
            size_t idx = (h + probe) % CACHE_SZ;
            if (s_seen[idx].addr == p.addr) { slot = &s_seen[idx]; break; }
            if (s_seen[idx].addr == 0)      { slot = &s_seen[idx]; break; }
        }
        if (!slot) continue;
        if (slot->addr == 0) {
            slot->addr = p.addr;
            // Warmup: pre-existing addr → stamp as already-expired so trash
            // bins never label. Post-warmup: fresh addr → real spawn, stamp now.
            slot->first_ms = in_warmup ? (now - BAG_LIFE_MS - 1) : now;
        }
        uint64_t age = now - slot->first_ms;
        if (age >= BAG_LIFE_MS) continue;  // expired or trash bin

        RR_V3 pos = p.pos;
        float sx, sy;
        if (!game_w2s(&cam, &pos, (int)sw, (int)sh, &sx, &sy)) continue;
        dl->AddCircleFilled(ImVec2(sx, sy), 4.f, fill, 14);
        dl->AddCircle(ImVec2(sx, sy), 4.5f, ol, 14, 1.f);
        uint64_t left_ms = BAG_LIFE_MS - age;
        unsigned mm = (unsigned)(left_ms / 60000ULL);
        unsigned ss = (unsigned)((left_ms / 1000ULL) % 60);
        char buf[48];
        std::snprintf(buf, sizeof buf, "BODY BAG  %u:%02u", mm, ss);
        float sz = g_cfg.bag_label_size;
        if (sz < 10.f) sz = 10.f; if (sz > 24.f) sz = 24.f;
        ImVec2 ts0 = ImGui::CalcTextSize(buf);
        float scale = sz / ImGui::GetFontSize();
        ImVec2 ts(ts0.x * scale, ts0.y * scale);
        ImVec2 tp(sx - ts.x * 0.5f, sy + 6.f);
        text_outlined_s(dl, tp, txt, buf, sz);
    }
}

// Vehicle loot bags — kind 6 from WorldEntitiesModel._vehicleLoots. These are
// the loose-cargo drop points vehicles leave when destroyed or looted. Styled
// cyan so they read distinct from amber death bags.
void draw_vehicle_bags(const RR_CAMERA& cam, const std::vector<RR_PLAYER>& players) {
    if (!g_cfg.show_wreck_loot || !cam.valid) return;
    float sw = (float)overlay::g_ov.w;
    float sh = (float)overlay::g_ov.h;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    ImU32 fill = IM_COL32( 90, 210, 255, 240);
    ImU32 ol   = IM_COL32(  0,   0,   0, 220);
    ImU32 txt  = IM_COL32(220, 240, 255, 255);
    /* Vehicle loot bag — dot + "VEHICLE LOOT" + 5:00 countdown. Same local
     * first-seen cache shape as death bags; game doesn't publish despawn time. */
    constexpr uint64_t VLIFE_MS = 5ULL * 60ULL * 1000ULL;
    constexpr size_t   VCACHE_SZ = 256;
    struct VSeen { uint64_t addr; uint64_t first_ms; };
    static VSeen s_vseen[VCACHE_SZ] = {};
    static uint64_t s_vwarm_ms = 0;
    uint64_t now_v = GetTickCount64();
    if (s_vwarm_ms == 0) s_vwarm_ms = now_v;
    bool v_warm = (now_v - s_vwarm_ms) < 3000ULL;

    for (const auto& p : players) {
        if (!p.valid || p.is_loot != 6 || !p.addr) continue;
        float rng = g_cfg.vehicle_bag_range > 0.f ? g_cfg.vehicle_bag_range : g_cfg.loot_max_dist;
        if (!std::isfinite(p.dist) || p.dist > rng) continue;

        size_t h = (size_t)((p.addr * 2654435761ULL) % VCACHE_SZ);
        VSeen* slot = nullptr;
        for (int probe = 0; probe < 8; ++probe) {
            size_t idx = (h + probe) % VCACHE_SZ;
            if (s_vseen[idx].addr == p.addr) { slot = &s_vseen[idx]; break; }
            if (s_vseen[idx].addr == 0)      { slot = &s_vseen[idx]; break; }
        }
        if (!slot) continue;
        if (slot->addr == 0) {
            slot->addr = p.addr;
            slot->first_ms = v_warm ? (now_v - VLIFE_MS - 1) : now_v;
        }
        uint64_t age = now_v - slot->first_ms;
        if (age >= VLIFE_MS) continue;

        RR_V3 pos = p.pos;
        float sx, sy;
        if (!game_w2s(&cam, &pos, (int)sw, (int)sh, &sx, &sy)) continue;
        dl->AddCircleFilled(ImVec2(sx, sy), 4.f, fill, 14);
        dl->AddCircle(ImVec2(sx, sy), 4.5f, ol, 14, 1.f);

        uint64_t left_ms = VLIFE_MS - age;
        unsigned mm = (unsigned)(left_ms / 60000ULL);
        unsigned ss = (unsigned)((left_ms / 1000ULL) % 60);
        char buf[48];
        std::snprintf(buf, sizeof buf, "VEHICLE LOOT  %u:%02u", mm, ss);
        float sz = g_cfg.bag_label_size;
        if (sz < 10.f) sz = 10.f; if (sz > 24.f) sz = 24.f;
        ImVec2 ts0 = ImGui::CalcTextSize(buf);
        float scale = sz / ImGui::GetFontSize();
        ImVec2 ts(ts0.x * scale, ts0.y * scale);
        ImVec2 tp(sx - ts.x * 0.5f, sy + 6.f);
        text_outlined_s(dl, tp, txt, buf, sz);
    }
}

// Dead body — single filled dot + "DEAD BODY" + 5:00 countdown (first-seen
// tracked locally since the game doesn't expose despawn time). Compact UI,
// same cache strategy as draw_death_bags.
void draw_dead_bodies(const RR_CAMERA& cam, const std::vector<RR_PLAYER>& players) {
    if (!g_cfg.show_dead_bodies || !cam.valid) return;
    constexpr uint64_t BODY_LIFE_MS = 5ULL * 60ULL * 1000ULL;
    constexpr size_t CACHE_SZ = 256;
    struct Seen { uint64_t addr; uint64_t first_ms; };
    static Seen s_seen[CACHE_SZ] = {};
    static uint64_t s_warm_ms = 0;
    uint64_t now = GetTickCount64();
    if (s_warm_ms == 0) s_warm_ms = now;
    bool in_warmup = (now - s_warm_ms) < 3000ULL;

    float sw = (float)overlay::g_ov.w;
    float sh = (float)overlay::g_ov.h;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    ImU32 dot = IM_COL32(255,  70,  70, 240);
    ImU32 ol  = IM_COL32(  0,   0,   0, 220);
    ImU32 txt = IM_COL32(255, 220, 220, 255);
    for (const auto& p : players) {
        if (!p.valid || !p.dead || !p.addr) continue;
        if (p.is_loot || p.is_vehicle || p.local) continue;
        if (!std::isfinite(p.dist) || p.dist > g_cfg.dead_body_range) continue;

        size_t h = (size_t)((p.addr * 2654435761ULL) % CACHE_SZ);
        Seen* slot = nullptr;
        for (int probe = 0; probe < 8; ++probe) {
            size_t idx = (h + probe) % CACHE_SZ;
            if (s_seen[idx].addr == p.addr) { slot = &s_seen[idx]; break; }
            if (s_seen[idx].addr == 0)      { slot = &s_seen[idx]; break; }
        }
        if (!slot) continue;
        if (slot->addr == 0) {
            slot->addr = p.addr;
            /* On warm-up (first 3s), pretend the body is already a few seconds
             * old so the fresh "5:00" timer doesn't appear for corpses that
             * existed before overlay start. Intentionally does NOT pre-age
             * them past BODY_LIFE_MS — old bug skipped every body forever. */
            slot->first_ms = in_warmup ? (now > 10000ULL ? now - 10000ULL : now) : now;
        }
        uint64_t age = now - slot->first_ms;
        if (age >= BODY_LIFE_MS) continue;

        RR_V3 pos = p.pos;
        float sx, sy;
        if (!game_w2s(&cam, &pos, (int)sw, (int)sh, &sx, &sy)) continue;

        dl->AddCircleFilled(ImVec2(sx, sy), 4.f, dot, 14);
        dl->AddCircle(ImVec2(sx, sy), 4.5f, ol, 14, 1.f);

        uint64_t left_ms = BODY_LIFE_MS - age;
        unsigned mm = (unsigned)(left_ms / 60000ULL);
        unsigned ss = (unsigned)((left_ms / 1000ULL) % 60);
        char buf[48];
        std::snprintf(buf, sizeof buf, "DEAD BODY  %u:%02u", mm, ss);
        float sz = g_cfg.bag_label_size;
        if (sz < 10.f) sz = 10.f; if (sz > 24.f) sz = 24.f;
        ImVec2 ts0 = ImGui::CalcTextSize(buf);
        float scale = sz / ImGui::GetFontSize();
        ImVec2 ts(ts0.x * scale, ts0.y * scale);
        ImVec2 tp(sx - ts.x * 0.5f, sy + 6.f);
        text_outlined_s(dl, tp, txt, buf, sz);
    }
}

// Vehicle markers: a small dot at the vehicle world position + the vehicle
// type name underneath. Lit only when "Vehicle Markers" is on.
void draw_vehicles(const RR_CAMERA& cam, const std::vector<RR_PLAYER>& players) {
    if (!g_cfg.show_vehicle_markers || !cam.valid) return;
    float sw = (float)overlay::g_ov.w;
    float sh = (float)overlay::g_ov.h;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    ImU32 dot_c  = IM_COL32(255, 220,  80, 255);
    ImU32 text_c = IM_COL32(240, 240, 240, 255);
    for (const auto& p : players) {
        if (!p.valid || !p.is_vehicle) continue;
        if (!std::isfinite(p.dist)) continue;
        if (p.dist > g_cfg.esp_max_dist) continue;
        RR_V3 pos = p.pos;
        float sx, sy;
        if (!game_w2s(&cam, &pos, (int)sw, (int)sh, &sx, &sy)) continue;
        dl->AddCircleFilled(ImVec2(sx, sy), 4.f, dot_c);
        dl->AddCircle(ImVec2(sx, sy), 4.f, IM_COL32(0,0,0,200), 0, 1.2f);
        const char* nm = p.veh[0] ? p.veh : (p.is_vehicle == 2 ? "Heli" : "Car");
        char line[48];
        std::snprintf(line, sizeof line, "%s  %.0fm", nm, p.dist);
        ImVec2 ts = ImGui::CalcTextSize(line);
        ImVec2 tp(sx - ts.x * 0.5f, sy + 6.f);
        text_outlined(dl, tp, text_c, line);

        /* Vehicle occupants — list nicknames of remote players whose
         * vehicle_id matches this vehicle's id. One line per occupant,
         * drawn under the type/distance label. Backlog: Kursai parity. */
        if (g_cfg.show_vehicle_occupants) {
            float line_y = sy + 6.f + ts.y;
            int shown = 0;
            for (const auto& q : players) {
                if (shown >= 4) break;
                if (!q.valid || q.is_vehicle || q.is_loot || q.local) continue;
                if (!q.inveh || q.vehicle_id != p.id) continue;
                if (!q.name[0]) continue;
                ImVec2 nts = ImGui::CalcTextSize(q.name);
                ImVec2 ntp(sx - nts.x * 0.5f, line_y);
                text_outlined(dl, ntp, IM_COL32(200,220,255,255), q.name);
                line_y += nts.y;
                ++shown;
            }
        }
    }
}

// Off-screen edge indicators — a small triangle at the screen edge pointing
// toward each off-screen enemy within edge_indicator_range meters. Shows the
// weapon short-tag next to the arrow when space allows. Enemies IN view are
// skipped (the normal ESP covers them).
void draw_edge_indicators(const RR_CAMERA& cam, const std::vector<RR_PLAYER>& players) {
    if (!g_cfg.edge_indicators || !cam.valid) return;
    float sw = (float)overlay::g_ov.w;
    float sh = (float)overlay::g_ov.h;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    float margin = 36.f;
    float cx = sw * 0.5f, cy = sh * 0.5f;

    for (const auto& p : players) {
        if (!p.valid || p.dead || p.local) continue;
        if (p.is_vehicle || p.is_loot) continue;
        if ((p.relationships & 1u) && !g_cfg.show_clan)   continue;
        if ((p.relationships & 2u) && !g_cfg.show_police) continue;
        if (!std::isfinite(p.dist) || p.dist > g_cfg.edge_indicator_range) continue;

        // If the player projects on-screen, skip the arrow.
        float sx, sy;
        bool on = w2s(cam, p.pos, sw, sh, sx, sy)
                  && sx > 0 && sx < sw && sy > 0 && sy < sh;
        if (on) continue;

        // Direction from camera to player in camera-local XZ.
        float dx = p.pos.x - cam.pos.x;
        float dz = p.pos.z - cam.pos.z;
        float fcx = cam.fwd.x, fcz = cam.fwd.z;
        float flen = std::sqrt(fcx*fcx + fcz*fcz);
        if (flen < 1e-3f) continue;
        fcx /= flen; fcz /= flen;
        float rx =  dx * fcz - dz * fcx;      // local right
        float ry =  dx * fcx + dz * fcz;      // local forward
        float ang = std::atan2(rx, ry);       // 0 = dead ahead, +=right, -=left

        // Pin either to the screen rect perimeter (default) or to the FOV ring
        // if the user wants a compact HUD. The FOV mode only triggers when the
        // FOV circle itself is being drawn AND radius is large enough to read.
        float rsx = std::sin(ang), rcy = -std::cos(ang);   // -cos: up is forward
        float tx, ty;
        float fov_r = (float)br_get()->aa_fov_px;
        if (g_cfg.edge_indicators_on_fov && g_cfg.aim_draw_fov && fov_r >= 48.f) {
            // Place the arrow just outside the FOV circle. Was +14; user asked
            // for more room, now +28.
            float R = fov_r + 28.f;
            tx = cx + rsx * R;
            ty = cy + rcy * R;
        } else {
            tx = cx;
            ty = cy;
            float scale_x = (cx - margin) / (std::fabs(rsx) + 1e-6f);
            float scale_y = (cy - margin) / (std::fabs(rcy) + 1e-6f);
            float t = scale_x < scale_y ? scale_x : scale_y;
            tx = cx + rsx * t;
            ty = cy + rcy * t;
        }

        // Rotation angle for the arrow (pointing away from screen center).
        float arrow_rad = std::atan2(rcy, rsx);  // ImGui tri built pointing right by default
        float a = arrow_rad;
        float cosA = std::cos(a), sinA = std::sin(a);

        auto rot = [&](ImVec2 v) {
            return ImVec2(tx + v.x * cosA - v.y * sinA,
                          ty + v.x * sinA + v.y * cosA);
        };
        /* Smaller arrow (was 14/6; now 10/4). */
        ImVec2 tip (rot(ImVec2( 10, 0)));
        ImVec2 lf  (rot(ImVec2(-4,  5)));
        ImVec2 rt  (rot(ImVec2(-4, -5)));

        /* Color: cop=blue, clan/police bit=green, robber=red, else default red. */
        ImU32 c = IM_COL32(255, 70, 70, 255);
        if      (p.role[0] && !_stricmp(p.role, "Cop")) c = IM_COL32( 90, 170, 255, 255);
        else if (p.relationships & 2u)                  c = IM_COL32( 90, 170, 255, 255);
        else if (p.relationships & 1u)                  c = IM_COL32( 80, 220, 120, 255);
        dl->AddTriangle    (tip, lf, rt, IM_COL32(0,0,0,220), 2.4f);
        dl->AddTriangleFilled(tip, lf, rt, c);

        // Label mode: 0 name, 1 icon, 2 both, 3 none.
        int mode = g_cfg.edge_indicator_display;
        if (mode < 0 || mode > 3) mode = 0;
        if (mode != 3 && p.weapon[0]) {
            const char* fname = p.weapon;
            int tier = 1;
            weapon_lookup(p.weapon, &fname, nullptr, &tier);
            ImU32 wc = rarity_color(tier);
            int iw = 0, ih = 0;
            ID3D11ShaderResourceView* ico = (mode == 1 || mode == 2) ? get_weapon_icon(p.weapon, &iw, &ih) : nullptr;
            float ico_h = 18.f;
            float ico_w = (iw > 0 && ih > 0) ? (ico_h * ((float)iw / (float)ih)) : 22.f;
            if (ico_w > 46.f) {
                ico_h *= 46.f / ico_w;
                ico_w = 46.f;
            }
            /* Icon-only requested but PNG missing — fall back to name so
             * the label isn't invisible. Prevents "I picked Icon and see
             * nothing" from users whose weapon id has no bundled sprite. */
            bool show_text = (mode != 1) || !ico;
            ImVec2 text_sz = show_text ? ImGui::CalcTextSize(fname) : ImVec2(0, 0);
            float total_w = text_sz.x + (ico ? ico_w + 4.f : 0.f);
            float total_h = ico ? (ico_h > text_sz.y ? ico_h : text_sz.y) : text_sz.y;
            // Place label away from arrow tip, toward screen center.
            ImVec2 base(tx - rsx * (total_w * 0.5f + 16.f) - total_w * 0.5f,
                        ty - rcy * (total_h * 0.5f + 16.f) - total_h * 0.5f);
            if (ico) {
                ImVec2 ip(base.x, base.y + (total_h - ico_h) * 0.5f);
                dl->AddImage((ImTextureID)ico, ip,
                             ImVec2(ip.x + ico_w, ip.y + ico_h));
                base.x += ico_w + 4.f;
            }
            if (show_text) {
                ImVec2 lp(base.x, base.y + (total_h - text_sz.y) * 0.5f);
                text_outlined(dl, lp, wc, fname);
            }
        }
    }
}

void draw_radar(const RR_CAMERA& cam, const std::vector<RR_PLAYER>& players) {
    if (!g_cfg.radar_enable || !cam.valid) return;
    float R = (float)g_cfg.radar_size;
    if (R < 60.f) R = 60.f;
    if (R > 220.f) R = 220.f;
    float margin = 18.f;
    float sw = (float)overlay::g_ov.w;
    ImVec2 c(sw - R - margin, R + margin);              // top-right corner
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    dl->AddRectFilled(ImVec2(c.x - R - 6, c.y - R - 6),
                      ImVec2(c.x + R + 6, c.y + R + 6),
                      IM_COL32(13, 15, 22, 200), 8.f);
    dl->AddRect(ImVec2(c.x - R - 6, c.y - R - 6),
                ImVec2(c.x + R + 6, c.y + R + 6),
                IM_COL32(96, 165, 250, 160), 8.f, 0, 1.2f);
    dl->AddCircle(c, R,         IM_COL32(60, 70, 90, 180), 48, 1.f);
    dl->AddCircle(c, R * 0.66f, IM_COL32(60, 70, 90, 140), 48, 1.f);
    dl->AddCircle(c, R * 0.33f, IM_COL32(60, 70, 90, 140), 36, 1.f);
    dl->AddLine(ImVec2(c.x - R, c.y), ImVec2(c.x + R, c.y), IM_COL32(60, 70, 90, 140), 1.f);
    dl->AddLine(ImVec2(c.x, c.y - R), ImVec2(c.x, c.y + R), IM_COL32(60, 70, 90, 140), 1.f);

    // Camera forward on XZ plane gives us the rotation to align "up = forward".
    float fcx = cam.fwd.x, fcz = cam.fwd.z;
    float flen = std::sqrt(fcx*fcx + fcz*fcz);
    if (flen < 1e-3f) {
        dl->AddCircleFilled(c, 3.f, IM_COL32(220, 220, 220, 255), 12);
        return;
    }
    fcx /= flen; fcz /= flen;
    float range = (float)g_cfg.radar_range;
    if (range < 1.f) range = 1.f;

    // Camera FOV cone — triangle pointing up (forward direction).
    {
        const float fov_deg = 60.f;  // cam.fov isn't exposed per-frame; use 60° VFOV ≈ Rob Run default
        float half = fov_deg * 0.5f * 0.01745329f;
        ImVec2 tip = c;
        ImVec2 l(c.x - R * std::sin(half), c.y - R * std::cos(half));
        ImVec2 r(c.x + R * std::sin(half), c.y - R * std::cos(half));
        dl->AddTriangleFilled(tip, l, r, IM_COL32(96, 165, 250, 36));
    }

    // Local marker on top of cone origin.
    dl->AddCircleFilled(c, 3.5f, IM_COL32(220, 220, 220, 255), 12);

    for (const auto& p : players) {
        if (!p.valid || p.dead || p.local) continue;
        if (p.is_vehicle) continue;
        // Death bags: only draw when the user has them enabled; otherwise skip
        // all is_loot entries (they're not enemies).
        bool is_bag = (p.is_loot == 5);
        if (p.is_loot && !is_bag) continue;
        if (is_bag && !g_cfg.show_dropped_loot) continue;
        float dx = p.pos.x - cam.pos.x;
        float dz = p.pos.z - cam.pos.z;
        float rx =  dx * fcz - dz * fcx;
        float ry =  dx * fcx + dz * fcz;
        float dist = std::sqrt(rx*rx + ry*ry);
        if (dist > range) continue;
        float nx =  rx / range;
        float ny = -ry / range;
        ImVec2 dot(c.x + nx * R, c.y + ny * R);

        // Dot color: amber for death bags; else per-relationship enemy color.
        ImU32 col_;
        if (is_bag) {
            col_ = IM_COL32(255, 185, 70, 255);
        } else {
            col_ = IM_COL32(255, 70, 70, 255);
            if (p.relationships & 2u) col_ = IM_COL32( 90, 170, 255, 255);
            else if (p.relationships & 1u) col_ = IM_COL32( 80, 220, 120, 255);
        }

        dl->AddCircleFilled(dot, 3.f, col_, 10);
        dl->AddCircle(dot, 3.5f, IM_COL32(0,0,0,220), 10, 1.f);
    }
}

void draw_crosshair() {
    if (!g_cfg.crosshair) return;
    float sw = (float)overlay::g_ov.w;
    float sh = (float)overlay::g_ov.h;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    ImU32 c   = col(g_cfg.crosshair_col);
    ImU32 ol  = IM_COL32(0, 0, 0, 220);
    float cx  = sw * 0.5f, cy = sh * 0.5f;
    float sz  = (float)g_cfg.crosshair_size;
    if (sz < 2.f)  sz = 2.f;
    if (sz > 40.f) sz = 40.f;
    float gap = sz * 0.25f;

    switch (g_cfg.crosshair_style) {
        case 0: {   // Dot
            float r = sz * 0.22f;
            if (r < 1.5f) r = 1.5f;
            dl->AddCircleFilled(ImVec2(cx, cy), r + 0.8f, ol, 16);
            dl->AddCircleFilled(ImVec2(cx, cy), r,        c,  16);
            break;
        }
        case 1: {   // Cross (4 lines + gap)
            dl->AddLine(ImVec2(cx - sz, cy), ImVec2(cx - gap, cy), ol, 2.f);
            dl->AddLine(ImVec2(cx + gap, cy), ImVec2(cx + sz,  cy), ol, 2.f);
            dl->AddLine(ImVec2(cx, cy - sz), ImVec2(cx, cy - gap), ol, 2.f);
            dl->AddLine(ImVec2(cx, cy + gap), ImVec2(cx, cy + sz),  ol, 2.f);
            dl->AddLine(ImVec2(cx - sz, cy), ImVec2(cx - gap, cy), c, 1.f);
            dl->AddLine(ImVec2(cx + gap, cy), ImVec2(cx + sz,  cy), c, 1.f);
            dl->AddLine(ImVec2(cx, cy - sz), ImVec2(cx, cy - gap), c, 1.f);
            dl->AddLine(ImVec2(cx, cy + gap), ImVec2(cx, cy + sz),  c, 1.f);
            break;
        }
        case 2: {   // Cross + dot
            dl->AddLine(ImVec2(cx - sz, cy), ImVec2(cx + sz, cy), ol, 2.f);
            dl->AddLine(ImVec2(cx, cy - sz), ImVec2(cx, cy + sz), ol, 2.f);
            dl->AddLine(ImVec2(cx - sz, cy), ImVec2(cx + sz, cy), c, 1.f);
            dl->AddLine(ImVec2(cx, cy - sz), ImVec2(cx, cy + sz), c, 1.f);
            dl->AddCircleFilled(ImVec2(cx, cy), 2.0f, ol, 10);
            dl->AddCircleFilled(ImVec2(cx, cy), 1.3f, c,  10);
            break;
        }
        case 3: {   // T-cross (top missing, bottom + left + right)
            dl->AddLine(ImVec2(cx - sz, cy), ImVec2(cx - gap, cy), ol, 2.f);
            dl->AddLine(ImVec2(cx + gap, cy), ImVec2(cx + sz,  cy), ol, 2.f);
            dl->AddLine(ImVec2(cx, cy + gap), ImVec2(cx, cy + sz),  ol, 2.f);
            dl->AddLine(ImVec2(cx - sz, cy), ImVec2(cx - gap, cy), c, 1.f);
            dl->AddLine(ImVec2(cx + gap, cy), ImVec2(cx + sz,  cy), c, 1.f);
            dl->AddLine(ImVec2(cx, cy + gap), ImVec2(cx, cy + sz),  c, 1.f);
            break;
        }
        case 4: {   // Circle outline
            dl->AddCircle(ImVec2(cx, cy), sz, ol, 32, 2.5f);
            dl->AddCircle(ImVec2(cx, cy), sz, c,  32, 1.5f);
            break;
        }
    }
}

// Welcome card — lives bottom-left for ~4s after launch, then fades out.
// When the user first opens the menu, switches to "good luck!" and fades.
void draw_welcome() {
    static DWORD s_start = GetTickCount();
    static bool  s_menu_ever_opened = false;
    static DWORD s_menu_open_at = 0;

    if (overlay::g_ov.show_menu && !s_menu_ever_opened) {
        s_menu_ever_opened = true;
        s_menu_open_at = GetTickCount();
    }

    DWORD now = GetTickCount();
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    float sh = (float)overlay::g_ov.h;

    // Phase 1: welcome card, 4000 ms total, fades in 500 / stay 2500 / out 1000.
    if (!s_menu_ever_opened) {
        DWORD age = now - s_start;
        if (age > 4000) return;
        float alpha = 1.f;
        if (age < 500)  alpha = age / 500.f;
        else if (age > 3000) alpha = 1.f - (age - 3000) / 1000.f;
        if (alpha < 0.f) alpha = 0.f;
        ImU32 ia = (ImU32)(alpha * 255.f);

        float x = 16.f, y = sh - 72.f;
        float w = 290.f, h = 56.f;
        dl->AddRectFilled(ImVec2(x, y), ImVec2(x + w, y + h),
                          IM_COL32(13, 15, 22, (int)(ia * 0.88f)), 10.f);
        dl->AddRect(ImVec2(x, y), ImVec2(x + w, y + h),
                    IM_COL32(94, 185, 255, (int)(ia * 0.75f)), 10.f, 0, 1.4f);

        ImU32 title = IM_COL32(94, 185, 255, ia);
        ImU32 sub   = IM_COL32(220, 224, 232, (ImU32)(ia * 0.85f));
        text_outlined(dl, ImVec2(x + 14, y + 8),  title, "sng rob run  ready");
        text_outlined(dl, ImVec2(x + 14, y + 30), sub,   "INSERT  -  open the menu");
        return;
    }

    // Phase 2: "good luck!" when they first open the menu — show for 1500 ms,
    // fade out another 700, total 2200 ms from the open timestamp.
    DWORD age = now - s_menu_open_at;
    if (age > 2200) return;
    float alpha = 1.f;
    if (age < 300)  alpha = age / 300.f;
    else if (age > 1500) alpha = 1.f - (age - 1500) / 700.f;
    if (alpha < 0.f) alpha = 0.f;
    ImU32 ia = (ImU32)(alpha * 255.f);
    const char* msg = "good luck";
    ImVec2 sz = ImGui::CalcTextSize(msg);
    float scale = 1.6f;
    ImVec2 pos(16.f, sh - 40.f - sz.y * scale);
    dl->AddText(ImGui::GetFont(), ImGui::GetFontSize() * scale,
                ImVec2(pos.x + 1, pos.y + 1), IM_COL32(0,0,0, (int)(ia * 0.85f)), msg);
    dl->AddText(ImGui::GetFont(), ImGui::GetFontSize() * scale,
                pos, IM_COL32(94, 185, 255, ia), msg);
}

/* Session-revoke banner — big red strip across top-center for 3s before the
 * heartbeat thread calls ExitProcess. Replaces the old MessageBoxW popup. */
extern "C" { extern char g_sng_revoke_reason[128]; extern volatile long g_sng_revoke_until_tick; }
void draw_revoke_banner() {
    DWORD until = (DWORD)g_sng_revoke_until_tick;
    DWORD now = GetTickCount();
    if (!until || (int)(until - now) <= 0) return;
    const char* reason = g_sng_revoke_reason[0] ? g_sng_revoke_reason : "unknown";
    char line[192];
    std::snprintf(line, sizeof line, "SESSION REVOKED — %s  (unloading…)", reason);
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    float sw = (float)overlay::g_ov.w;
    float scale = 1.3f;
    ImVec2 ts = ImGui::CalcTextSize(line);
    float pad_x = 20.f, pad_y = 10.f;
    ImVec2 bg_tl(sw * 0.5f - ts.x * scale * 0.5f - pad_x, 24.f);
    ImVec2 bg_br(bg_tl.x + ts.x * scale + pad_x * 2, bg_tl.y + ts.y * scale + pad_y * 2);
    dl->AddRectFilled(bg_tl, bg_br, IM_COL32(180, 20, 30, 240), 8.f);
    dl->AddRect(bg_tl, bg_br, IM_COL32(255, 80, 90, 255), 8.f, 0, 2.f);
    dl->AddText(ImGui::GetFont(), ImGui::GetFontSize() * scale,
                ImVec2(bg_tl.x + pad_x, bg_tl.y + pad_y),
                IM_COL32(255, 255, 255, 255), line);
}

void draw_watermark() {
    if (!g_cfg.watermark_enable) return;
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    const char* txt = g_cfg.watermark_dvd ? g_cfg.watermark_discord : "sng rob run";
    ImVec2 sz = ImGui::CalcTextSize(txt);
    float sw = (float)overlay::g_ov.w;
    float sh = (float)overlay::g_ov.h;
    float x, y;

    if (g_cfg.watermark_dvd) {
        // Classic DVD-logo bounce. State lives in static floats; reinit when
        // the screen resizes below the text footprint (loader switch, etc.).
        // Speed ≈ 120 px/sec on 1080p → readable but not distracting.
        static float px = -1.f, py = -1.f;
        static float vx = 120.f, vy =  85.f;
        static ULONGLONG last_tick = 0;
        static float last_w = 0.f, last_h = 0.f;
        ULONGLONG now = GetTickCount64();
        float dt = last_tick ? (float)(now - last_tick) / 1000.f : 0.016f;
        last_tick = now;
        if (dt > 0.1f) dt = 0.1f; // suppress huge frame drops from launching a skip

        if (px < 0 || last_w != sw || last_h != sh) {
            px = 120.f; py = 120.f;
            last_w = sw; last_h = sh;
        }
        px += vx * dt;
        py += vy * dt;
        float max_x = sw - sz.x - 4.f;
        float max_y = sh - sz.y - 4.f;
        if (px <= 4.f)   { px = 4.f;   vx = -vx; }
        if (py <= 4.f)   { py = 4.f;   vy = -vy; }
        if (px >= max_x) { px = max_x; vx = -vx; }
        if (py >= max_y) { py = max_y; vy = -vy; }
        x = px; y = py;
    } else {
        switch (g_cfg.watermark_pos) {
            case 1: x = sw - sz.x - 10.f; y = 6.f;              break; // top-right
            case 2: x = 8.f;              y = sh - sz.y - 8.f;  break; // bottom-left
            case 3: x = sw - sz.x - 10.f; y = sh - sz.y - 8.f;  break; // bottom-right
            default: x = 8.f; y = 6.f; break;                         // top-left
        }
    }
    text_outlined(dl, ImVec2(x, y), IM_COL32(255, 255, 255, 220), txt);
}

} // namespace esp

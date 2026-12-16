/* sng: stubs for verg symbols defined in UI modules we skip (font, watermark,
   dx9-*, cfg-io, item-icon). Lets his gui/ tree link while we keep our own
   overlay + fonts + cfg. All weak-ish — if a real symbol gets compiled in later,
   remove the stub. */

#include <atomic>
#include <cstring>
#include <imgui/imgui.h>
#include <d3d9.h>

/* --- Fonts: his modules reference these globals. Point at ImGui default. --- */
ImFont* g_font_ui    = nullptr;   /* ImGui picks default when null */
ImFont* g_font_esp   = nullptr;
ImFont* g_font_geist = nullptr;
ImFont* g_font_icons = nullptr;
ImFont* g_font_loot  = nullptr;

/* --- dx9 device: we don't have one. His item-icon/watermark read it; both skipped. --- */
IDirect3DDevice9Ex* g_dx9 = nullptr;

/* --- Watermark anchor: his keybinds_bar wants screen pos of watermark. Place cleanly below top-right watermark. --- */
/* sng: watermark_right_anchor() provided by gui/watermark/watermark.cpp now
   that it's compiled. Stub removed to avoid LNK2005 duplicate. */

/* --- His cfg structs (cfg-io skipped). EXACT layout from his cfg_io.h so
       menu writes land on the fields his aim_tab/esp_players read. --- */
#include "cfg-io/cfg_io.h"
#include "esp-cache/esp_cache.h"
#include "flag-read/flag_read.h"
#include "../config.hpp"
#include "../overlay.hpp"
#include "../image.hpp"
#include <d3d11.h>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <string>
#include <unordered_map>

extern "C" {
#include "../rrtool/rr_game.h"
int weapon_lookup(const char* raw_id, const char** name_out, const char** kind_out, int* tier_out);
int weapon_icon_basename(const char* raw_id, char* out, int out_sz);
}

extern void verg_bridge_reseed();

cfg_aim g_cfg_sa{};
cfg_aim g_cfg_ab{};
cfg_tb  g_cfg_tb{};
cfg_esp g_cfg_esp{};
cfg_hud g_cfg_hud{};

/* Config revision counter — his cfg-saving modules watch this. */
std::atomic<int> g_cfg_rev{0};

/* cfg_io: wired to our Config named-profile storage (list/save/load/delete). */
int cfg_io(int op, const char* name, char* buf, int cap)
{
    if (op == 0) {
        if (!buf || cap <= 0) return 0;
        buf[0] = 0;
        char names[24][32]{};
        int n = Config::list_profiles(names, 24);
        int pos = 0;
        for (int i = 0; i < n; ++i) {
            int len = (int)std::strlen(names[i]);
            if (pos + len + 2 >= cap) break;
            std::memcpy(buf + pos, names[i], (size_t)len);
            pos += len;
            buf[pos++] = '\n';
            buf[pos] = 0;
        }
        return n;
    }
    if (op == 1 && name && name[0]) {
        esp_friend_to_csv(g_cfg.aim_allies, (int)sizeof(g_cfg.aim_allies));
        Config::save_as(name);
        return 1;
    }
    if (op == 2 && name && name[0]) {
        if (!Config::load_from(name)) return 0;
        verg_bridge_reseed();
        return 1;
    }
    if (op == 3 && name && name[0]) {
        return Config::delete_profile(name) ? 1 : 0;
    }
    return 0;
}

/* --- flag-draw skipped: his preview.cpp references it for drag-ghost. No-op. --- */
/* flag_draw is now the real owner implementation (no-op stub removed). */

/* --- item-icon: wired to our DX11 assets\guns\*.png / *.webp weapon icons! --- */
struct sng_gun_srv_entry {
    ID3D11ShaderResourceView* srv = nullptr;
    int w = 0;
    int h = 0;
};
static std::unordered_map<std::string, sng_gun_srv_entry> g_sng_gun_srv_cache;

static std::wstring sng_exe_rel_w(const wchar_t* rel)
{
    wchar_t buf[MAX_PATH]{};
    DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    std::wstring dir = (n > 0 && n < MAX_PATH) ? std::wstring(buf, n) : L".\\";
    size_t slash = dir.find_last_of(L"\\/");
    if (slash != std::wstring::npos) dir.resize(slash + 1);
    else dir = L".\\";
    return dir + rel;
}

static sng_gun_srv_entry sng_load_srv_with_dims(const std::wstring& path)
{
    sng_gun_srv_entry out{};
    if (!overlay::g_ov.dev) return out;
    out.srv = load_image_srv(overlay::g_ov.dev, path.c_str());
    if (out.srv) {
        ID3D11Resource* res = nullptr;
        out.srv->GetResource(&res);
        if (res) {
            ID3D11Texture2D* tex2d = nullptr;
            if (SUCCEEDED(res->QueryInterface(__uuidof(ID3D11Texture2D), (void**)&tex2d)) && tex2d) {
                D3D11_TEXTURE2D_DESC td{};
                tex2d->GetDesc(&td);
                out.w = (int)td.Width;
                out.h = (int)td.Height;
                tex2d->Release();
            }
            res->Release();
        }
        if (out.w <= 0) out.w = 64;
        if (out.h <= 0) out.h = 28;
    }
    return out;
}

void* item_icon(const char* id, int* w, int* h)
{
    if (w) *w = 0;
    if (h) *h = 0;
    if (!id || !id[0] || !overlay::g_ov.dev) return nullptr;

    auto it = g_sng_gun_srv_cache.find(id);
    if (it != g_sng_gun_srv_cache.end()) {
        if (w) *w = it->second.w;
        if (h) *h = it->second.h;
        return (void*)it->second.srv;
    }

    char base[32]{};
    if (!weapon_icon_basename(id, base, sizeof(base)) || !base[0]) {
        std::snprintf(base, sizeof(base), "%s", id);
        if (_stricmp(base, "dp9") == 0) std::snprintf(base, sizeof(base), "dp9_m1");
        else if (_stricmp(base, "jp7") == 0) std::snprintf(base, sizeof(base), "jp7_m1");
    }

    wchar_t rel_png[128]{}, rel_webp[128]{};
    _snwprintf_s(rel_png, _TRUNCATE, L"assets\\guns\\%hs.png", base);
    _snwprintf_s(rel_webp, _TRUNCATE, L"assets\\guns\\%hs.webp", base);

    sng_gun_srv_entry e = sng_load_srv_with_dims(sng_exe_rel_w(rel_png));
    if (!e.srv) e = sng_load_srv_with_dims(sng_exe_rel_w(rel_webp));

    /* Scale down large gun icon dimensions for verg's preview/UI layout (~54px wide) */
    if (e.srv && e.w > 64) {
        float sc = 56.f / (float)e.w;
        e.w = 56;
        e.h = (int)((float)e.h * sc + 0.5f);
        if (e.h < 14) e.h = 14;
    }

    g_sng_gun_srv_cache[id] = e;
    if (w) *w = e.w;
    if (h) *h = e.h;
    return (void*)e.srv;
}

extern "C" void* sng_preview_char_srv(int* w, int* h)
{
    static bool s_tried = false;
    static sng_gun_srv_entry s_char{};
    if (!s_tried && overlay::g_ov.dev) {
        s_tried = true;
        s_char = sng_load_srv_with_dims(sng_exe_rel_w(L"assets\\smark.png"));
        if (!s_char.srv)
            s_char = sng_load_srv_with_dims(sng_exe_rel_w(L"assets\\skins\\m\\outfit\\body_2_type_1_paint_1.png"));
    }
    if (w) *w = s_char.w;
    if (h) *h = s_char.h;
    return (void*)s_char.srv;
}

/* --- Additional font globals his preview.cpp references. --- */
ImFont* g_font_flag = nullptr;

/* --- Bridges from his gui into our g_cfg. His menu pushes our feature toggles
       via these; our reader thread reads g_cfg as usual. --- */
extern "C" void sng_set_fast_loot(int on, int mode)
{
    g_cfg.fast_loot = on != 0;
    if (mode >= 0 && mode <= 2) g_cfg.fast_loot_mode = mode;
}
extern "C" void sng_set_anti_flash(int on)        { g_cfg.anti_flash = on != 0; }
extern "C" void sng_set_hide_crosshair(int on)    { g_cfg.hide_default_crosshair = on != 0; }

extern "C" int sng_get_fast_loot(int* mode_out)
{
    if (mode_out) *mode_out = g_cfg.fast_loot_mode;
    return g_cfg.fast_loot ? 1 : 0;
}
extern "C" int sng_get_anti_flash(void)     { return g_cfg.anti_flash ? 1 : 0; }
extern "C" int sng_get_hide_crosshair(void) { return g_cfg.hide_default_crosshair ? 1 : 0; }

/* sng: ESP max distance (metres). Caps the per-player draw loop. Default 300. */
extern "C" int  sng_get_esp_max_dist(void)      { return (int)g_cfg.esp_max_dist; }
extern "C" void sng_set_esp_max_dist(int metres) {
    if (metres < 10)   metres = 10;
    if (metres > 1000) metres = 1000;
    g_cfg.esp_max_dist = (float)metres;
}

static std::atomic<int> g_sng_auto_loot_last_cnt{0};
static std::atomic<ULONGLONG> g_sng_auto_loot_last_ms{0};

extern "C" void sng_set_auto_loot(int on, int key, unsigned mask)
{
    g_cfg.auto_loot_enable = on != 0;
    g_cfg.auto_loot_key = key;
    g_cfg.auto_loot_rarity_mask = mask;
}
extern "C" int sng_get_auto_loot(int* key_out, unsigned* mask_out)
{
    if (key_out)  *key_out  = g_cfg.auto_loot_key;
    if (mask_out) *mask_out = g_cfg.auto_loot_rarity_mask;
    return g_cfg.auto_loot_enable ? 1 : 0;
}
extern "C" void sng_set_auto_loot_last_count(int cnt)
{
    g_sng_auto_loot_last_cnt.store(cnt, std::memory_order_relaxed);
    g_sng_auto_loot_last_ms.store(GetTickCount64(), std::memory_order_relaxed);
}
extern "C" int sng_get_auto_loot_last_count(void)
{
    return g_sng_auto_loot_last_cnt.load(std::memory_order_relaxed);
}
extern "C" int sng_get_auto_loot_last_info(int* age_ms_out)
{
    ULONGLONG ts = g_sng_auto_loot_last_ms.load(std::memory_order_relaxed);
    int age = -1;
    if (ts > 0) {
        ULONGLONG now = GetTickCount64();
        ULONGLONG diff = (now >= ts) ? (now - ts) : 0;
        age = (diff > 600000ULL) ? 600000 : (int)diff;
    }
    if (age_ms_out) *age_ms_out = age;
    return g_sng_auto_loot_last_cnt.load(std::memory_order_relaxed);
}

extern "C" void sng_sync_friends_to_cfg(void)
{
    esp_friend_to_csv(g_cfg.aim_allies, (int)sizeof(g_cfg.aim_allies));
    g_cfg.save();
}

/* Merge our RR_PLAYER roster (from rr_game.c) into verg's esp_frame for the
   Player List / Friends UI so friends can be picked even when esp_cache hasn't
   populated all players yet. */
int sng_merge_rr_players(esp_frame& pfr)
{
    static RR_PLAYER* s_rr = nullptr;
    if (!s_rr) s_rr = (RR_PLAYER*)std::malloc(sizeof(RR_PLAYER) * RR_MAX_PLAYERS);
    if (!s_rr) return pfr.n;

    RR_CAMERA cam{};
    int n = game_snapshot(s_rr, RR_MAX_PLAYERS, &cam);
    if (n <= 0) return pfr.n;

    if (pfr.n == 0 && cam.valid) {
        pfr.cam[0] = cam.pos.x;
        pfr.cam[1] = cam.pos.y;
        pfr.cam[2] = cam.pos.z;
    }

    for (int i = 0; i < n && pfr.n < 48; ++i) {
        const RR_PLAYER& p = s_rr[i];
        if (!p.valid || p.dead || p.local || p.is_loot || p.is_vehicle)
            continue;
        if (p.id <= 0 && !p.name[0])
            continue;

        bool dup = false;
        for (int j = 0; j < pfr.n; ++j) {
            if ((p.id > 0 && pfr.e[j].id == p.id) ||
                (p.name[0] && pfr.e[j].name[0] && _stricmp(pfr.e[j].name, p.name) == 0)) {
                dup = true;
                break;
            }
        }
        if (dup) continue;

        esp_ent& dst = pfr.e[pfr.n++];
        std::memset(&dst, 0, sizeof(dst));
        dst.id = p.id;
        dst.fx = p.pos.x; dst.fy = p.pos.y; dst.fz = p.pos.z;
        dst.hx = p.head.x; dst.hy = p.head.y; dst.hz = p.head.z;
        if (p.name[0]) std::snprintf(dst.name, sizeof(dst.name), "%s", p.name);
        if (p.weapon[0]) std::snprintf(dst.item, sizeof(dst.item), "%s", p.weapon);
        if (p.role[0]) {
            if (_stricmp(p.role, "Cop") == 0) dst.role = 1;
            else if (_stricmp(p.role, "Robber") == 0) dst.role = 2;
            else dst.role = 0;
        }
        if (p.knocked) dst.flags |= fl_knocked;
        if (p.inveh)   dst.flags |= fl_vehicle;
        dst.mate = (p.relationships & RR_REL_CLAN) ? 1 : 0;
    }
    return pfr.n;
}

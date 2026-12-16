/* verg_bridge.cpp — glue between OUR g_cfg (persisted via config.cpp) and
 * VERG's g_cfg_sa/ab/esp/tb/hud structs that his menu reads+writes. Called
 * every reader tick from main.cpp.
 *
 * Direction of truth:
 * - On first call, we SEED his structs from our g_cfg (so saved profiles reload)
 * - Every subsequent call, we PULL BACK from his structs into our g_cfg (so save
 *   on exit captures user edits)
 * - Non-cfg runtime state (pid, hwnd, screen size, game_base, battle_model) is
 *   written directly to his atomic globals since his cfg struct doesn't cover them
 *
 * His aim_tab.cpp publishes g_cfg_sa/ab → g_aim_* atomics itself — we don't
 * double-write to those from here. */

#include "config.hpp"
#include "overlay.hpp"
#include "cfg-io/cfg_io.h"
#include "esp-cache/esp_cache.h"
#include "esp-snap-get/esp_snap_get.h"
#include "cam-mod/cam_mod.h"
#include "gui/state/state.h"
#include "offsets-load/offsets_load.h"
#include <atomic>
#include <Windows.h>

/* Runtime-state atomics (not in his cfg structs). */
extern std::atomic<unsigned long>      g_esp_pid;
extern std::atomic<int>                g_esp_w;
extern std::atomic<int>                g_esp_h;
extern std::atomic<unsigned long long> g_game_hwnd;
extern std::atomic<std::uintptr_t>     g_ga;
extern std::atomic<std::uintptr_t>     g_battle;
extern std::atomic<std::uintptr_t>     g_updater;

extern "C" {
    #include "rrtool/rr_game.h"
    #include "rrtool/rr_skin.h"
    int rr_module(const char* name, unsigned long long* base_out, unsigned int* size_out);
    uint64_t game_battle_model_addr(void);
    void game_set_views_updater_hint(uint64_t beu);
    int rr_read(uint64_t addr, void* dst, size_t size);
    extern unsigned long g_rr_pid;
}

/* ---- Seed his cfg from ours (first boot or profile load). ---- */
static void seed_from_ours()
{
    /* Silent aim */
    g_cfg_sa.on         = g_cfg.aim_silent_enable ? 1 : 0;
    g_cfg_sa.key        = g_cfg.aim_silent_key;
    g_cfg_sa.bone       = (g_cfg.aim_silent_bone >= 0 && g_cfg.aim_silent_bone <= 3) ? g_cfg.aim_silent_bone : 2;
    g_cfg_sa.bone_mode  = 0;
    g_cfg_sa.pool       = 15;
    g_cfg_sa.who        = 7;
    g_cfg_sa.rand_bone  = (g_cfg.aim_silent_bone == 4) ? 1 : 0;
    g_cfg_sa.rand_us    = g_cfg.aim_silent_rand_ms > 0 ? g_cfg.aim_silent_rand_ms * 1000 : 200000;
    g_cfg_sa.hit_on     = 1;
    g_cfg_sa.hit_pct    = g_cfg.aim_silent_hit_pct > 0 ? g_cfg.aim_silent_hit_pct : 10;
    g_cfg_sa.fov_r      = g_cfg.aim_silent_fov > 0 ? g_cfg.aim_silent_fov : 50;
    g_cfg_sa.fov_on     = 0;
    g_cfg_sa.fov_style  = 1;
    g_cfg_sa.fov_col    = 0xFFFFFFFFu;
    g_cfg_sa.tracer     = 0;
    g_cfg_sa.tracer_col = 0xFFFFFFFFu;
    g_cfg_sa.smooth     = 150;
    g_cfg_sa.speed      = 500;
    g_cfg_sa.pred_x     = g_cfg.aim_prediction ? 1 : 0;
    g_cfg_sa.pred_y     = 1;
    g_cfg_sa.dist       = (int)g_cfg.aim_max_dist;
    g_cfg_sa.skip_team  = 1;
    g_cfg_sa.recoil     = g_cfg.rcs_enable ? 1 : 0;
    g_cfg_sa.spread     = 0;

    /* Aimbot */
    g_cfg_ab.on         = g_cfg.aim_enable ? 1 : 0;
    g_cfg_ab.key        = g_cfg.aim_key;
    g_cfg_ab.bone       = (g_cfg.aim_bone >= 0 && g_cfg.aim_bone <= 3) ? g_cfg.aim_bone : 0;
    g_cfg_ab.bone_mode  = 0;
    g_cfg_ab.pool       = 15;
    g_cfg_ab.who        = 7;
    g_cfg_ab.fov_r      = (int)g_cfg.aim_fov;
    g_cfg_ab.fov_on     = g_cfg.aim_draw_fov ? 1 : 0;
    g_cfg_ab.fov_style  = 1;
    g_cfg_ab.fov_col    = 0xFFFFFFFFu;
    g_cfg_ab.tracer     = 0;
    g_cfg_ab.tracer_col = 0xFFFFFFFFu;
    g_cfg_ab.hit_on     = g_cfg.aim_legit_mode ? 1 : 0;
    g_cfg_ab.hit_pct    = g_cfg.aim_headshot_pct;
    g_cfg_ab.smooth     = (int)(g_cfg.aim_smooth * 100.f + 0.5f);
    if (g_cfg_ab.smooth < 100) g_cfg_ab.smooth = 150;
    g_cfg_ab.speed      = 500;
    g_cfg_ab.dist       = (int)g_cfg.aim_max_dist;
    g_cfg_ab.skip_team  = 1;
    /* sng: pred_x/pred_y now gated on user's aim_prediction cfg. Hard-coding
       to 1 made the aimbot add 70ms world-space lead for strafing targets even
       when the user disabled prediction — caused "shoots next to walking enemy"
       in-game. Default: OFF (safer for melee/close-range). */
    g_cfg_ab.pred       = g_cfg.aim_prediction ? 1 : 0;
    g_cfg_ab.pred_x     = g_cfg.aim_prediction ? 1 : 0;
    g_cfg_ab.pred_y     = g_cfg.aim_prediction ? 1 : 0;
    g_cfg_ab.sticky     = 1;
    g_cfg_ab.recoil     = g_cfg.rcs_enable ? 1 : 0;
    g_cfg_ab.spread     = 0;

    /* ESP (populate full color/faction defaults so esp_players doesn't pull zero alpha) */
    g_cfg_esp.box            = g_cfg.esp_enable ? 1 : 0;
    g_cfg_esp.fill           = g_cfg.esp_filled ? 1 : 0;
    g_cfg_esp.skel           = g_cfg.esp_skeleton ? 1 : 0;
    g_cfg_esp.name           = g_cfg.esp_name ? 1 : 0;
    g_cfg_esp.dist           = g_cfg.esp_dist ? 1 : 0;
    g_cfg_esp.head           = g_cfg.esp_head_dot ? 1 : 0;
    g_cfg_esp.item           = g_cfg.esp_weapon ? 1 : 0;
    g_cfg_esp.item_mode      = (g_cfg.esp_weapon_display == 0) ? 2 : (g_cfg.esp_weapon_display == 1 ? 1 : 3);
    g_cfg_esp.box_col        = 0xFFFFFFFFu;
    g_cfg_esp.fill_col       = 0x59FFFFFFu;
    g_cfg_esp.skel_col       = 0xFFFFFFFFu;
    g_cfg_esp.head_col       = 0xFFFFFFFFu;
    g_cfg_esp.name_col       = 0xFFFFFFFFu;
    g_cfg_esp.dist_col       = 0xFFFFFFFFu;
    g_cfg_esp.item_col       = 0xFFFFFFFFu;
    g_cfg_esp.flag_col       = 0xFFFFFFFFu;
    g_cfg_esp.flag_mask      = (1u << 11) - 1u;
    g_cfg_esp.fac_on[0]      = 1; g_cfg_esp.fac_on[1] = 1; g_cfg_esp.fac_on[2] = 1;
    g_cfg_esp.fac_box[0]     = 0xFFFF8C40u;
    g_cfg_esp.fac_box[1]     = 0xFF1E96FFu;
    g_cfg_esp.fac_box[2]     = 0xFFFFFFFFu;
    g_cfg_esp.fac_name[0]    = 0xFFFF8C40u;
    g_cfg_esp.fac_name[1]    = 0xFF1E96FFu;
    g_cfg_esp.fac_name[2]    = 0xFFFFFFFFu;
    g_cfg_esp.fac_el[0]      = 63u; g_cfg_esp.fac_el[1] = 63u; g_cfg_esp.fac_el[2] = 63u;
    g_cfg_esp.friend_on      = 1;
    g_cfg_esp.friend_mode    = 0;
    g_cfg_esp.friend_col     = 0xFF6EFF48u;
    g_cfg_esp.chams          = g_cfg.esp_cham ? 1 : 0;
    g_cfg_esp.cham_wall      = 0;
    g_cfg_esp.cham_col       = 0xFF0000FFu;
    g_cfg_esp.cham_wall_col  = 0xFFFFA000u;

    /* Triggerbot — disabled permanently per project rules. */
    g_cfg_tb.on = 0;

    /* HUD */
    g_cfg_hud.menu_key = g_cfg.menu_key;
    g_cfg_hud.theme    = 0;
    g_menu_key         = g_cfg.menu_key;
    g_kb_on            = g_cfg.keybinds_hud ? 1 : 0;

    /* Camera (FOV + FreeCam + Open-Map ESP) */
    g_fov_on.store(g_cfg.fov_enable ? 1 : 0);
    g_fov_key.store(g_cfg.fov_key);
    g_fov_mode.store(g_cfg.fov_mode);
    g_fov_val.store((g_cfg.view_fov >= 40 && g_cfg.view_fov <= 140) ? g_cfg.view_fov : 90);
    g_fc_on.store(g_cfg.freecam_enable ? 1 : 0);
    g_fc_key.store(g_cfg.freecam_key);
    g_fc_mode.store(g_cfg.freecam_mode);
    g_fc_speed.store(g_cfg.freecam_speed >= 1.f ? g_cfg.freecam_speed : 12.f);
    g_map_esp_on.store(g_cfg.map_esp_enable ? 1 : 0);

    /* Load persisted friends from g_cfg.aim_allies into verg's friend table. */
    esp_friend_sync_from_csv(g_cfg.aim_allies);

    /* Notify aim_tab / esp_players / screen_page to pull the seeded values. */
    g_cfg_rev.fetch_add(1);
}

void verg_bridge_reseed()
{
    seed_from_ours();
}

/* ---- Pull back his cfg into ours (so saves persist user's menu edits). ---- */
static void pull_to_ours()
{
    /* Silent aim */
    g_cfg.aim_silent_enable  = g_cfg_sa.on != 0;
    g_cfg.aim_silent_key     = g_cfg_sa.key;
    g_cfg.aim_silent_bone    = g_cfg_sa.rand_bone ? 4 : g_cfg_sa.bone;
    g_cfg.aim_silent_hit_pct = g_cfg_sa.hit_pct;
    g_cfg.aim_silent_rand_ms = g_cfg_sa.rand_us / 1000;
    g_cfg.aim_silent_fov     = g_cfg_sa.fov_r;

    /* Aimbot */
    g_cfg.aim_enable       = g_cfg_ab.on != 0;
    g_cfg.aim_key          = g_cfg_ab.key;
    g_cfg.aim_bone         = g_cfg_ab.bone;
    g_cfg.aim_fov          = (float)g_cfg_ab.fov_r;
    g_cfg.aim_draw_fov     = g_cfg_ab.fov_on != 0;
    g_cfg.aim_legit_mode   = g_cfg_ab.hit_on != 0;
    g_cfg.aim_headshot_pct = g_cfg_ab.hit_pct;
    g_cfg.aim_smooth       = (float)g_cfg_ab.smooth / 100.f;
    g_cfg.aim_max_dist     = (float)g_cfg_ab.dist;
    g_cfg.aim_prediction   = g_cfg_ab.pred != 0;
    g_cfg.rcs_enable       = g_cfg_ab.recoil != 0;

    /* ESP */
    g_cfg.esp_enable   = g_cfg_esp.box != 0;
    g_cfg.esp_filled   = g_cfg_esp.fill != 0;
    g_cfg.esp_skeleton = g_cfg_esp.skel != 0;
    g_cfg.esp_name     = g_cfg_esp.name != 0;
    g_cfg.esp_dist     = g_cfg_esp.dist != 0;
    g_cfg.esp_head_dot = g_cfg_esp.head != 0;
    g_cfg.esp_weapon   = (g_cfg_esp.item != 0) && ((g_cfg_esp.item_mode & 3) != 0);
    {
        int im = g_cfg_esp.item_mode & 3;
        if (im == 1)      g_cfg.esp_weapon_display = 1; /* icon only */
        else if (im == 2) g_cfg.esp_weapon_display = 0; /* name only */
        else if (im == 3) g_cfg.esp_weapon_display = 2; /* both icon + name */
    }
    g_cfg.esp_cham     = g_cfg_esp.chams != 0;

    /* HUD */
    g_cfg_hud.menu_key = g_menu_key;
    g_cfg.menu_key     = g_menu_key;
    g_cfg.keybinds_hud = g_kb_on != 0;

    /* Camera (FOV + FreeCam + Open-Map ESP) */
    g_cfg.fov_enable     = g_fov_on.load() != 0;
    g_cfg.fov_key        = g_fov_key.load();
    g_cfg.fov_mode       = g_fov_mode.load();
    g_cfg.view_fov       = g_fov_val.load();
    g_cfg.freecam_enable = g_fc_on.load() != 0;
    g_cfg.freecam_key    = g_fc_key.load();
    g_cfg.freecam_mode   = g_fc_mode.load();
    g_cfg.freecam_speed  = g_fc_speed.load();
    g_cfg.map_esp_enable = g_map_esp_on.load() != 0;
}

static void push_live_loot_offsets()
{
    static ULONGLONG s_last_push = 0;
    ULONGLONG now = GetTickCount64();
    if (s_last_push != 0 && (now - s_last_push) < 2000ULL)
        return;
    s_last_push = now;

    RR_LOOT_OFFSETS lo{};
    lo.w_static_loot   = (uint32_t)off::w_static_loot;
    lo.w_random_loot   = (uint32_t)off::w_random_loot;
    lo.w_loot_nodes    = 0; /* uses default 0xB0 unless updated */
    lo.lo_taken        = (uint32_t)off::lo_taken;
    lo.slo_desc        = (uint32_t)off::slo_desc;
    lo.rlo_item        = (uint32_t)off::rlo_item;
    lo.rlo_desc        = (uint32_t)off::rlo_desc;
    lo.slod_fn         = (uint32_t)off::slod_fn;
    lo.slod_pos        = (uint32_t)off::slod_pos;
    lo.rlod_pos        = (uint32_t)off::rlod_pos;
    lo.loid_item_fn    = (uint32_t)off::loid_item_fn;
    lo.delegate_target = (uint32_t)off::delegate_target;
    lo.desc_rarity     = (uint32_t)off::desc_rarity;
    lo.ident_id        = (uint32_t)off::ident_id;
    rr_set_loot_offsets(&lo);
}

void verg_bridge_sync()
{
    /* Prime his cfg from our saved profile exactly once. After that his menu
       owns writes; we pull back to our g_cfg so saves persist. */
    static bool s_seeded = false;
    if (!s_seeded) {
        seed_from_ours();
        s_seeded = true;
    } else {
        pull_to_ours();
    }
    push_live_loot_offsets();

    /* Bind live entity IDs for friends loaded by nickname from g_cfg.aim_allies
       so aim_part/aim_write (which check esp_friend_has(e.id, nullptr)) skip them. */
    if (esp_friend_count() > 0) {
        esp_frame fr{};
        if (esp_snap_get(fr) && fr.n > 0) {
            for (int i = 0; i < fr.n; ++i) {
                const esp_ent& e = fr.e[i];
                if (e.id > 0 && e.name[0] && esp_friend_has(0, e.name) && !esp_friend_has(e.id, nullptr)) {
                    esp_friend_set(e.id, e.name, true);
                }
            }
        }
    }

    /* Runtime-state atomics — always update. */
    g_esp_pid.store(g_rr_pid);
    g_esp_w.store((int)overlay::g_ov.w);
    g_esp_h.store((int)overlay::g_ov.h);
    g_esp_max_dist.store((int)g_cfg.esp_max_dist);
    g_esp_box_type.store(1); /* corner brackets, per user request */
    g_game_hwnd.store((unsigned long long)(uintptr_t)overlay::g_ov.game);

    unsigned long long base = 0; unsigned int sz = 0;
    if (rr_module("GameAssembly.dll", &base, &sz)) g_ga.store((std::uintptr_t)base);

    uint64_t bm = game_battle_model_addr();
    if (bm) g_battle.store((std::uintptr_t)bm);

    /* Feed live GameAssembly + BattleEntitiesModel/Updater into skin changer so
     * apply never stalls waiting for rr_game's legacy scan_worker in owner mode. */
    {
        rr_skin_runtime_ctx_t sctx{};
        sctx.game_assembly_base = (uint64_t)g_ga.load();
        std::uintptr_t cur_bm = g_battle.load();
        if (cur_bm > 0x10000 && off::battle_entities) {
            uint64_t bem = 0;
            if (rr_read((uint64_t)(cur_bm + off::battle_entities), &bem, sizeof(bem)) && bem > 0x10000)
                sctx.battle_entities_model = bem;
        }
        std::uintptr_t cur_upd = g_updater.load();
        game_set_views_updater_hint(cur_upd > 0x10000 ? (uint64_t)cur_upd : 0ULL);
        if (cur_upd > 0x10000) sctx.battle_entities_updater = (uint64_t)cur_upd;
        if (sctx.game_assembly_base || sctx.battle_entities_model || sctx.battle_entities_updater)
            rr_skin_set_runtime_context(&sctx);
    }

    /* sng: aim atomics MUST be pushed every tick. Previously only his aim_tab UI
       published them, which meant aimbot was silently dead whenever the menu
       was closed. esp_cache() also gates its hot loop on g_aim_on / g_esp_box
       so the cache goes to 30ms sleep if none are set. Force both here. */
    extern std::atomic<int> g_esp_box;
    int ab_on  = g_cfg_ab.on ? 1 : 0;
    int sa_on  = g_cfg_sa.on ? 1 : 0;
    g_aim_on.store(ab_on | sa_on);
    g_aim_on_ab.store(ab_on);
    g_aim_on_sa.store(sa_on);
    g_aim_key_ab.store(g_cfg_ab.key);
    g_aim_key_sa.store(g_cfg_sa.key);
    /* sng: g_aim_fov = "draw the FOV circle" boolean, g_aim_fov_r = pixel
       radius. Previously we stored the radius into BOTH, which made the user's
       "Draw FOV" checkbox a no-op (circle always drew, wasn't user-togglable).
       Now fov_on comes from cfg.aim_draw_fov. */
    g_aim_fov.store(g_cfg.aim_draw_fov ? 1 : 0);
    g_aim_fov_r.store(g_cfg_ab.fov_r > 0 ? g_cfg_ab.fov_r : 150);
    g_aim_bone.store(g_cfg_ab.bone);
    g_aim_dist.store(g_cfg_ab.dist > 0 ? g_cfg_ab.dist : 300);
    g_aim_skip_team.store(g_cfg_ab.skip_team);
    g_aim_pred_x.store(g_cfg_ab.pred_x);
    g_aim_pred_y.store(g_cfg_ab.pred_y);
    g_aim_hit_on.store(g_cfg_ab.hit_on);
    g_aim_hit_pct.store(g_cfg_ab.hit_pct);
    g_aim_smooth.store((float)g_cfg_ab.smooth / 100.f);
    g_aim_rand_bone.store(g_cfg_sa.rand_bone);
    g_aim_rand_us.store(g_cfg_sa.rand_us);
    g_aim_spread.store(g_cfg_ab.spread | g_cfg_sa.spread);
    g_nr_on.store(g_cfg_ab.recoil | g_cfg_sa.recoil);
    /* Keep esp_cache hot — if ESP master toggle is on, pin g_esp_box to 1 so his
       cache loop doesn't fall into the 30ms sleep path. */
    if (g_cfg.esp_enable) g_esp_box.store(1);

    /* sng: wall check — mirrors cfg into the atomic verg's aim_part reads. */
    extern std::atomic<int> g_aim_los_on;
    g_aim_los_on.store(g_cfg.aim_visible_only ? 1 : 0);
}

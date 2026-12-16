// sng_bridge — translates our C++ Config to RRTool's BR_Config.
//
// RRTool code reads settings exclusively through br_get(). We back it with a
// single static BR_Config and refresh it before every snapshot/aim/draw cycle
// from our g_cfg. Menu writes go to g_cfg; the sync below propagates them.
//
// The menu/save stubs are no-ops: our Neverlose menu drives g_cfg directly,
// so we never invoke RRTool's WebView2 path.

#include "rrtool/menu_bridge.h"
#include "config.hpp"
#include <cstring>

extern "C" {

static BR_Config g_br = {};

BR_Config* br_get(void) { return &g_br; }

// Called by ported RRTool code when it echoes a settings write. We route it
// back into g_cfg so a RRTool-side update doesn't get overwritten by the next
// sync. The ported code mostly reads, so this is rarely called.
int br_config_set(BR_Config* cfg, const char* key, int value) {
    if (!cfg || !key) return 0;
    #define BR_WRITE(field, initial, mn, mx) \
        if (!strcmp(key, #field)) { cfg->field = value; return 1; }
    BR_SETTINGS(BR_WRITE)
    #undef BR_WRITE
    return 0;
}

int  br_config_save(void)                 { g_cfg.save(); return 1; }
int  br_config_load(void)                 { g_cfg.load(); return 1; }
int  br_start_menu(void)                  { return 1; }
void br_stop_menu(void)                   {}
void br_set_menu_visible(int)             {}
void br_request_toggle(void)              {}

} // extern "C"

// One-shot defaults populator: called from main() before the first frame.
// After this, sng_sync_to_br() is called every frame to push live g_cfg
// values into the BR_Config the ported RRTool code reads from.
extern "C" void sng_br_init(void) {
    g_br.magic = BR_MAGIC;
    g_br.version = BR_VERSION;
    // Per-field defaults from the BR_SETTINGS schema.
    #define BR_DEFAULT(field, initial, mn, mx) g_br.field = (initial);
    BR_SETTINGS(BR_DEFAULT)
    #undef BR_DEFAULT
}

// Map rarity 0..4 (our Config.loot_min_rarity scale) to RRTool's 0..6 tier
// toggles. We honor loot_min_rarity as a floor: any tier below it is masked.
static void sync_loot_tiers(BR_Config* cfg) {
    int floor = g_cfg.loot_min_rarity;
    cfg->loot_tier_none      = (floor <= 0) ? 1 : 0;
    cfg->loot_tier_common    = (floor <= 0) ? 1 : 0;
    cfg->loot_tier_uncommon  = (floor <= 1) ? 1 : 0;
    cfg->loot_tier_rare      = (floor <= 2) ? 1 : 0;
    cfg->loot_tier_epic      = (floor <= 3) ? 1 : 0;
    cfg->loot_tier_legendary = (floor <= 4) ? 1 : 0;
    cfg->loot_tier_exotic    = (floor <= 4) ? 1 : 0;
}

extern "C" void sng_sync_to_br(void) {
    BR_Config* c = &g_br;

    // ESP block
    c->enabled       = g_cfg.esp_enable        ? 1 : 0;
    c->show_box      = g_cfg.esp_box           ? 1 : 0;
    c->show_skeleton = g_cfg.esp_skeleton      ? 1 : 0;
    c->show_name     = g_cfg.esp_name          ? 1 : 0;
    c->show_distance = g_cfg.esp_dist          ? 1 : 0;
    c->show_weapon   = g_cfg.esp_weapon        ? 1 : 0;
    c->show_health   = 0;  // HP is server-side in Rob Run; never trustworthy
    c->show_armor    = 1;
    c->show_head     = g_cfg.esp_head_dot      ? 1 : 0;
    c->show_self     = g_cfg.show_self         ? 1 : 0;
    c->show_clan     = g_cfg.show_clan         ? 1 : 0;
    c->show_police   = g_cfg.show_police       ? 1 : 0;
    c->max_distance  = (int)g_cfg.esp_max_dist;  // metres; unused by our ESP, retained for completeness
    c->skel_distance = 15000;
    c->line_w        = (int)g_cfg.esp_box_thickness;
    if (c->line_w < 1) c->line_w = 1;
    if (c->line_w > 4) c->line_w = 4;

    // Loot block
    c->show_loot          = g_cfg.loot_enable && g_cfg.loot_items        ? 1 : 0;
    c->show_loot_nodes    = g_cfg.loot_enable && g_cfg.loot_items        ? 1 : 0;
    c->show_containers    = g_cfg.loot_enable && g_cfg.loot_containers   ? 1 : 0;
    /* death bags + wreck loot have their own toggles; don't require the
     * "World ESP Master" to also be on. User expects a single checkbox to
     * work regardless of the cargo/node master. */
    c->show_dropped_loot  = g_cfg.show_dropped_loot ? 1 : 0;
    c->show_vehicle_loot  = g_cfg.show_wreck_loot   ? 1 : 0;
    c->vehicle_chams      = g_cfg.loot_enable && g_cfg.vehicle_chams     ? 1 : 0;
    c->show_doors         = g_cfg.loot_enable && g_cfg.show_doors        ? 1 : 0;
    sync_loot_tiers(c);

    // Aim block
    c->aa_on            = g_cfg.aim_enable       ? 1 : 0;
    c->aa_show_fov      = g_cfg.aim_draw_fov     ? 1 : 0;
    c->aa_fov_px        = (int)g_cfg.aim_fov;
    if (c->aa_fov_px < 30)  c->aa_fov_px = 30;
    if (c->aa_fov_px > 600) c->aa_fov_px = 600;
    c->aa_key           = g_cfg.aim_key;
    c->aa_smooth        = (int)g_cfg.aim_smooth;
    if (c->aa_smooth < 1)  c->aa_smooth = 1;
    if (c->aa_smooth > 10) c->aa_smooth = 10;
    c->aa_aim_cal       = g_cfg.aim_cal;
    if (c->aa_aim_cal < 10)   c->aa_aim_cal = 10;
    if (c->aa_aim_cal > 2000) c->aa_aim_cal = 2000;
    c->aa_dist          = (int)g_cfg.aim_max_dist;
    c->aa_target_clan   = g_cfg.aim_target_clan   ? 1 : 0;
    c->aa_target_police = g_cfg.aim_target_police ? 1 : 0;
    c->aa_bone          = g_cfg.aim_bone;
    c->aa_los_on        = g_cfg.aim_visible_only  ? 1 : 0;
    // Priority 0 crosshair, 1 low HP, 2 distance. RRTool's aa_closest_first =
    // "priority=distance"; MI5 default is crosshair which equals 0.
    c->aa_closest_first = (g_cfg.aim_priority == 2) ? 1 : 0;

    // Radar
    c->radar_on    = g_cfg.radar_enable ? 1 : 0;
    c->radar_range = g_cfg.radar_range;
    if (c->radar_range < 25)  c->radar_range = 25;
    if (c->radar_range > 500) c->radar_range = 500;
    c->radar_world = 0;

    // Chams: cham_on gates LOS runtime inside rr_game. We only enable when the
    // esp_cham toggle is on; otherwise we fall back to our ImGui box/skeleton.
    c->cham_on             = g_cfg.esp_cham ? 1 : 0;
    c->show_crouch         = g_cfg.show_crouch ? 1 : 0;
    c->show_vehicle_markers = g_cfg.show_vehicle_markers ? 1 : 0;
    c->show_vehicle_occupants = 0;
}

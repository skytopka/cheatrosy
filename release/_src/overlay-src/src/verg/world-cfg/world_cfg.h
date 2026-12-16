#pragma once
#include "world-snap-put/world_snap_put.h"

enum {
    wc_loot, wc_cash, wc_cargo, wc_grenade, wc_event,
    wc_bag, wc_vloot, wc_furn,
    wc_container, wc_storage, wc_shelf, wc_safe,
    wc_vehicle, wc_laundry, wc_bcargo,
    wc_cat_n
};

enum { wg_ground, wg_bags, wg_boxes, wg_cars, wg_n };
enum { ws_name, ws_count, ws_price, ws_dist, ws_title, ws_total, ws_owner, ws_tags, ws_n };

constexpr int wk_cat_of[wk_n] = {
    wc_container, wc_loot, wc_event, wc_cash, wc_safe, wc_cargo, wc_grenade, wc_vehicle,
    wc_bag, wc_vloot, wc_furn, wc_furn, wc_storage, wc_shelf, wc_laundry, wc_bcargo
};

constexpr int wc_grp_of[wc_cat_n] = { 0, 0, 0, 0, 0, 1, 1, 1, 2, 2, 2, 2, 3, 2, 0 };

enum { wtg_weapon, wtg_ammo, wtg_armor, wtg_gear, wtg_med, wtg_key, wtg_valuable, wtg_cash, wtg_other, wtg_n };

constexpr unsigned char wtg_of_type[41] = {
    1, 2, 2, 0, 3, 3, 0, 5, 5, 5, 5, 4, 6, 0, 0, 7, 0, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 6, 8, 8, 8, 6, 6, 6, 8, 8, 6, 5, 4
};

struct wc_el {
    int on;
    unsigned col;
    int mode;
};

struct wc_group {
    wc_el title;
    wc_el name;
    wc_el count;
    wc_el price;
    wc_el total;
    wc_el owner;
    wc_el ammo;
    wc_el dist;
    int dot;
    int tags;
    int min_rare;
    int min_price;
    int min_total;
    int contents;
    int hide_empty;
    int hide_taken;
    unsigned types;
    unsigned who;
    unsigned states;
    unsigned own;
};

struct world_cfg {
    unsigned ver;
    int cat_on[wc_cat_n];
    int cat_dist[wc_cat_n];
    unsigned cat_col[wc_cat_n];
    unsigned cat_show[wc_cat_n];
    wc_group g[wg_n];
    int dist;
    int labels;
    int lines;
    int font;
    int size;
    int outline;
    int plate;
    unsigned plate_col;
    int align;
    int spacing;
    int yoff;
    int alpha;
    int fade;
    int fade_a;
    int fade_b;
    int declutter;
    int sort;
    int tail;
    int compact;
    int fmt;
    unsigned rare_col[7];
    unsigned role_col[3];
    unsigned tag_col[8];
    int tier_a;
    int tier_b;
    unsigned tier_col[3];
};

extern world_cfg g_wcfg_ui;

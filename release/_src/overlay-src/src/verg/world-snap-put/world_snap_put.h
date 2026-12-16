#pragma once
#include <atomic>
#include <cstdint>

constexpr int world_cap = 256;
constexpr int world_lines = 12;

enum world_kind {
    wk_container, wk_loot, wk_event, wk_cash, wk_safe, wk_cargo, wk_grenade, wk_vehicle,
    wk_bag, wk_vloot, wk_furn, wk_bloot, wk_storage, wk_shelf, wk_laundry, wk_bcargo, wk_n
};

enum world_tag {
    wt_locked = 1, wt_drill = 2, wt_empty = 4, wt_open = 8, wt_cargo = 16, wt_taken = 32, wt_unowned = 64, wt_rented = 128
};

struct world_item {
    char name[32];
    int count;
    int unit;
    int rarity;
    int type;
    int ammo;
    int dur;
};

struct world_ent {
    int kind;
    int grp;
    unsigned dver;
    unsigned long long uid;
    float x, y, z;
    float vx, vy, vz;
    char title[40];
    char owner[32];
    int role;
    unsigned tags;
    int total;
    int n_items;
    int n_more;
    int more_total;
    int n;
    world_item it[world_lines];
};

struct world_frame {
    int n;
    long long qpc;
    float cam[3];
    float fwd[3];
    float right[3];
    float up[3];
    float fov;
    world_ent e[world_cap];
};

void world_snap_put(const world_frame& f);
extern std::atomic<int> g_world_mid;
extern std::atomic<int> g_world_hold;
extern std::atomic<int> g_world_pub;
extern world_frame g_world_slot[3];

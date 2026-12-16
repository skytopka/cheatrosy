#pragma once
#include "world-snap-put/world_snap_put.h"
#include "world-cfg/world_cfg.h"
#include "inv-open/inv_open.h"
#include "esp-snap-put/esp_snap_put.h"
#include <cstdint>
#include <vector>

enum {
    wd_container, wd_static, wd_random, wd_event, wd_cash, wd_safe, wd_cargo, wd_grenade, wd_vehicle,
    wd_loot, wd_vloot, wd_furn, wd_bloot, wd_storage, wd_plot, wd_shelf, wd_laundry, wd_bcargo,
    wd_car, wd_vtrunk, wd_cinv, wd_loot_inv, wd_vloot_inv, wd_storage_inv, wd_plot_inv, wd_furn_inv, wd_bloot_inv,
    wd_n
};

constexpr int wd_src_n = wd_bcargo + 1;
constexpr int wpool_n = 192;
constexpr int wsum_n = 384;
constexpr int wmap_cap = 4096;
constexpr int went_cap = 16384;

struct wmap {
    int n;
    unsigned ver;
    int key[wmap_cap];
    std::uintptr_t val[wmap_cap];
};

struct wsum {
    int total;
    int count;
    int n;
    world_item it[world_lines];
};

struct went {
    int kind;
    int sub;
    int id;
    int stage;
    int tries;
    int seen;
    int inv_key;
    int rare;
    int count;
    int dur;
    int role;
    int cash;
    int flags;
    int si;
    int ic[4];
    int nic;
    unsigned tags;
    unsigned dver;
    unsigned inv_ver;
    long long retry;
    long long inv_retry;
    long long near_ms;
    long long own_id;
    long long pq;
    std::uintptr_t m;
    std::uintptr_t cls;
    std::uintptr_t desc;
    std::uintptr_t lod;
    std::uintptr_t item;
    std::uintptr_t invm;
    std::uintptr_t a[8];
    unsigned char as[8];
    float p[3];
    float pp[3];
    float v[3];
    char title[40];
    char owner[32];
};

struct world_tab {
    std::vector<went> e;
    std::vector<int> nearby;
    inv_cache* pool;
    bool* pool_used;
    wsum* sums;
    bool* sum_used;
    wmap* map;
    std::uintptr_t dict[wd_n];
    unsigned char hdr[wd_n][24];
    bool scanned[wd_n];
    bool dirty[wd_n];
    std::uintptr_t world;
    std::uintptr_t ents;
    long long full_ms;
    long long clean_ms;
    long long owners_ms;
    int tick;
    int n_owners;
    struct who {
        long long id;
        char name[40];
    } owners[48];
};

struct world_ctx {
    std::uintptr_t ga;
    std::uintptr_t battle;
    std::uintptr_t world;
    world_cfg cfg;
    bool have_cam;
    esp_cam_sample cam;
    long long qpc;
    long long qf;
    long long ms;
    float dist2[wc_cat_n];
};

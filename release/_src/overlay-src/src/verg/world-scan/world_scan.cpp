#include "world_scan.h"
#include "offsets-load/offsets_load.h"
#include "driver-read/driver_read.h"
#include "dict-scan/dict_scan.h"
#include "dict-head/dict_head.h"
#include <algorithm>
#include <cstring>
#include <utility>

void world_scan(world_tab& t, const world_ctx& x)
{
    static int held[wd_n];
    struct wdef {
        std::uintptr_t off;
        int kind;
        int sub;
        int cat;
        int cap;
    };
    static const wdef def[wd_n] = {
        { off::w_containers, wk_container, 0, wc_container, 4096 },
        { off::w_static_loot, wk_loot, 0, wc_loot, 8192 },
        { off::w_random_loot, wk_loot, 1, wc_loot, 8192 },
        { off::w_events, wk_event, 0, wc_event, 1024 },
        { off::w_cash, wk_cash, 0, wc_cash, 1024 },
        { off::w_safes, wk_safe, 0, wc_safe, 1024 },
        { off::w_cargos, wk_cargo, 0, wc_cargo, 1024 },
        { off::w_grenades, wk_grenade, 0, wc_grenade, 512 },
        { off::w_vehicles, wk_vehicle, 0, wc_vehicle, 1024 },
        { off::w_loots, wk_bag, 0, wc_bag, 2048 },
        { off::w_vloots, wk_vloot, 0, wc_vloot, 1024 },
        { off::w_furn, wk_furn, 0, wc_furn, 2048 },
        { off::w_bloot, wk_bloot, 0, wc_furn, 1024 },
        { off::w_storage_by_inv, wk_storage, 0, wc_storage, 2048 },
        { off::w_plot_by_inv, wk_storage, 1, wc_storage, 2048 },
        { off::w_shelvings, wk_shelf, 0, wc_shelf, 2048 },
        { off::w_laundry ? off::w_laundry : 0x158, wk_laundry, 0, wc_laundry, 1024 },
        { 0x100, wk_bcargo, 0, wc_bcargo, 2048 },
        { off::w_cars, 0, 0, wc_vehicle, wmap_cap },
        { off::w_vtrunks, 0, 0, wc_vehicle, wmap_cap },
        { off::w_container_inv, 0, 0, wc_container, wmap_cap },
        { off::w_loot_inv, 0, 0, wc_bag, wmap_cap },
        { off::w_vloot_inv, 0, 0, wc_vloot, wmap_cap },
        { off::w_storage_inv, 0, 0, wc_storage, wmap_cap },
        { off::w_plot_inv, 0, 0, wc_storage, wmap_cap },
        { off::w_furn_inv, 0, 0, wc_furn, wmap_cap },
        { off::w_bloot_inv, 0, 0, wc_furn, wmap_cap },
    };
    auto release = [&](went& e) {
        for (int k = 0; k < e.nic; k++) {
            if (e.ic[k] >= 0)
                t.pool_used[e.ic[k]] = false;
            e.ic[k] = -1;
        }
        e.nic = 0;
        if (e.si >= 0)
            t.sum_used[e.si] = false;
        e.si = -1;
    };
    t.e.erase(std::remove_if(t.e.begin(), t.e.end(), [&](went& e) {
        if (x.cfg.cat_on[wk_cat_of[e.kind]])
            return false;
        release(e);
        return true;
    }), t.e.end());

    std::uintptr_t base = off::w_containers;
    unsigned char wb[0x3A0];
    if (!driver_read(x.world + base, wb, sizeof wb))
        return;
    bool need[wd_n];
    for (int d = 0; d < wd_n; d++) {
        std::uintptr_t dp = 0;
        std::memcpy(&dp, wb + (def[d].off - base), 8);
        if (dp != t.dict[d]) {
            t.scanned[d] = false;
            held[d] = 0;
        }
        t.dict[d] = dp;
        need[d] = x.cfg.cat_on[def[d].cat] != 0 && dp > 0xffff;
        if (!need[d])
            t.scanned[d] = false;
    }
    unsigned char hd[wd_n][24];
    if (!dict_head(t.dict, wd_n, &hd[0][0]))
        return;
    bool force = x.ms - t.full_ms >= 5000;
    static int pass_i = 0;
    static long long pass_ms = 0;
    if (force && pass_ms != t.full_ms) {
        pass_i = 0;
        pass_ms = t.full_ms;
    }
    static int keys[8192];
    static std::uintptr_t vals[8192];
    int budget = 1;
    for (int d = 0; d < wd_n; d++) {
        if (!need[d])
            continue;
        bool same = t.scanned[d] && !std::memcmp(hd[d], t.hdr[d], 24);
        if (same && !force)
            continue;
        if (force && same && d < pass_i)
            continue;
        if (budget <= 0)
            continue;
        int cut = 0;
        int n = dict_scan(t.dict[d], keys, vals, def[d].cap, &cut);
        budget--;
        if (n < 0)
            continue;
        if (force)
            pass_i = d + 1;
        bool first = !t.scanned[d];
        bool torn = cut || (n > 0 && held[d] > 16 && n < held[d] * 3 / 4);
        bool drop = !torn && (first || same);
        if (n > held[d] || drop)
            held[d] = n;
        std::memcpy(t.hdr[d], hd[d], 24);
        t.scanned[d] = true;
        if (d >= wd_src_n) {
            wmap& m = t.map[d - wd_src_n];
            if (!drop && (m.n > 0 || n <= 0))
                continue;
            m.n = n < wmap_cap ? n : wmap_cap;
            for (int i = 0; i < m.n; i++) {
                m.key[i] = keys[i];
                m.val[i] = vals[i];
            }
            m.ver++;
            continue;
        }
        int kind = def[d].kind;
        int sub = def[d].sub;
        std::vector<std::pair<std::uintptr_t, int>> ex;
        for (int i = 0; i < (int)t.e.size(); i++) {
            if (t.e[i].kind != kind || t.e[i].sub != sub)
                continue;
            if (drop)
                t.e[i].seen = 0;
            ex.push_back({ t.e[i].m, i });
        }
        std::sort(ex.begin(), ex.end());
        for (int j = 0; j < n; j++) {
            auto it = std::lower_bound(ex.begin(), ex.end(), std::make_pair(vals[j], -1));
            if (it != ex.end() && it->first == vals[j]) {
                t.e[it->second].seen = 1;
                t.e[it->second].id = keys[j];
                continue;
            }
            if ((int)t.e.size() >= went_cap)
                continue;
            went w{};
            w.kind = kind;
            w.sub = sub;
            w.id = keys[j];
            w.seen = 1;
            w.m = vals[j];
            w.si = -1;
            for (int k = 0; k < 4; k++)
                w.ic[k] = -1;
            t.e.push_back(w);
        }
        if (drop) {
            t.e.erase(std::remove_if(t.e.begin(), t.e.end(), [&](went& e) {
                if (e.kind != kind || e.sub != sub || e.seen)
                    return false;
                release(e);
                return true;
            }), t.e.end());
        }
    }
    if (force) {
        bool more = false;
        for (int d = pass_i; d < wd_n; d++)
            if (need[d])
                more = true;
        if (!more)
            t.full_ms = x.ms;
    }
}

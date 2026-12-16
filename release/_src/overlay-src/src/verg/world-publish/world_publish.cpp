#include "world_publish.h"
#include "id-text/id_text.h"
#include "item-price/item_price.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <vector>

void world_publish(world_tab& t, const world_ctx& x, world_frame& f)
{
    f.n = 0;
    f.qpc = x.qpc;
    std::memcpy(f.cam, x.cam.cam, sizeof f.cam);
    std::memcpy(f.fwd, x.cam.fwd, sizeof f.fwd);
    std::memcpy(f.right, x.cam.right, sizeof f.right);
    std::memcpy(f.up, x.cam.up, sizeof f.up);
    f.fov = x.cam.fov;
    struct pick { float d2; int i; };
    static std::vector<pick> cs;
    cs.clear();
    const float* cam = x.cam.cam;
    for (int i = 0; i < (int)t.e.size(); i++) {
        const went& e = t.e[i];
        if (e.stage < 2)
            continue;
        float dx = e.p[0] - cam[0];
        float dy = e.p[1] - cam[1];
        float dz = e.p[2] - cam[2];
        float d2 = dx * dx + dy * dy + dz * dz;
        if (d2 > x.dist2[wk_cat_of[e.kind]])
            continue;
        cs.push_back({ d2, i });
    }
    auto by_d = [](const pick& a, const pick& b) { return a.d2 < b.d2; };
    std::sort(cs.begin(), cs.end(), by_d);
    int box_n = 0;
    int kept = 0;
    for (int i = 0; i < (int)cs.size() && kept < world_cap; i++) {
        if (t.e[cs[i].i].kind == wk_container) {
            if (box_n >= 32)
                continue;
            box_n++;
        }
        cs[kept++] = cs[i];
    }
    cs.resize(kept);
    const world_cfg& c = x.cfg;
    auto grp_bit = [](int type) {
        return 1u << (type >= 0 && type <= 40 ? wtg_of_type[type] : wtg_other);
    };
    for (int ni = 0; ni < (int)cs.size() && f.n < world_cap; ni++) {
        const went& e = t.e[cs[ni].i];
        int cat = wk_cat_of[e.kind];
        const wc_group& g = c.g[wc_grp_of[cat]];
        world_ent& o = f.e[f.n];
        std::memset(&o, 0, sizeof o);
        o.kind = e.kind;
        o.grp = wc_grp_of[cat];
        o.dver = e.dver ^ (c.ver * 2654435761u);
        o.uid = (unsigned long long)e.m ^ ((unsigned long long)e.kind << 56);
        o.x = e.p[0];
        o.y = e.p[1];
        o.z = e.p[2];
        o.vx = e.v[0];
        o.vy = e.v[1];
        o.vz = e.v[2];
        std::memcpy(o.title, e.title, sizeof o.title);
        std::memcpy(o.owner, e.owner, sizeof o.owner);
        o.role = e.role;
        o.tags = e.tags;
        auto role_ok = [&]() {
            unsigned bit = e.role == 1 ? 1u : e.role == 2 ? 2u : 4u;
            return (g.who & bit) != 0;
        };
        bool keep = true;
        switch (e.kind) {
        case wk_loot: {
            if ((e.tags & wt_taken) && g.hide_taken) {
                keep = false;
                break;
            }
            const item_inf* inf = e.item ? item_price(e.item) : nullptr;
            world_item& it = o.it[0];
            if (inf) {
                std::snprintf(it.name, sizeof it.name, "%s", inf->name);
                it.type = inf->type;
                it.rarity = inf->rarity;
                it.unit = inf->type == 15 ? 1 : inf->unit;
                int pct = inf->dur_max > 0 ? e.dur * 100 / inf->dur_max : -1;
                it.dur = pct > 100 ? 100 : pct;
            } else {
                char nm[40];
                if (!id_text(e.lod, nm, 40)) {
                    keep = false;
                    break;
                }
                std::snprintf(it.name, sizeof it.name, "%s", nm);
                it.type = -1;
                it.dur = -1;
            }
            it.count = e.count > 0 ? e.count : 1;
            it.ammo = -1;
            if (inf && !(g.types & grp_bit(inf->type))) {
                keep = false;
                break;
            }
            long long tot = (long long)it.unit * it.count;
            if (it.rarity < g.min_rare || (it.unit < g.min_price && it.type != 15) || tot < g.min_total) {
                keep = false;
                break;
            }
            o.n = 1;
            o.n_items = 1;
            o.total = tot > 2000000000ll ? 2000000000 : (int)tot;
            o.title[0] = 0;
            break;
        }
        case wk_event:
            keep = e.cash != 0;
            break;
        case wk_cash: {
            if (e.cash <= 0 || e.cash < g.min_total) {
                keep = false;
                break;
            }
            world_item& it = o.it[0];
            std::snprintf(it.name, sizeof it.name, "cash");
            it.count = e.cash;
            it.unit = 1;
            it.type = 15;
            it.ammo = -1;
            it.dur = -1;
            o.n = 1;
            o.n_items = 1;
            o.total = e.cash;
            o.title[0] = 0;
            break;
        }
        case wk_cargo:
        case wk_bcargo: {
            if (e.kind == wk_bcargo && (((e.tags & wt_taken) && g.hide_taken) || ((e.tags & wt_empty) && g.hide_empty))) {
                keep = false;
                break;
            }
            if (e.rare < g.min_rare) {
                keep = false;
                break;
            }
            world_item& it = o.it[0];
            std::snprintf(it.name, sizeof it.name, "%s", e.title);
            it.count = 1;
            it.rarity = e.rare;
            it.type = -1;
            it.ammo = -1;
            it.dur = -1;
            o.n = 1;
            o.n_items = 1;
            o.title[0] = 0;
            break;
        }
        case wk_safe:
        case wk_grenade:
            break;
        case wk_laundry:
            if (e.flags && e.dur >= 0)
                std::snprintf(o.title, sizeof o.title, "LAUNDRY [ACTIVE] $%d+$%d (%02d:%02d)", e.cash, e.count, e.dur / 60, e.dur % 60);
            else if (e.flags)
                std::snprintf(o.title, sizeof o.title, "LAUNDRY [ACTIVE] $%d+$%d", e.cash, e.count);
            else
                std::snprintf(o.title, sizeof o.title, "LAUNDRY [INACTIVE] $%d+$%d", e.cash, e.count);
            break;
        default: {
            if (e.kind == wk_vehicle) {
                int own = (e.tags & wt_unowned) ? 1 : (e.tags & wt_rented) ? 2 : 0;
                if (!(g.own & (1u << own)) || !role_ok()) {
                    keep = false;
                    break;
                }
            } else if (e.kind == wk_bag && !role_ok()) {
                keep = false;
                break;
            }
            if (e.kind == wk_container) {
                unsigned st = ((e.tags & wt_locked) ? 1u : 2u) | ((e.tags & wt_drill) ? 4u : 0u) | ((e.flags & 1) ? 8u : 0u) | ((e.flags & 2) ? 16u : 0u);
                if (!(g.states & st)) {
                    keep = false;
                    break;
                }
            }
            if (g.hide_empty && (e.tags & wt_empty) && !(e.tags & wt_locked)) {
                keep = false;
                break;
            }
            if (e.si >= 0) {
                const wsum& s = t.sums[e.si];
                if (g.hide_empty && s.count == 0 && e.kind != wk_container && e.kind != wk_storage) {
                    keep = false;
                    break;
                }
                if (s.total < g.min_total) {
                    keep = false;
                    break;
                }
                o.total = s.total;
                o.n_items = s.count;
                long long shown = 0;
                if (g.contents) {
                    for (int i = 0; i < s.n && o.n < world_lines; i++) {
                        const world_item& it = s.it[i];
                        if (it.rarity < g.min_rare || (it.unit < g.min_price && it.type != 15) || !(g.types & grp_bit(it.type)))
                            continue;
                        o.it[o.n++] = it;
                        shown += (long long)it.unit * it.count;
                    }
                }
                o.n_more = s.count - o.n;
                o.more_total = s.total - (int)shown;
            } else if (g.min_total > 0) {
                keep = false;
            }
            break;
        }
        }
        if (keep)
            f.n++;
    }
}

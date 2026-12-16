#include "world_plan.h"
#include "text-width/text_width.h"
#include "price-fmt/price_fmt.h"
#include "world-color/world_color.h"
#include "place-watch/place_watch.h"
#include <cstdio>
#include <cstring>

void world_plan(wl_plan& p, const world_ent& e, const world_cfg& c, ImFont* f, float sz, float dist)
{
    struct fmt_ent {
        unsigned long long uid;
        unsigned dver;
        unsigned cver;
        char cnt[world_lines][10];
        char prc[world_lines][14];
        char amm[world_lines][16];
        char tot[28];
    };
    static fmt_ent fc[1024];
    p.n = 0;
    p.w = 0.f;
    p.h = 0.f;
    const wc_group& g = c.g[e.grp];
    unsigned hi = (unsigned)((e.uid ^ (e.uid >> 17)) * 2654435761u) & 1023;
    fmt_ent& q = fc[hi];
    if (q.uid != e.uid || q.dver != e.dver || q.cver != c.ver) {
        q.uid = e.uid;
        q.dver = e.dver;
        q.cver = c.ver;
        for (int i = 0; i < e.n && i < world_lines; i++) {
            const world_item& it = e.it[i];
            long long v = (long long)it.unit * it.count;
            q.cnt[i][0] = 0;
            if (it.count > 1 && it.type != 15)
                std::snprintf(q.cnt[i], sizeof q.cnt[i], "x%d", it.count);
            q.prc[i][0] = 0;
            if (it.unit > 0)
                price_fmt(q.prc[i], sizeof q.prc[i], v, c.fmt);
            q.amm[i][0] = 0;
            int len = 0;
            if (it.ammo >= 0)
                len += std::snprintf(q.amm[i] + len, sizeof q.amm[i] - len, "%drd", it.ammo);
            if (it.dur >= 0)
                std::snprintf(q.amm[i] + len, sizeof q.amm[i] - len, "%s%d%%", len ? " " : "", it.dur);
        }
        q.tot[0] = 0;
        if (e.n_items > 0 || e.total > 0) {
            char pr[20]{};
            if (e.total > 0)
                price_fmt(pr, sizeof pr, e.total, c.fmt);
            if (e.n_items > 0)
                std::snprintf(q.tot, sizeof q.tot, "%s(%d)", pr[0] ? pr : "", e.n_items);
            else
                std::snprintf(q.tot, sizeof q.tot, "%s", pr);
        }
    }
    float gap = sz * 0.45f;
    auto seg = [&](wl_line& L, const char* text, unsigned col) {
        if (L.n >= 14 || !text[0])
            return;
        wl_seg& s = L.s[L.n++];
        std::snprintf(s.t, sizeof s.t, "%s", text);
        s.col = col;
        s.w = text_width(f, sz, s.t);
        L.w += (L.n > 1 ? gap : 0.f) + s.w;
    };
    auto push = [&](wl_line& L) {
        if (p.n >= world_lines + 3 || !L.n)
            return;
        if (L.w > p.w)
            p.w = L.w;
        p.l[p.n++] = L;
    };
    unsigned show = c.cat_show[wk_cat_of[e.kind]];
    auto on = [&](int bit, int enabled) {
        return enabled && ((show >> bit) & 1u);
    };
    auto extras = [&](wl_line& L, bool tags, bool dst) {
        if (tags && on(ws_tags, g.tags)) {
            static const char* tn[8] = { "[locked]", "[drill]", "[empty]", "[open]", "[cargo]", "[taken]", "[unowned]", "[rented]" };
            for (int b = 0; b < 8; b++)
                if (e.tags & (1u << b))
                    seg(L, tn[b], c.tag_col[b]);
        }
        if (dst && on(ws_dist, g.dist.on)) {
            char d[16];
            std::snprintf(d, sizeof d, "[%dm]", (int)(dist + 0.5f));
            seg(L, d, world_color(c, g.dist, 0, e.role, 0));
        }
    };
    unsigned tint = c.cat_col[wk_cat_of[e.kind]];
    auto ink = [&](const wc_el& el, int rarity, long long value) {
        if (el.mode == 0)
            return tint ? tint : el.col;
        return world_color(c, el, rarity, e.role, value);
    };
    bool single = e.kind == wk_loot || e.kind == wk_cash || e.kind == wk_cargo || e.kind == wk_bcargo;
    struct ow {
        unsigned long long uid;
        int kind;
        float x;
        float z;
        char name[32];
        int used;
    };
    static ow known[512];
    static int place_seen = 0;
    int gen = g_place_gen.load();
    if (gen != place_seen) {
        place_seen = gen;
        std::memset(known, 0, sizeof known);
    }
    const char* who = e.owner;
    char held[32];
    held[0] = 0;
    if (e.kind == wk_vehicle || e.kind == wk_bag || e.kind == wk_vloot) {
        int by_uid = -1;
        int by_pos = -1;
        float best = 2.25f;
        for (int i = 0; i < 512; i++) {
            if (!known[i].used || known[i].kind != e.kind)
                continue;
            if (known[i].uid == e.uid)
                by_uid = i;
            float dx = known[i].x - e.x;
            float dz = known[i].z - e.z;
            float d2 = dx * dx + dz * dz;
            if (d2 < best) {
                best = d2;
                by_pos = i;
            }
        }
        int slot = by_uid >= 0 ? by_uid : by_pos;
        if (who[0]) {
            if (by_uid < 0) {
                for (int i = 0; i < 512; i++)
                    if (!known[i].used) {
                        by_uid = i;
                        break;
                    }
            }
            if (by_uid >= 0) {
                known[by_uid].used = 1;
                known[by_uid].uid = e.uid;
                known[by_uid].kind = e.kind;
                known[by_uid].x = e.x;
                known[by_uid].z = e.z;
                std::snprintf(known[by_uid].name, sizeof known[by_uid].name, "%s", who);
            }
        } else if (slot >= 0 && known[slot].name[0]) {
            std::snprintf(held, sizeof held, "%s", known[slot].name);
            who = held;
            known[slot].x = e.x;
            known[slot].z = e.z;
        }
    }
    if (!single) {
        wl_line L{};
        if (on(ws_title, g.title.on) && e.title[0])
            seg(L, e.title, ink(g.title, 0, 0));
        if (on(ws_owner, g.owner.on) && who[0])
            seg(L, who, world_color(c, g.owner, 0, e.role, 0));
        extras(L, true, false);
        if (on(ws_total, g.total.on) && q.tot[0])
            seg(L, q.tot, world_color(c, g.total, 0, e.role, e.total));
        extras(L, false, true);
        push(L);
    }
    int ord[world_lines];
    int cnt = e.n < world_lines ? e.n : world_lines;
    for (int i = 0; i < cnt; i++)
        ord[i] = i;
    auto val = [&](int i) {
        return (long long)e.it[i].unit * e.it[i].count;
    };
    if (c.sort >= 0 && c.sort <= 2) {
        for (int i = 1; i < cnt; i++) {
            int k = ord[i];
            int j = i - 1;
            auto before = [&](int a, int b) {
                if (c.sort == 0)
                    return val(a) > val(b);
                if (c.sort == 1)
                    return e.it[a].rarity > e.it[b].rarity;
                return std::strcmp(e.it[a].name, e.it[b].name) < 0;
            };
            while (j >= 0 && before(k, ord[j])) {
                ord[j + 1] = ord[j];
                j--;
            }
            ord[j + 1] = k;
        }
    }
    int maxl = c.lines < 1 ? 1 : c.lines > world_lines ? world_lines : c.lines;
    bool compact = !single && c.compact > 0 && e.n_items > c.compact;
    int shown = compact ? 0 : cnt < maxl ? cnt : maxl;
    long long shown_total = 0;
    for (int k = 0; k < shown; k++) {
        int i = ord[k];
        const world_item& it = e.it[i];
        long long v = val(i);
        shown_total += v;
        wl_line L{};
        L.dot = g.dot;
        L.dot_col = c.rare_col[it.rarity < 0 ? 0 : it.rarity > 6 ? 6 : it.rarity];
        if (L.dot)
            L.w += sz * 0.7f;
        if (on(ws_name, g.name.on))
            seg(L, it.name, ink(g.name, it.rarity, v));
        if (on(ws_count, g.count.on))
            seg(L, q.cnt[i], world_color(c, g.count, it.rarity, e.role, v));
        if (g.ammo.on)
            seg(L, q.amm[i], world_color(c, g.ammo, it.rarity, e.role, v));
        if (on(ws_price, g.price.on))
            seg(L, q.prc[i], world_color(c, g.price, it.rarity, e.role, v));
        if (single)
            extras(L, true, true);
        push(L);
    }
    int hidden = e.n_items - shown;
    if (c.tail && !single && hidden > 0 && (g.contents || compact)) {
        char tl[40];
        char pr[20]{};
        long long rest = (long long)e.total - shown_total;
        if (rest > 0)
            price_fmt(pr, sizeof pr, rest, c.fmt);
        std::snprintf(tl, sizeof tl, "+%d more %s", hidden, pr);
        wl_line L{};
        seg(L, tl, c.tag_col[5]);
        push(L);
    }
    p.h = (float)p.n * (sz + (float)c.spacing);
}

#include "world_inv.h"
#include "offsets-load/offsets_load.h"
#include "driver-read/driver_read.h"
#include "chain-read/chain_read.h"
#include "dict-scan/dict_scan.h"
#include "inv-read/inv_read.h"
#include "id-text/id_text.h"
#include "str-read/str_read.h"
#include "unpack-slot/unpack_slot.h"
#include "item-desc/item_desc.h"
#include "item-price/item_price.h"
#include <algorithm>
#include <cstdio>
#include <cstring>

void world_inv(world_tab& t, const world_ctx& x)
{
    auto rdu = [&](std::uintptr_t a) {
        std::uintptr_t v = 0;
        if (a > 0xffff)
            driver_read(a, &v, 8);
        return v;
    };
    auto rdi = [&](std::uintptr_t a) {
        int v = 0;
        if (a > 0xffff)
            driver_read(a, &v, 4);
        return v;
    };
    auto prim = [&](std::uintptr_t obj, std::uintptr_t o) -> std::uintptr_t {
        std::uintptr_t pd = rdu(rdu(obj + o) + off::pm_data);
        return pd > 0xffff ? pd + off::prim_value : 0;
    };
    auto find = [&](int d, int key) -> std::uintptr_t {
        const wmap& m = t.map[d - wd_src_n];
        for (int i = 0; i < m.n; i++)
            if (m.key[i] == key)
                return m.val[i];
        return 0;
    };
    auto map_of = [](const went& e) -> int {
        switch (e.kind) {
        case wk_container: return wd_cinv;
        case wk_bag: return wd_loot_inv;
        case wk_vloot: return wd_vloot_inv;
        case wk_vehicle: return wd_vtrunk;
        case wk_furn: return wd_furn_inv;
        case wk_bloot: return wd_bloot_inv;
        case wk_storage: return e.sub ? wd_plot_inv : wd_storage_inv;
        }
        return -1;
    };
    auto key_of = [](const went& e) {
        return e.kind == wk_vehicle ? e.id + 1 : e.inv_key;
    };
    auto detach = [&](went& e) {
        for (int k = 0; k < e.nic; k++) {
            if (e.ic[k] >= 0)
                t.pool_used[e.ic[k]] = false;
            e.ic[k] = -1;
        }
        e.nic = 0;
        if (e.si >= 0)
            t.sum_used[e.si] = false;
        e.si = -1;
        e.invm = 0;
        e.inv_retry = 0;
    };
    auto attach = [&](went& e) -> bool {
        int md = map_of(e);
        if (md < 0)
            return false;
        std::uintptr_t invm = find(md, key_of(e));
        if (!invm)
            return false;
        std::uintptr_t invs[4] = {};
        int ni = 0;
        char own[40]{};
        auto nick = [&](std::uintptr_t o) {
            std::uintptr_t a = prim(invm, o);
            str_read(a ? rdu(a) : 0, own, 40);
        };
        auto pages = [&](std::uintptr_t po) {
            std::uintptr_t pm = rdu(invm + po);
            std::uintptr_t d = pm ? rdu(pm + off::ipm_inv) : 0;
            int pk[8];
            std::uintptr_t pv[8];
            int pn = dict_scan(d, pk, pv, 8);
            for (int i = 0; i < pn && ni < 4; i++)
                invs[ni++] = pv[i];
        };
        switch (e.kind) {
        case wk_container:
            invs[ni++] = rdu(invm + off::cinv_inventory);
            break;
        case wk_bag:
            invs[ni++] = rdu(invm + off::li_inv);
            nick(off::li_name);
            break;
        case wk_vloot:
            invs[ni++] = rdu(invm + off::vli_inv);
            nick(off::vli_nick);
            break;
        case wk_vehicle:
            invs[ni++] = rdu(invm + off::vt_inv);
            nick(off::vt_nick);
            break;
        case wk_furn:
            pages(off::fli_pages);
            nick(off::fli_name);
            break;
        case wk_bloot: {
            pages(off::bli_pages);
            nick(off::bli_nick);
            char nm[40];
            if (id_text(rdu(invm + off::bli_desc), nm, 40))
                std::memcpy(e.title, nm, 40);
            break;
        }
        case wk_storage:
            invs[ni++] = rdu(invm + (e.sub ? off::pci_inv : off::sbi_inv));
            break;
        }
        int si = -1;
        for (int i = 0; i < wsum_n; i++) {
            if (!t.sum_used[i]) {
                si = i;
                break;
            }
        }
        if (si < 0)
            return false;
        int opened = 0;
        int ic[4] = { -1, -1, -1, -1 };
        for (int k = 0; k < ni; k++) {
            if (invs[k] < 0x10000)
                continue;
            int p = -1;
            for (int i = 0; i < wpool_n; i++) {
                if (!t.pool_used[i]) {
                    p = i;
                    break;
                }
            }
            if (p < 0)
                break;
            t.pool[p].inv = invs[k];
            if (!inv_open(t.pool[p]))
                continue;
            t.pool_used[p] = true;
            ic[opened++] = p;
        }
        if (!opened)
            return false;
        t.sum_used[si] = true;
        std::memset(&t.sums[si], 0, sizeof(wsum));
        e.si = si;
        e.nic = opened;
        for (int k = 0; k < 4; k++)
            e.ic[k] = ic[k];
        e.invm = invm;
        e.inv_ver = t.map[md - wd_src_n].ver;
        if (own[0]) {
            std::memcpy(e.owner, own, 32);
            e.owner[31] = 0;
        }
        inv_cache* one[4];
        for (int k = 0; k < opened; k++)
            one[k] = &t.pool[ic[k]];
        inv_read(one, opened);
        e.dver++;
        return true;
    };
    auto decode = [&](went& e) {
        struct tmp {
            world_item it;
            long long tot;
        };
        static tmp all[768];
        int na = 0;
        int cnt = 0;
        long long total = 0;
        bool any_raw = false;
        for (int c = 0; c < e.nic; c++) {
            const inv_cache& q = t.pool[e.ic[c]];
            for (int j = 0; j < q.n; j++) {
                int raw = q.raw[j];
                if (!raw)
                    continue;
                any_raw = true;
                int idx = -1;
                int pay = 0;
                int dur = 0;
                std::uintptr_t d = 0;
                if (!unpack_slot(x.ga, raw, idx, pay, &dur) || idx < 0 || !item_desc(x.ga, idx, d))
                    continue;
                const item_inf* f = item_price(d);
                if (!f)
                    continue;
                tmp w{};
                std::snprintf(w.it.name, sizeof w.it.name, "%s", f->name);
                bool weapon = f->type == 3 || f->type == 6 || f->type == 13 || f->type == 14;
                w.it.type = f->type;
                w.it.rarity = f->rarity;
                w.it.count = f->type == 15 ? pay : f->stack ? (pay > 0 ? pay : 1) : 1;
                w.it.unit = f->type == 15 ? 1 : f->unit;
                w.it.ammo = weapon ? pay : -1;
                int pct = f->dur_max > 0 ? dur * 100 / f->dur_max : -1;
                w.it.dur = pct > 100 ? 100 : pct;
                w.tot = (long long)w.it.unit * w.it.count;
                cnt++;
                total += w.tot;
                if (na < 768)
                    all[na++] = w;
            }
        }
        std::sort(all, all + na, [](const tmp& a, const tmp& b) { return a.tot > b.tot; });
        wsum& s = t.sums[e.si];
        if (!any_raw && s.count > 0)
            return;
        s.n = na < world_lines ? na : world_lines;
        for (int i = 0; i < s.n; i++)
            s.it[i] = all[i].it;
        s.count = cnt;
        s.total = total > 2000000000ll ? 2000000000 : (int)total;
        e.dver++;
    };
    auto shelf = [&](went& e) {
        std::uintptr_t cim = rdu(e.m + off::sh_cargo);
        std::uintptr_t sd = cim ? rdu(cim + off::cim_slots) : 0;
        int k[64];
        std::uintptr_t v[64];
        int n = dict_scan(sd, k, v, 64);
        if (n < 0)
            return;
        if (e.si < 0) {
            for (int i = 0; i < wsum_n; i++) {
                if (!t.sum_used[i]) {
                    t.sum_used[i] = true;
                    std::memset(&t.sums[i], 0, sizeof(wsum));
                    e.si = i;
                    break;
                }
            }
            if (e.si < 0)
                return;
        }
        wsum& s = t.sums[e.si];
        s.n = 0;
        s.count = 0;
        s.total = 0;
        if (n > 0) {
            static const std::uintptr_t offs[3] = { off::cis_cargo, off::cd_desc, off::prim_value };
            unsigned char out[64 * 8];
            if (chain_read(v, n, offs, 3, 8, out)) {
                for (int i = 0; i < n; i++) {
                    std::uintptr_t cd = 0;
                    std::memcpy(&cd, out + i * 8, 8);
                    char nm[40];
                    if (cd < 0x10000 || !id_text(cd, nm, 40))
                        continue;
                    s.count++;
                    if (s.n >= world_lines)
                        continue;
                    world_item& it = s.it[s.n++];
                    std::memset(&it, 0, sizeof it);
                    std::snprintf(it.name, sizeof it.name, "%s", nm);
                    it.count = 1;
                    it.rarity = rdi(cd + off::cdsc_rare);
                    it.type = -1;
                    it.ammo = -1;
                    it.dur = -1;
                }
            }
        }
        e.dver++;
    };

    int attaches = 24;
    inv_cache* qs[wpool_n];
    int nq = 0;
    int seen = 0;
    for (int ni = 0; ni < (int)t.nearby.size(); ni++) {
        if (seen >= 24)
            break;
        seen++;
        went& e = t.e[t.nearby[ni]];
        if (e.stage < 2)
            continue;
        if (e.kind == wk_shelf) {
            if (t.tick % 12 == 0 || e.si < 0)
                shelf(e);
            continue;
        }
        int md = map_of(e);
        if (md < 0)
            continue;
        if (e.nic > 0 && e.inv_ver != t.map[md - wd_src_n].ver) {
            std::uintptr_t cur = find(md, key_of(e));
            if (cur != e.invm)
                detach(e);
            else
                e.inv_ver = t.map[md - wd_src_n].ver;
        }
        if (e.nic == 0) {
            if (attaches > 0 && x.ms >= e.inv_retry && (e.kind == wk_vehicle || e.inv_key != 0)) {
                attaches--;
                if (!attach(e))
                    e.inv_retry = x.ms + 1000;
            }
        }
        for (int k = 0; k < e.nic; k++)
            if (nq < wpool_n)
                qs[nq++] = &t.pool[e.ic[k]];
    }
    if (nq && t.tick % 3 == 0)
        inv_read(qs, nq);
    for (int ni = 0; ni < (int)t.nearby.size(); ni++) {
        went& e = t.e[t.nearby[ni]];
        if (e.nic == 0 || e.si < 0)
            continue;
        bool fresh = false;
        for (int k = 0; k < e.nic; k++) {
            if (t.pool[e.ic[k]].fresh) {
                fresh = true;
                t.pool[e.ic[k]].fresh = 0;
            }
        }
        if (fresh)
            decode(e);
    }
    if (x.ms - t.clean_ms >= 1000) {
        t.clean_ms = x.ms;
        for (went& e : t.e)
            if ((e.nic > 0 || e.si >= 0) && x.ms - e.near_ms > 5000)
                detach(e);
    }
}

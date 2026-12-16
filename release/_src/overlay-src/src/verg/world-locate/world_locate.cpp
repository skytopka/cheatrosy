#include "world_locate.h"
#include "offsets-load/offsets_load.h"
#include "chain-read/chain_read.h"
#include <cmath>
#include <cstring>
#include <initializer_list>

void world_locate(world_tab& t, const world_ctx& x)
{
    auto finite3 = [](const float* p) {
        for (int i = 0; i < 3; i++)
            if (!std::isfinite(p[i]) || p[i] > 100000.f || p[i] < -100000.f)
                return false;
        return !(p[0] == 0.f && p[1] == 0.f && p[2] == 0.f);
    };
    auto chain = [&](const std::uintptr_t* base, int n, std::initializer_list<std::uintptr_t> offs, int size, unsigned char* out) {
        std::uintptr_t o[6];
        int len = 0;
        for (std::uintptr_t v : offs)
            o[len++] = v;
        return chain_read(base, n, o, len, size, out);
    };
    auto u64 = [](const unsigned char* b, int i) {
        std::uintptr_t v = 0;
        std::memcpy(&v, b + i * 8, 8);
        return v;
    };
    int budget = 80;
    for (int kind = 0; kind < wk_n && budget > 0; kind++) {
        int kind_lim = kind == wk_container ? 16 : 40;
        for (int sub = 0; sub < 2 && budget > 0; sub++) {
            int idx[256];
            int n = 0;
            int room = budget < kind_lim ? budget : kind_lim;
            for (int i = 0; i < (int)t.e.size() && n < room; i++) {
                const went& e = t.e[i];
                if (e.kind == kind && e.sub == sub && e.stage == 0 && x.ms >= e.retry)
                    idx[n++] = i;
            }
            if (!n)
                continue;
            budget -= n;
            std::uintptr_t m[256];
            std::uintptr_t d[256];
            std::uintptr_t q[256];
            unsigned char b1[256 * 16];
            unsigned char b2[256 * 16];
            unsigned char b3[256 * 16];
            unsigned char bc[256 * 8];
            float pos[256][3];
            bool ok[256];
            for (int i = 0; i < n; i++) {
                m[i] = t.e[idx[i]].m;
                d[i] = 0;
                q[i] = 0;
                ok[i] = false;
                pos[i][0] = pos[i][1] = pos[i][2] = 0.f;
            }
            if (!chain(m, n, { 0 }, 8, bc)) {
                for (int i = 0; i < n; i++)
                    t.e[idx[i]].retry = x.ms + 800;
                continue;
            }
            auto f3 = [&](const unsigned char* b, int i, float* p) {
                std::memcpy(p, b + i * 12, 12);
            };
            bool good = true;
            if (kind == wk_loot) {
                if (sub == 0) {
                    good = chain(m, n, { off::slo_desc }, 8, b1);
                    for (int i = 0; i < n; i++)
                        d[i] = u64(b1, i);
                    good = good && chain(d, n, { off::slod_pos }, 12, b2);
                } else {
                    good = chain(m, n, { off::rlo_desc }, 8, b1);
                    for (int i = 0; i < n; i++)
                        d[i] = u64(b1, i);
                    good = good && chain(d, n, { off::rlod_pos }, 12, b2);
                }
                for (int i = 0; good && i < n; i++)
                    f3(b2, i, pos[i]);
            } else if (kind == wk_container) {
                good = chain(m, n, { off::c_desc }, 8, b1);
                for (int i = 0; i < n; i++)
                    d[i] = u64(b1, i);
                good = good && chain(m, n, { off::c_pos, 0x10 }, 12, b2) && chain(d, n, { off::lcd_pos }, 12, b3);
                for (int i = 0; good && i < n; i++) {
                    f3(b2, i, pos[i]);
                    if (!finite3(pos[i]))
                        f3(b3, i, pos[i]);
                }
            } else if (kind == wk_event || kind == wk_cash || kind == wk_safe) {
                std::uintptr_t doff = kind == wk_event ? 0x20 : kind == wk_cash ? 0x18 : 0x28;
                std::uintptr_t poff = kind == wk_safe ? 0x14 : 0x24;
                good = chain(m, n, { doff }, 8, b1);
                for (int i = 0; i < n; i++)
                    d[i] = u64(b1, i);
                good = good && chain(d, n, { poff }, 12, b2);
                for (int i = 0; good && i < n; i++)
                    f3(b2, i, pos[i]);
            } else if (kind == wk_cargo || kind == wk_grenade || kind == wk_vehicle) {
                std::uintptr_t poff = kind == wk_cargo ? 0x10 : 0x18;
                if (kind == wk_vehicle) {
                    good = chain(m, n, { off::veh_transform, 0x10 }, 8, b3);
                } else {
                    std::uintptr_t doff = kind == wk_cargo ? 0x28 : 0x18;
                    std::uintptr_t qoff = kind == wk_cargo ? 0x38 : 0x30;
                    good = chain(m, n, { doff }, 8, b1) && chain(m, n, { qoff }, 8, b3);
                    for (int i = 0; good && i < n; i++)
                        d[i] = u64(b1, i);
                }
                for (int i = 0; good && i < n; i++)
                    q[i] = u64(b3, i);
                good = good && chain(q, n, { poff }, 12, b2);
                for (int i = 0; good && i < n; i++) {
                    f3(b2, i, pos[i]);
                    if (q[i] > 0xffff) {
                        went& e = t.e[idx[i]];
                        e.a[0] = q[i] + poff;
                        e.as[0] = 12;
                    }
                }
            } else if (kind == wk_bag || kind == wk_vloot || kind == wk_furn) {
                std::uintptr_t o1 = kind == wk_bag ? off::loot_tr : kind == wk_vloot ? off::vl_tr : off::fl_pos;
                const std::uintptr_t ax[3] = { kind == wk_furn ? off::sp_x : off::tr_x, kind == wk_furn ? off::sp_y : off::tr_y, kind == wk_furn ? off::sp_z : off::tr_z };
                std::uintptr_t pp[3][256];
                unsigned char bf[3][256 * 4];
                for (int a = 0; good && a < 3; a++) {
                    good = chain(m, n, { o1, ax[a] }, 8, b1);
                    for (int i = 0; i < n; i++)
                        pp[a][i] = u64(b1, i);
                    good = good && chain(pp[a], n, { off::prim_value }, 4, bf[a]);
                }
                for (int i = 0; good && i < n; i++) {
                    went& e = t.e[idx[i]];
                    for (int a = 0; a < 3; a++) {
                        std::memcpy(&pos[i][a], bf[a] + i * 4, 4);
                        if (pp[a][i] > 0xffff) {
                            e.a[a] = pp[a][i] + off::prim_value;
                            e.as[a] = 4;
                        }
                    }
                }
            } else if (kind == wk_bloot) {
                std::uintptr_t ids[256];
                unsigned char bk[256 * 4];
                good = chain(m, n, { off::bl_desc }, 8, b1);
                for (int i = 0; i < n; i++)
                    d[i] = u64(b1, i);
                good = good && chain(d, n, { off::blod_pos }, 12, b2) && chain(d, n, { off::blod_ids }, 8, b3);
                for (int i = 0; i < n; i++)
                    ids[i] = u64(b3, i);
                good = good && chain(ids, n, { off::blei_inv }, 4, bk);
                for (int i = 0; good && i < n; i++) {
                    f3(b2, i, pos[i]);
                    std::memcpy(&t.e[idx[i]].inv_key, bk + i * 4, 4);
                }
            } else if (kind == wk_storage) {
                if (sub == 0) {
                    good = chain(m, n, { off::sb_desc, off::dm_value }, 8, b1);
                    for (int i = 0; i < n; i++)
                        d[i] = u64(b1, i);
                    good = good && chain(d, n, { off::lsd_pos }, 12, b2);
                } else {
                    good = chain(m, n, { off::pc_pos, 0x10 }, 12, b2);
                }
                for (int i = 0; good && i < n; i++)
                    f3(b2, i, pos[i]);
            } else if (kind == wk_shelf) {
                good = chain(m, n, { off::sh_desc, off::dm_value }, 8, b1);
                for (int i = 0; i < n; i++)
                    d[i] = u64(b1, i);
                good = good && chain(d, n, { off::lshd_pos }, 12, b2);
                for (int i = 0; good && i < n; i++)
                    f3(b2, i, pos[i]);
            } else if (kind == wk_bcargo) {
                /* BuildingStaticCargoModel / BuildingRandomCargoModel both keep Description at +0x18 and Position at +0x24. */
                good = chain(m, n, { 0x18 }, 8, b1);
                for (int i = 0; i < n; i++)
                    d[i] = u64(b1, i);
                good = good && chain(d, n, { 0x24 }, 12, b2);
                for (int i = 0; good && i < n; i++)
                    f3(b2, i, pos[i]);
            } else if (kind == wk_laundry) {
                good = chain(m, n, { 0x20, off::dm_value }, 8, b1);
                for (int i = 0; i < n; i++)
                    d[i] = u64(b1, i);
                good = good && chain(d, n, { 0x20 }, 12, b2);
                for (int i = 0; good && i < n; i++)
                    f3(b2, i, pos[i]);
            }
            if (!good) {
                for (int i = 0; i < n; i++)
                    t.e[idx[i]].retry = x.ms + 800;
                continue;
            }
            for (int i = 0; i < n; i++) {
                went& e = t.e[idx[i]];
                e.cls = u64(bc, i);
                e.desc = d[i];
                if (e.kind != wk_vehicle && e.kind != wk_bag && e.kind != wk_vloot && e.kind != wk_furn && e.kind != wk_cargo && e.kind != wk_grenade) {
                    for (int a = 0; a < 8; a++) {
                        e.a[a] = 0;
                        e.as[a] = 0;
                    }
                }
                if (!e.cls || !finite3(pos[i])) {
                    e.tries++;
                    e.retry = x.ms + 2000;
                    continue;
                }
                e.p[0] = pos[i][0];
                e.p[1] = pos[i][1];
                e.p[2] = pos[i][2];
                e.stage = 1;
                e.tries = 0;
            }
        }
    }
}

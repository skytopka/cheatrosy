#include "esp_reader.h"
#include "esp-cache/esp_cache.h"
#include "esp-resolver/esp_resolver.h"
#include "offsets-load/offsets_load.h"
#include "driver-read-scatter/driver_read_scatter.h"
#include "comm-init/comm_init.h"
#include "esp-cam-get/esp_cam_get.h"
#include "flag-read/flag_read.h"
#include "dict-find/dict_find.h"
#include "driver-read/driver_read.h"
#include "diag-hitch/diag_hitch.h"
#include <Windows.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

int esp_reader(esp_state& s, esp_frame& fr)
{
    std::vector<drv_span>& sp = s.sp;
    std::vector<unsigned char>& buf = s.buf;
    unsigned used = 0;
    sp.clear();
    auto add = [&](std::uintptr_t a, unsigned n) {
        unsigned at = (used + 7) & ~7u;
        if (a < 0x10000 || at + n > buf.size())
            return -1;
        sp.push_back({ a, n, at });
        used = at + n;
        return (int)at;
    };
    auto u64 = [&](int o) {
        std::uint64_t v = 0;
        if (o >= 0)
            std::memcpy(&v, buf.data() + o, 8);
        return v;
    };
    auto f3 = [&](int o, float* d) {
        if (o < 0) {
            d[0] = d[1] = d[2] = 0.f;
            return;
        }
        std::memcpy(d, buf.data() + o, 12);
    };
    auto d2 = [](const float* a, const float* b) {
        float dx = a[0] - b[0], dy = a[1] - b[1], dz = a[2] - b[2];
        return dx * dx + dy * dy + dz * dz;
    };
    auto finite3 = [](const float* p) {
        for (int i = 0; i < 3; i++)
            if (!std::isfinite(p[i]) || p[i] > 100000.f || p[i] < -100000.f)
                return false;
        return true;
    };

    int o_bat = add(s.battle, 8);
    int o_bcam = add(s.battle + off::battle_camera, 8);
    int o_dict = add(s.dict + off::dict_entries, 24);
    int o_views = s.views ? add(s.views + off::dict_entries, 24) : -1;
    int o_sd = s.sdict ? add(s.sdict + off::dict_entries, 24) : -1;
    int o_f[48];
    int o_c[48];
    int o_l[48];
    int o_sm[48];
    bool behind[48]{};
    esp_cam_sample cs{};
    bool have_cs = esp_cam_get(cs);
    for (int i = 0; i < s.n; i++) {
        esp_cent& e = s.e[i];
        esp_set& h = e.hs;
        bool lazy = false;
        if (have_cs && (e.lpos[0] != 0.f || e.lpos[1] != 0.f || e.lpos[2] != 0.f)) {
            float rx = e.lpos[0] - cs.cam[0], ry = e.lpos[1] - cs.cam[1], rz = e.lpos[2] - cs.cam[2];
            float ahead = rx * cs.fwd[0] + ry * cs.fwd[1] + rz * cs.fwd[2];
            if (ahead < 0.f)
                behind[i] = true;
            else if (e.lmask) {
                float dd = rx * rx + ry * ry + rz * rz;
                int div = dd > 3600.f ? 3 : 1;
                e.skip++;
                lazy = div > 1 && (e.skip % div) != 0;
            }
        }
        if (behind[i])
            lazy = true;
        e.lazy = lazy;
        o_f[i] = add(e.prim + off::prim_value, 12);
        o_c[i] = h.mask && !lazy ? add(h.cnat + off::tr_hier, 16) : -1;
        o_l[i] = h.mask && !lazy ? add(h.hier + off::hier_list, 8) : -1;
        o_sm[i] = e.set_move ? add(e.set_move + off::set_move_x, 0x20) : -1;
        for (int k = 0; k < h.cn; k++)
            h.at[k] = -1;
        if (lazy || !h.list || !h.cn)
            continue;
        int from = 0;
        for (int k = 0; k < h.cn; k++) {
            if (k + 1 < h.cn && h.node[k + 1] - h.node[k] <= 16)
                continue;
            int lo = h.node[from];
            int hi = h.node[k];
            int o = add(h.list + (std::uintptr_t)lo * off::trs_size, (unsigned)((hi - lo + 1) * off::trs_size));
            for (int j = from; j <= k; j++)
                h.at[j] = o < 0 ? -1 : o + (h.node[j] - lo) * (int)off::trs_size;
            from = k + 1;
        }
    }
    std::uintptr_t cam_obj = g_cam_obj.load();
    std::uintptr_t fov_obj = g_cam_fov_obj.load();
    int o_cam = cam_obj ? add(cam_obj + off::cam_pos, 0x50) : -1;
    int o_fov = fov_obj ? add(fov_obj, 4) : -1;

    bool rd_ok = false;
    if (!sp.empty()) {
        std::memset(buf.data(), 0, used);
        LARGE_INTEGER freq, t0, t1;
        QueryPerformanceFrequency(&freq);
        QueryPerformanceCounter(&t0);
        rd_ok = driver_read_scatter(sp.data(), sp.size(), buf.data(), buf.size(), true);
        QueryPerformanceCounter(&t1);
        if (freq.QuadPart) {
            int us = (int)(((t1.QuadPart - t0.QuadPart) * 1000000ll) / freq.QuadPart);
            g_read_us.store(us);
            if (us > g_diag[dg_scatter].load())
                g_diag[dg_scatter].store(us);
            static long long scatter_sum = 0;
            static int scatter_n = 0;
            scatter_sum += us;
            if (++scatter_n >= 1000) {
                g_drv_wait_us.store((int)(scatter_sum / scatter_n));
                scatter_sum = 0;
                scatter_n = 0;
            }
        }
    }
    if (!rd_ok)
        return 0;

    std::uint64_t cls = u64(o_bat);
    if (!cls)
        return 0;
    if (cls != s.klass) {
        if (++s.bad < 25)
            return 0;
        g_diag[dg_why].store(2);
        return -1;
    }
    s.bad = 0;
    std::uintptr_t cam = u64(o_bcam);
    if (!cam)
        return 0;
    if (cam != s.cam) {
        s.cam = cam;
        s.ok = 0;
    }
    g_cam_obj.store(s.cam);

    if (o_dict < 0 || std::memcmp(buf.data() + o_dict, s.d_hdr, 24))
        s.ok = 0;
    bool vchg = (o_views >= 0 && std::memcmp(buf.data() + o_views, s.v_hdr, 24))
        || (o_sd >= 0 && std::memcmp(buf.data() + o_sd, s.n_hdr, 24));

    s.miss = vchg;
    int bone_ok[48]{};
    for (int i = 0; i < s.n; i++) {
        esp_cent& e = s.e[i];
        bone_ok[i] = 0;
        if (o_c[i] >= 0) {
            esp_th th;
            std::memcpy(&th, buf.data() + o_c[i], sizeof th);
            if (th.hier != e.hs.hier || th.idx != e.hs.cidx) {
                e.view = 0;
                s.ok = 0;
                for (int k = 0; k < e.hs.cn; k++)
                    e.hs.at[k] = -1;
                o_l[i] = -1;
            }
        }
        if (o_l[i] >= 0) {
            std::uintptr_t seen = u64(o_l[i]);
            if (!e.hs.list || seen != e.hs.list) {
                if (e.hs.list && seen != e.hs.list)
                    s.ok = 0;
                for (int k = 0; k < e.hs.cn; k++)
                    e.hs.at[k] = -1;
            } else {
                bone_ok[i] = 1;
            }
        }
        if (!e.view || (!e.hs.mask && e.tries < esp_tries_max) || !e.name[0])
            s.miss = 1;
    }

    auto unit3 = [](const float* p) {
        float len = p[0] * p[0] + p[1] * p[1] + p[2] * p[2];
        return len >= 0.25f && len <= 4.f;
    };
    if (o_cam < 0 || cam_obj != s.cam)
        return 0;
    esp_cam_sample shot{};
    std::memcpy(shot.cam, buf.data() + o_cam, sizeof shot.cam);
    std::memcpy(shot.fwd, buf.data() + o_cam + (off::cam_fwd - off::cam_pos), sizeof shot.fwd);
    std::memcpy(shot.right, buf.data() + o_cam + (off::cam_right - off::cam_pos), sizeof shot.right);
    std::memcpy(shot.up, buf.data() + o_cam + (off::cam_up - off::cam_pos), sizeof shot.up);
    if (!finite3(shot.cam) || !finite3(shot.fwd) || !finite3(shot.right) || !finite3(shot.up)
        || !unit3(shot.fwd) || !unit3(shot.right) || !unit3(shot.up))
        return 0;
    static float fov = 60.f;
    if (o_fov >= 0) {
        float f = 0.f;
        std::memcpy(&f, buf.data() + o_fov, sizeof f);
        if (std::isfinite(f) && f >= 5.f && f <= 170.f)
            fov = f;
    }
    shot.fov = fov;

    std::uintptr_t models[48]{};
    unsigned flg[48]{};
    for (int i = 0; i < s.n; i++)
        models[i] = s.e[i].model;
    flag_read(models, s.n, flg);

    auto wpos = [&](const esp_set& h, int b, float* o) {
        float m[12];
        int sl = h.bn[b];
        if (h.at[sl] < 0)
            return false;
        std::memcpy(m, buf.data() + h.at[sl], sizeof m);
        float p[3] = { m[0], m[1], m[2] };
        for (int k = h.par[sl]; k >= 0; k = h.par[k]) {
            if (h.at[k] < 0)
                return false;
            std::memcpy(m, buf.data() + h.at[k], sizeof m);
            float v[3] = { p[0] * m[8], p[1] * m[9], p[2] * m[10] };
            float tx = 2.f * (m[5] * v[2] - m[6] * v[1]);
            float ty = 2.f * (m[6] * v[0] - m[4] * v[2]);
            float tz = 2.f * (m[4] * v[1] - m[5] * v[0]);
            p[0] = v[0] + m[7] * tx + (m[5] * tz - m[6] * ty) + m[0];
            p[1] = v[1] + m[7] * ty + (m[6] * tx - m[4] * tz) + m[1];
            p[2] = v[2] + m[7] * tz + (m[4] * ty - m[5] * tx) + m[2];
        }
        o[0] = p[0];
        o[1] = p[1];
        o[2] = p[2];
        return finite3(o);
    };

    fr = {};
    LARGE_INTEGER pc{};
    QueryPerformanceCounter(&pc);
    fr.qpc = pc.QuadPart;
    std::memcpy(fr.cam, shot.cam, sizeof fr.cam);
    std::memcpy(fr.fwd, shot.fwd, sizeof fr.fwd);
    std::memcpy(fr.right, shot.right, sizeof fr.right);
    std::memcpy(fr.up, shot.up, sizeof fr.up);
    fr.fov = shot.fov;
    fr.raw = s.raw;
    fr.upd = s.updater != 0;
    std::uint64_t now = GetTickCount64();
    for (int i = 0; i < s.n; i++) {
        esp_cent& e = s.e[i];
        const esp_set& h = e.hs;
        fr.nview += e.view != 0;
        fr.nset += h.mask != 0;
        fr.nname += e.name[0] != 0;

        if (s.self > 0 && e.id == s.self)
            continue;
        float rep[3];
        f3(o_f[i], rep);
        bool rep_ok = finite3(rep) && !(rep[0] == 0.f && rep[1] == 0.f && rep[2] == 0.f);
        float sm[3]{};
        bool sm_ok = false;
        if (o_sm[i] >= 0) {
            f3(o_sm[i], sm);
            sm_ok = finite3(sm) && !(sm[0] == 0.f && sm[1] == 0.f && sm[2] == 0.f);
        }
        if (fr.n == 48)
            continue;

        float root[3]{};
        bool root_ok = bone_ok[i] && (h.mask & 1) && wpos(h, 0, root);
        bool bones = bone_ok[i] && ((h.mask & ~1u) != 0);
        bool in_veh = (flg[i] & fl_vehicle) != 0;

        float feet[3];
        if (in_veh && root_ok && finite3(root)) {
            feet[0] = root[0];
            feet[1] = root[1];
            feet[2] = root[2];
        } else if (sm_ok && rep_ok && d2(sm, rep) > 9.f && root_ok && d2(root, rep) < d2(root, sm)) {
            feet[0] = rep[0];
            feet[1] = rep[1];
            feet[2] = rep[2];
        } else if (sm_ok) {
            feet[0] = sm[0];
            feet[1] = sm[1];
            feet[2] = sm[2];
        } else if (rep_ok) {
            feet[0] = rep[0];
            feet[1] = rep[1];
            feet[2] = rep[2];
        } else if (root_ok && finite3(root)) {
            feet[0] = root[0];
            feet[1] = root[1];
            feet[2] = root[2];
        } else {
            continue;
        }
        if (root_ok && d2(root, feet) > (in_veh ? 2500.f : 9.f))
            root_ok = false;

        if (behind[i]) {
            e.lpos[0] = feet[0];
            e.lpos[1] = feet[1];
            e.lpos[2] = feet[2];
            if (fr.n < 48) {
                esp_ent& o = fr.e[fr.n];
                o = {};
                o.fx = feet[0];
                o.fy = feet[1];
                o.fz = feet[2];
                o.hx = feet[0];
                o.hy = feet[1] + e.tall;
                o.hz = feet[2];
                std::memcpy(o.name, e.name, sizeof o.name);
                std::memcpy(o.item, e.item, sizeof o.item);
                o.role = e.role;
                o.id = e.id;
                o.flags = flg[i];
                o.src = 8;
                fr.n++;
            }
            continue;
        }

        esp_ent& o = fr.e[fr.n];
        o.fx = feet[0];
        o.fy = feet[1];
        o.fz = feet[2];
        e.lpos[0] = feet[0];
        e.lpos[1] = feet[1];
        e.lpos[2] = feet[2];
        std::memcpy(o.name, e.name, sizeof o.name);
        std::memcpy(o.item, e.item, sizeof o.item);
        o.role = e.role;
        std::memcpy(o.rep, rep, sizeof rep);
        std::memcpy(o.sm, sm, sizeof sm);
        std::memcpy(o.root, root, sizeof root);
        if (o_sm[i] >= 0)
            std::memcpy(&o.ts, buf.data() + o_sm[i] + 0x18, 8);
        o.id = e.id;
        o.flags = flg[i];
        o.src = (unsigned)rep_ok | (unsigned)sm_ok << 1 | (unsigned)root_ok << 2;
        int nb = 0;
        if (e.lazy || (!bones && e.lmask)) {
            bool lsk_near = false;
            if ((e.lmask >> 1) & 1)
                lsk_near = d2(e.lsk[1], feet) <= 9.f;
            else if ((e.lmask >> 4) & 1)
                lsk_near = d2(e.lsk[4], feet) <= 9.f;
            if (lsk_near && (e.lazy || ++e.stale <= 5)) {
                std::memcpy(o.sk, e.lsk, sizeof o.sk);
                o.mask = e.lmask;
                for (int k = 0; k < 19; k++)
                    nb += (o.mask >> k) & 1;
            } else {
                e.lmask = 0;
                std::memset(e.hmask, 0, sizeof e.hmask);
                if (!lsk_near && e.stale > 5) {
                    e.view = 0;
                    e.hs = {};
                    s.ok = 0;
                }
            }
        } else if (bones) {
            e.hmask[e.hi] = 0;
            for (int k = 0; k < 19; k++) {
                float p[3];
                if (!((h.mask >> (k + 1)) & 1) || !wpos(h, k + 1, p) || d2(p, feet) > 9.f)
                    continue;
                std::memcpy(e.hist[e.hi][k], p, sizeof p);
                e.hmask[e.hi] |= 1u << k;
            }
            for (int k = 0; k < 19; k++) {
                float v[5][3];
                int n = 0;
                for (int j = 0; j < 5; j++) {
                    if ((e.hmask[j] >> k) & 1)
                        std::memcpy(v[n++], e.hist[j][k], sizeof v[0]);
                }
                if (n < 1)
                    continue;
                for (int c = 0; c < 3; c++) {
                    float t[5];
                    for (int j = 0; j < n; j++)
                        t[j] = v[j][c];
                    std::sort(t, t + n);
                    o.sk[k][c] = t[n / 2];
                }
                o.mask |= 1u << k;
                nb++;
            }
            e.hi = (e.hi + 1) % 5;
            if (o.mask) {
                std::memcpy(e.lsk, o.sk, sizeof e.lsk);
                e.lmask = o.mask;
                e.stale = 0;
            } else {
                // Resolved transform hierarchy drifted >3m from live player position: force re-resolve
                std::memset(e.hmask, 0, sizeof e.hmask);
                e.lmask = 0;
                e.view = 0;
                e.hs = {};
                s.ok = 0;
            }
        }
        o.hx = feet[0];
        o.hy = feet[1] + e.tall;
        o.hz = feet[2];
        if ((o.flags & fl_knocked) && (o.mask & (1u << 4)) && (o.sk[4][1] - o.fy) > 1.05f)
            o.flags &= ~fl_knocked;
        if (fr.n == 0) {
            fr.pos[0] = feet[0];
            fr.pos[1] = feet[1];
            fr.pos[2] = feet[2];
            if (o.mask & (1u << 4))
                std::memcpy(fr.bone, o.sk[4], sizeof fr.bone);
            fr.bones = nb;
        }
        fr.n++;
    }

    if ((g_esp_friend.load() || g_aim_on.load()) && s.updater > 0xffff) {
        std::uintptr_t ug = off::updater_global ? off::updater_global : 0x78;
        std::uintptr_t gp = off::global_party ? off::global_party : 0xC8;
        std::uintptr_t cid = off::char_id ? off::char_id : 0x38;
        std::uintptr_t pv = off::prim_value ? off::prim_value : 0x18;
        std::uintptr_t sln = off::str_len ? off::str_len : 0x10;
        std::uintptr_t sch = off::str_chars ? off::str_chars : 0x14;
        std::uintptr_t global = 0;
        std::uintptr_t party = 0;
        if (driver_read(s.updater + ug, &global, 8) && global > 0xffff
            && driver_read(global + gp, &party, 8) && party > 0xffff) {
            int ids[16];
            char names[16][40];
            int n = 0;
            auto take = [&](std::uintptr_t dict) {
                std::uintptr_t entries = 0;
                int elen = 0;
                if (dict <= 0xffff || !driver_read(dict + off::dict_entries, &entries, 8) || entries <= 0xffff)
                    return;
                if (!driver_read(entries + 0x18, &elen, 4) || elen <= 0)
                    return;
                if (elen > 16)
                    elen = 16;
                for (int i = 0; i < elen && n < 16; i++) {
                    unsigned char en[32];
                    int h = 0;
                    std::uintptr_t member = 0;
                    if (off::entry_size < 24 || off::entry_size > 32)
                        return;
                    if (!driver_read(entries + off::arr_data + (std::uintptr_t)i * off::entry_size, en, off::entry_size))
                        continue;
                    std::memcpy(&h, en, 4);
                    std::memcpy(&member, en + off::entry_value, 8);
                    if (h < 0 || member <= 0xffff)
                        continue;
                    int id = 0;
                    std::uintptr_t info = 0;
                    std::uintptr_t ch = 0;
                    if (driver_read(member + 0x30, &info, 8) && info > 0xffff
                        && driver_read(info + 0x10, &ch, 8) && ch > 0xffff)
                        driver_read(ch + cid, &id, 4);
                    char nick[40];
                    nick[0] = 0;
                    std::uintptr_t data = 0;
                    std::uintptr_t prim = 0;
                    std::uintptr_t str = 0;
                    if (driver_read(member + 0x10, &data, 8) && data > 0xffff
                        && driver_read(data + 0x28, &prim, 8) && prim > 0xffff
                        && driver_read(prim + pv, &str, 8) && str > 0xffff) {
                        int len = 0;
                        if (driver_read(str + sln, &len, 4) && len > 0) {
                            if (len > 24)
                                len = 24;
                            wchar_t w[24];
                            if (driver_read(str + sch, w, (std::size_t)len * 2)) {
                                int wr = 0;
                                while (len > 0 && !(wr = WideCharToMultiByte(CP_UTF8, 0, w, len, nick, 39, nullptr, nullptr)))
                                    len--;
                                nick[wr] = 0;
                            }
                        }
                    }
                    if (id == s.self)
                        continue;
                    if (id <= 0 && !nick[0])
                        continue;
                    ids[n] = id;
                    std::memcpy(names[n], nick, 40);
                    n++;
                }
            };
            std::uintptr_t d0 = 0;
            std::uintptr_t d1 = 0;
            struct keep { int id; char name[40]; unsigned long long ms; int used; };
            static keep saved[16];
            static int sn = 0;
            static unsigned long long next_ms = 0;
            if (now >= next_ms) {
                next_ms = now + 300;
                driver_read(party + 0x28, &d0, 8);
                driver_read(party + (off::ui_party_members ? off::ui_party_members : 0x38), &d1, 8);
                take(d0);
                take(d1);
                for (int k = 0; k < n; k++) {
                    int at = -1;
                    int free_s = -1;
                    for (int s = 0; s < 16; s++) {
                        if (!saved[s].used) {
                            if (free_s < 0)
                                free_s = s;
                            continue;
                        }
                        if ((ids[k] > 0 && saved[s].id == ids[k]) || (names[k][0] && !std::strcmp(saved[s].name, names[k])))
                            at = s;
                    }
                    if (at < 0)
                        at = free_s;
                    if (at < 0)
                        continue;
                    saved[at].used = 1;
                    saved[at].ms = now;
                    if (ids[k] > 0)
                        saved[at].id = ids[k];
                    if (names[k][0])
                        std::memcpy(saved[at].name, names[k], 40);
                    if (at >= sn)
                        sn = at + 1;
                }
            }
            int live = 0;
            for (int s = 0; s < sn; s++) {
                if (!saved[s].used)
                    continue;
                if (now - saved[s].ms > 8000) {
                    saved[s].used = 0;
                    continue;
                }
                live++;
            }
            int out[16];
            int on = 0;
            auto add = [&](int id) {
                if (id <= 0 || on >= 16)
                    return;
                for (int i = 0; i < on; i++)
                    if (out[i] == id)
                        return;
                out[on++] = id;
            };
            struct pin { int id; unsigned long long ms; int used; };
            static pin held[48];
            auto hold = [&](int id) {
                if (id <= 0)
                    return;
                int free_s = -1;
                for (int i = 0; i < 48; i++) {
                    if (held[i].used && held[i].id == id) {
                        held[i].ms = now;
                        return;
                    }
                    if (free_s < 0 && !held[i].used)
                        free_s = i;
                }
                if (free_s < 0)
                    free_s = 0;
                held[free_s].used = 1;
                held[free_s].id = id;
                held[free_s].ms = now;
            };
            for (int k = 0; k < sn; k++) {
                if (saved[k].used)
                    add(saved[k].id);
            }
            int want = g_esp_friend.load();
            for (int i = 0; i < fr.n; i++) {
                int hit = 0;
                for (int k = 0; k < sn; k++) {
                    if (!saved[k].used)
                        continue;
                    if (saved[k].id > 0 && fr.e[i].id == saved[k].id)
                        hit = 1;
                    else if (saved[k].name[0] && fr.e[i].name[0] && !std::strcmp(fr.e[i].name, saved[k].name))
                        hit = 1;
                    if (hit)
                        break;
                }
                if (hit)
                    hold(fr.e[i].id);
                int stay = 0;
                for (int p = 0; p < 48; p++) {
                    if (held[p].used && held[p].id == fr.e[i].id && now - held[p].ms < 15000) {
                        stay = 1;
                        break;
                    }
                    if (held[p].used && now - held[p].ms >= 15000)
                        held[p].used = 0;
                }
                if (!hit && !stay)
                    continue;
                if (want)
                    fr.e[i].mate = 1;
                add(fr.e[i].id);
            }
            for (int i = 0; i < on; i++)
                g_party_id[i] = out[i];
            g_party_n.store(on);
        }
    }

    if (s.miss && now >= s.miss_t) {
        s.ok = 0;
        s.miss_t = now + 250;
    }
    return 1;
}

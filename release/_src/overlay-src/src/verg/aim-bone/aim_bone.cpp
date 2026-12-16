#include "aim_bone.h"
#include "esp-cache/esp_cache.h"
#include "esp-resolver/esp_resolver.h"
#include "esp-cam-get/esp_cam_get.h"
#include "esp-snap-get/esp_snap_get.h"
#include "offsets-load/offsets_load.h"
#include "driver-read/driver_read.h"
#include "driver-read-scatter/driver_read_scatter.h"
#include "flag-read/flag_read.h"
#include <Windows.h>
#include <TlHelp32.h>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>

std::atomic<int> g_aim_bone_mid{ 0 };
std::atomic<int> g_aim_bone_hold{ -1 };
std::atomic<int> g_aim_bone_pub{ 0 };
aim_bone_frame g_aim_bone_slot[3]{};

void aim_bone_start()
{
    static std::atomic<int> once{ 0 };
    if (once.exchange(1))
        return;
    HANDLE th = CreateThread(nullptr, 0, [](void*) -> DWORD {
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
        auto st = std::make_unique<esp_state>();
        esp_state& s = *st;
        s.buf.resize(0x100000);
        s.sbuf.resize(0x20000);
        s.sp.reserve(8192);
        HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
        if (!timer)
            timer = CreateWaitableTimerW(nullptr, FALSE, nullptr);
        auto pace = [&](int us) {
            if (!timer || us <= 0) {
                Sleep(1);
                return;
            }
            LARGE_INTEGER due{};
            due.QuadPart = -(long long)us * 10;
            if (!SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE)) {
                Sleep(1);
                return;
            }
            WaitForSingleObject(timer, 20);
        };
        auto rd = [](std::uintptr_t a, void* d, std::size_t n) {
            return a > 0xffff && driver_read(a, d, n);
        };
        auto rdu = [&](std::uintptr_t a) {
            std::uintptr_t v = 0;
            rd(a, &v, sizeof v);
            return v;
        };
        auto modbase = [&](unsigned long pid) {
            HANDLE hs = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
            if (hs != INVALID_HANDLE_VALUE) {
                MODULEENTRY32W me{};
                me.dwSize = sizeof me;
                if (Module32FirstW(hs, &me)) {
                    do {
                        if (!_wcsicmp(me.szModule, L"GameAssembly.dll")) {
                            s.ga = (std::uintptr_t)me.modBaseAddr;
                            s.gasz = me.modBaseSize;
                            break;
                        }
                    } while (Module32NextW(hs, &me));
                }
                CloseHandle(hs);
                if (s.ga)
                    return;
            }
            HANDLE hp = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
            if (!hp)
                hp = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
            if (!hp)
                return;
            using ntqip_fn = long (WINAPI*)(HANDLE, unsigned long, void*, unsigned long, unsigned long*);
            auto ntqip = (ntqip_fn)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtQueryInformationProcess");
            struct pbi { void* a; void* peb; void* b[2]; std::uintptr_t pid; void* c; } pi{};
            if (!ntqip || ntqip(hp, 0, &pi, sizeof pi, nullptr) < 0 || !pi.peb) {
                CloseHandle(hp);
                return;
            }
            std::uintptr_t peb = (std::uintptr_t)pi.peb;
            std::uintptr_t ldr = rdu(peb + off::peb_ldr);
            std::uintptr_t head = ldr + off::ldr_list;
            std::uintptr_t flink = rdu(head);
            for (int n = 0; flink && flink != head && n < 256; n++) {
                std::uintptr_t base = rdu(flink + off::mod_base);
                std::uint16_t nlen = 0;
                rd(flink + off::mod_name_len, &nlen, 2);
                std::uintptr_t nb = rdu(flink + off::mod_name);
                wchar_t name[32]{};
                if (nb && nlen && nlen < 60)
                    rd(nb, name, nlen);
                if (!_wcsicmp(name, L"GameAssembly.dll")) {
                    s.ga = base;
                    s.gasz = rdu(flink + off::mod_size);
                    break;
                }
                flink = rdu(flink);
            }
            CloseHandle(hp);
        };
        struct bone_sm {
            int id;
            int used;
            unsigned mask;
            float p[19][3];
            float raw[19][3];
            long long qpc;
        };
        bone_sm sm[48]{};
        LARGE_INTEGER qf{};
        QueryPerformanceFrequency(&qf);
        while (g_esp_run.load()) {
            if (!g_aim_on.load() && !g_tb_on.load()) {
                pace(30000);
                continue;
            }
            unsigned long pid = g_esp_pid.load();
            if (!pid) {
                pace(200000);
                continue;
            }
            /* The ESP cache already resolves players and bones. Consume that
             * frame instead of running a second, serial GC-heap resolver;
             * that resolver was taking long enough that aim_bone_pub stayed 0
             * and aimdbg reported bone=0 n=-1 forever. */
            {
                esp_frame ef{};
                if (esp_snap_get(ef) && ef.n > 0) {
                    LARGE_INTEGER qc{};
                    QueryPerformanceCounter(&qc);
                    aim_bone_frame fr{};
                    fr.qpc = qc.QuadPart;
                    for (int i = 0; i < ef.n && fr.n < 48; ++i) {
                        const esp_ent& ee = ef.e[i];
                        if (ee.id <= 0) continue;
                        aim_bone_ent& o = fr.e[fr.n++];
                        o = {};
                        o.id = ee.id;
                        o.role = ee.role;
                        o.flags = ee.flags;
                        o.mask = ee.mask;
                        for (int k = 0; k < 19; ++k) {
                            if ((ee.mask >> k) & 1) {
                                o.sk[k][0] = o.raw[k][0] = ee.sk[k][0];
                                o.sk[k][1] = o.raw[k][1] = ee.sk[k][1];
                                o.sk[k][2] = o.raw[k][2] = ee.sk[k][2];
                            }
                        }
                        if (!o.mask) {
                            o.mask = (1u << 1) | (1u << 4);
                            o.sk[1][0] = o.raw[1][0] = ee.fx;
                            o.sk[1][1] = o.raw[1][1] = ee.fy + (ee.hy - ee.fy) * 0.55f;
                            o.sk[1][2] = o.raw[1][2] = ee.fz;
                            o.sk[4][0] = o.raw[4][0] = ee.hx;
                            o.sk[4][1] = o.raw[4][1] = ee.fy + (ee.hy - ee.fy) * 0.85f;
                            o.sk[4][2] = o.raw[4][2] = ee.hz;
                        }
                    }
                    if (fr.n > 0) {
                        int mid = g_aim_bone_mid.load(std::memory_order_acquire);
                        int hold = g_aim_bone_hold.load(std::memory_order_acquire);
                        int wr = -1;
                        for (int i = 0; i < 3; ++i) {
                            if (i != mid && i != hold) { wr = i; break; }
                        }
                        if (wr < 0) wr = (mid + 1) % 3;
                        g_aim_bone_slot[wr] = fr;
                        g_aim_bone_mid.store(wr, std::memory_order_release);
                        g_aim_bone_pub.store(1, std::memory_order_release);
                        pace(g_tb_on.load() ? 3000 : 8000);
                        continue;
                    }
                }
            }
            if (!s.ga)
                s.ga = g_ga.load();
            if (!s.ga)
                modbase(pid);
            if (s.ga)
                g_ga.store(s.ga);
            if (!s.ga) {
                pace(200000);
                continue;
            }
            if (!s.klass)
                s.klass = rdu(s.ga + off::battle_model_ti);
            if (!s.upk)
                s.upk = rdu(s.ga + off::updater_ti);
            if (!s.klass) {
                pace(200000);
                continue;
            }
            esp_resolver(s, pid);
            if (s.battle)
                g_battle.store(s.battle);

            auto finite3 = [](const float* p) {
                for (int i = 0; i < 3; i++)
                    if (!std::isfinite(p[i]) || p[i] > 100000.f || p[i] < -100000.f)
                        return false;
                return true;
            };

            LARGE_INTEGER qc{};
            QueryPerformanceCounter(&qc);
            aim_bone_frame fr{};
            fr.qpc = qc.QuadPart;
            bool prim_only[48]{};

            if (s.battle && s.n > 0 && s.ok) {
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
            int o_l[48];
            for (int i = 0; i < s.n; i++) {
                o_l[i] = -1;
                esp_cent& e = s.e[i];
                esp_set& h = e.hs;
                if (s.self > 0 && e.id == s.self)
                    continue;
                if (!h.mask || !h.list || !h.cn || !h.hier)
                    continue;
                o_l[i] = add(h.hier + off::hier_list, 8);
                for (int k = 0; k < h.cn; k++)
                    h.at[k] = -1;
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
            if (sp.empty() || driver_read_scatter(sp.data(), sp.size(), buf.data(), buf.size(), true)) {
            auto wpos = [&](const esp_set& h, int b, float* o) {
                float m[12];
                int sl = h.bn[b];
                if (sl < 0 || sl >= 256 || h.at[sl] < 0)
                    return false;
                std::memcpy(m, buf.data() + h.at[sl], sizeof m);
                float p[3] = { m[0], m[1], m[2] };
                for (int k = h.par[sl]; k >= 0; k = h.par[k]) {
                    if (k >= 256 || h.at[k] < 0)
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
            float smooth = g_aim_smooth.load();
            if (smooth < 1.f) smooth = 1.f;
            if (smooth > 4.f) smooth = 4.f;
            float tau = 0.02f + (smooth - 1.f) * 0.018f;
            std::uintptr_t models[48]{};
            for (int i = 0; i < s.n && fr.n < 48; i++) {
                esp_cent& e = s.e[i];
                const esp_set& h = e.hs;
                const bool has_lpos = (e.lpos[0] != 0.f || e.lpos[1] != 0.f || e.lpos[2] != 0.f) && finite3(e.lpos);
                if (o_l[i] < 0 && e.prim <= 0xffff && !e.lmask && !has_lpos)
                    continue;
                std::uintptr_t seen = 0;
                if (o_l[i] >= 0)
                    std::memcpy(&seen, buf.data() + o_l[i], 8);
                if (o_l[i] >= 0 && (!seen || seen != h.list) && e.prim <= 0xffff && !e.lmask && !has_lpos)
                    continue;
                int slot = -1;
                int free_s = -1;
                for (int h = 0; h < 48; h++) {
                    if (sm[h].used && sm[h].id == e.id) {
                        slot = h;
                        break;
                    }
                    if (free_s < 0 && !sm[h].used)
                        free_s = h;
                }
                if (slot < 0)
                    slot = free_s < 0 ? 0 : free_s;
                bone_sm& m = sm[slot];
                if (!m.used || m.id != e.id) {
                    m = {};
                    m.id = e.id;
                    m.used = 1;
                }
                float dt = (m.qpc && qf.QuadPart) ? (float)(qc.QuadPart - m.qpc) / (float)qf.QuadPart : 1.f;
                if (dt < 0.f) dt = 0.f;
                float a = dt > 0.f ? 1.f - expf(-dt / tau) : 1.f;
                if (a < 0.f) a = 0.f;
                if (a > 1.f) a = 1.f;
                unsigned got = 0;
                bool is_prim = false;
                if (o_l[i] >= 0 && seen == h.list) {
                for (int k = 0; k < 19; k++) {
                    float raw[3];
                    if (!((h.mask >> (k + 1)) & 1) || !wpos(h, k + 1, raw))
                        continue;
                    m.raw[k][0] = raw[0];
                    m.raw[k][1] = raw[1];
                    m.raw[k][2] = raw[2];
                    float jx = raw[0] - m.p[k][0], jy = raw[1] - m.p[k][1], jz = raw[2] - m.p[k][2];
                    if (((m.mask >> k) & 1) && (jx * jx + jy * jy + jz * jz) <= 16.f) {
                        m.p[k][0] += jx * a;
                        m.p[k][1] += jy * a;
                        m.p[k][2] += jz * a;
                    } else {
                        m.p[k][0] = raw[0];
                        m.p[k][1] = raw[1];
                        m.p[k][2] = raw[2];
                    }
                    got |= 1u << k;
                }
                }
                if (!got && e.prim > 0xffff) {
                    float raw[3];
                    if (rd(e.prim + off::prim_value, raw, 12) && finite3(raw)) {
                        float up = e.tall > 0.5f ? e.tall * 0.80f : 1.40f;
                        m.p[1][0] = m.raw[1][0] = raw[0];
                        m.p[1][1] = m.raw[1][1] = raw[1];
                        m.p[1][2] = m.raw[1][2] = raw[2];
                        m.p[4][0] = m.raw[4][0] = raw[0];
                        m.p[4][1] = m.raw[4][1] = raw[1] + up;
                        m.p[4][2] = m.raw[4][2] = raw[2];
                        got |= (1u << 1) | (1u << 4);
                        is_prim = true;
                    }
                }
                if (!got && e.lmask) {
                    for (int k = 0; k < 19; k++) {
                        if (((e.lmask >> k) & 1) && finite3(e.lsk[k])) {
                            m.p[k][0] = m.raw[k][0] = e.lsk[k][0];
                            m.p[k][1] = m.raw[k][1] = e.lsk[k][1];
                            m.p[k][2] = m.raw[k][2] = e.lsk[k][2];
                            got |= 1u << k;
                        }
                    }
                }
                if (!got && has_lpos) {
                    float up = e.tall > 0.5f ? e.tall * 0.80f : 1.40f;
                    m.p[1][0] = m.raw[1][0] = e.lpos[0];
                    m.p[1][1] = m.raw[1][1] = e.lpos[1];
                    m.p[1][2] = m.raw[1][2] = e.lpos[2];
                    m.p[4][0] = m.raw[4][0] = e.lpos[0];
                    m.p[4][1] = m.raw[4][1] = e.lpos[1] + up;
                    m.p[4][2] = m.raw[4][2] = e.lpos[2];
                    got |= (1u << 1) | (1u << 4);
                    is_prim = true;
                }
                if (!got)
                    continue;
                m.mask = got;
                m.qpc = qc.QuadPart;
                int out_idx = fr.n;
                models[fr.n] = e.model;
                aim_bone_ent& o = fr.e[fr.n++];
                o.id = e.id;
                o.role = e.role;
                o.mask = got;
                prim_only[out_idx] = is_prim;
                for (int k = 0; k < 19; k++) {
                    if ((got >> k) & 1) {
                        o.sk[k][0] = m.p[k][0];
                        o.sk[k][1] = m.p[k][1];
                        o.sk[k][2] = m.p[k][2];
                        o.raw[k][0] = m.raw[k][0];
                        o.raw[k][1] = m.raw[k][1];
                        o.raw[k][2] = m.raw[k][2];
                    }
                }
            }
            unsigned flg[48]{};
            flag_read(models, fr.n, flg);
            for (int i = 0; i < fr.n; i++) {
                unsigned f = flg[i];
                if ((f & fl_knocked) && ((fr.e[i].mask >> 4) & 1) && ((fr.e[i].mask >> 1) & 1)
                    && (fr.e[i].sk[4][1] - fr.e[i].sk[1][1]) > 0.32f)
                    f &= ~fl_knocked;
                fr.e[i].flags = f;
            }
            } // end scatter ok
            } // end s.battle && s.n && s.ok

            // Merge / fill any missing or fallback-only players from live ESP snapshot
            esp_frame esp_fr{};
            if (esp_snap_get(esp_fr) && esp_fr.n > 0) {
                for (int j = 0; j < esp_fr.n; j++) {
                    const esp_ent& ee = esp_fr.e[j];
                    if (s.self > 0 && ee.id == s.self)
                        continue;
                    int found = -1;
                    for (int i = 0; i < fr.n; i++) {
                        if (fr.e[i].id == ee.id && ee.id > 0) {
                            found = i;
                            break;
                        }
                    }
                    unsigned esp_bones = ee.mask & 0x7ffffu;
                    float feet_p[3] = { ee.fx, ee.fy, ee.fz };
                    float head_p[3] = { ee.hx, ee.hy, ee.hz };
                    bool esp_has_pos = finite3(feet_p) && finite3(head_p) && !(ee.fx == 0.f && ee.fy == 0.f && ee.fz == 0.f);
                    if (found >= 0) {
                        int chk = ((fr.e[found].mask >> 1) & 1) ? 1 : (((fr.e[found].mask >> 4) & 1) ? 4 : -1);
                        float drift2 = 0.f;
                        if (chk >= 0 && esp_has_pos) {
                            float dx = fr.e[found].sk[chk][0] - ee.fx;
                            float dy = fr.e[found].sk[chk][1] - ee.fy;
                            float dz = fr.e[found].sk[chk][2] - ee.fz;
                            drift2 = dx * dx + dy * dy + dz * dz;
                        }
                        if (drift2 > 9.f && esp_has_pos) {
                            for (int si = 0; si < s.n; si++) {
                                if (s.e[si].id == ee.id) {
                                    s.e[si].view = 0;
                                    s.e[si].hs = {};
                                    s.ok = 0;
                                    break;
                                }
                            }
                        }
                        if ((prim_only[found] || drift2 > 9.f) && (esp_bones || esp_has_pos)) {
                            if (esp_bones) {
                                fr.e[found].mask = esp_bones;
                                for (int k = 0; k < 19; k++) {
                                    if ((esp_bones >> k) & 1) {
                                        fr.e[found].sk[k][0] = fr.e[found].raw[k][0] = ee.sk[k][0];
                                        fr.e[found].sk[k][1] = fr.e[found].raw[k][1] = ee.sk[k][1];
                                        fr.e[found].sk[k][2] = fr.e[found].raw[k][2] = ee.sk[k][2];
                                    }
                                }
                            } else {
                                fr.e[found].mask = (1u << 1) | (1u << 4);
                                fr.e[found].sk[1][0] = fr.e[found].raw[1][0] = ee.fx;
                                fr.e[found].sk[1][1] = fr.e[found].raw[1][1] = ee.fy + (ee.hy - ee.fy) * 0.55f;
                                fr.e[found].sk[1][2] = fr.e[found].raw[1][2] = ee.fz;
                                fr.e[found].sk[4][0] = fr.e[found].raw[4][0] = ee.hx;
                                fr.e[found].sk[4][1] = fr.e[found].raw[4][1] = ee.fy + (ee.hy - ee.fy) * 0.85f;
                                fr.e[found].sk[4][2] = fr.e[found].raw[4][2] = ee.hz;
                            }
                            fr.e[found].flags = ee.flags;
                        }
                        continue;
                    }
                    if (fr.n >= 48)
                        continue;
                    if (!esp_bones && !esp_has_pos)
                        continue;
                    aim_bone_ent& o = fr.e[fr.n++];
                    o = {};
                    o.id = ee.id;
                    o.role = ee.role;
                    o.flags = ee.flags;
                    if (esp_bones) {
                        o.mask = esp_bones;
                        for (int k = 0; k < 19; k++) {
                            if ((esp_bones >> k) & 1) {
                                o.sk[k][0] = o.raw[k][0] = ee.sk[k][0];
                                o.sk[k][1] = o.raw[k][1] = ee.sk[k][1];
                                o.sk[k][2] = o.raw[k][2] = ee.sk[k][2];
                            }
                        }
                    } else {
                        o.mask = (1u << 1) | (1u << 4);
                        o.sk[1][0] = o.raw[1][0] = ee.fx;
                        o.sk[1][1] = o.raw[1][1] = ee.fy + (ee.hy - ee.fy) * 0.55f;
                        o.sk[1][2] = o.raw[1][2] = ee.fz;
                        o.sk[4][0] = o.raw[4][0] = ee.hx;
                        o.sk[4][1] = o.raw[4][1] = ee.fy + (ee.hy - ee.fy) * 0.85f;
                        o.sk[4][2] = o.raw[4][2] = ee.hz;
                    }
                }
            }
            int mid = g_aim_bone_mid.load(std::memory_order_acquire);
            int hold = g_aim_bone_hold.load(std::memory_order_acquire);
            int wr = -1;
            for (int i = 0; i < 3; i++) {
                if (i != mid && i != hold) {
                    wr = i;
                    break;
                }
            }
            if (wr < 0)
                wr = (mid + 1) % 3;
            g_aim_bone_slot[wr] = fr;
            g_aim_bone_mid.store(wr, std::memory_order_release);
            g_aim_bone_pub.store(1, std::memory_order_release);
            pace(g_tb_on.load() ? 3000 : 8000);
        }
        if (timer)
            CloseHandle(timer);
        return 0;
    }, nullptr, 0, nullptr);
    if (th)
        CloseHandle(th);
}

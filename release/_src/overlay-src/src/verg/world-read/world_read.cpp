#include "world_read.h"
#include "world_tab.h"
#include "esp-cache/esp_cache.h"
#include "offsets-load/offsets_load.h"
#include "driver-read/driver_read.h"
#include "esp-cam-get/esp_cam_get.h"
#include "world-snap-put/world_snap_put.h"
#include "world-cfg-get/world_cfg_get.h"
#include "world-scan/world_scan.h"
#include "world-locate/world_locate.h"
#include "world-state/world_state.h"
#include "world-inv/world_inv.h"
#include "world-publish/world_publish.h"
#include "world-probe/world_probe.h"
#include "place-watch/place_watch.h"
#include "diag-hitch/diag_hitch.h"
#include <Windows.h>
#include <algorithm>
#include <cstring>

void world_read_start()
{
    static std::atomic<int> once{ 0 };
    if (once.exchange(1))
        return;
    HANDLE th = CreateThread(nullptr, 0, [](void*) -> DWORD {
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
        static world_tab tab;
        static world_frame fr;
        static world_ctx x;
        tab.pool = new inv_cache[wpool_n]();
        tab.pool_used = new bool[wpool_n]();
        tab.sums = new wsum[wsum_n]();
        tab.sum_used = new bool[wsum_n]();
        tab.map = new wmap[wd_n - wd_src_n]();
        tab.e.reserve(4096);
        LARGE_INTEGER qf{};
        QueryPerformanceFrequency(&qf);
        std::uintptr_t last_battle = 0;
        std::uintptr_t last_world = 0;
        bool had = false;
        auto rdu = [](std::uintptr_t a) {
            std::uintptr_t v = 0;
            if (a > 0xffff)
                driver_read(a, &v, 8);
            return v;
        };
        auto drop_map = [&]() {
            tab.e.clear();
            tab.nearby.clear();
            std::memset(tab.pool_used, 0, wpool_n);
            std::memset(tab.sum_used, 0, wsum_n);
            for (int i = 0; i < wd_n - wd_src_n; i++) {
                tab.map[i].n = 0;
                tab.map[i].ver = 0;
            }
            std::memset(tab.scanned, 0, sizeof tab.scanned);
            std::memset(tab.dict, 0, sizeof tab.dict);
            std::memset(tab.hdr, 0, sizeof tab.hdr);
            tab.n_owners = 0;
            tab.full_ms = 0;
            g_world_epoch.fetch_add(1, std::memory_order_relaxed);
            fr.n = 0;
            LARGE_INTEGER pc{};
            QueryPerformanceCounter(&pc);
            fr.qpc = pc.QuadPart;
            world_snap_put(fr);
            had = false;
        };
        struct cand {
            float d2;
            int i;
        };
        std::vector<cand> cs;
        cs.reserve(8192);
        while (g_esp_run.load()) {
            LARGE_INTEGER p0{};
            QueryPerformanceCounter(&p0);
            world_cfg_get(x.cfg);
            bool any = false;
            for (int i = 0; i < wc_cat_n; i++)
                any = any || x.cfg.cat_on[i] != 0;
            std::uintptr_t battle = g_battle.load();
            std::uintptr_t ga = g_ga.load();
            if (!any || !battle || !ga) {
                if (had)
                    drop_map();
                Sleep(250);
                continue;
            }
            std::uintptr_t world = rdu(rdu(battle + off::battle_entities) + off::world_entities);
            if (!world) {
                if (had)
                    drop_map();
                Sleep(250);
                continue;
            }
            if (battle != last_battle || world != last_world) {
                drop_map();
                last_battle = battle;
                last_world = world;
            }
            static int place_seen = -1;
            place_watch(battle);
            int gen = g_place_gen.load();
            if (place_seen != gen) {
                if (place_seen >= 0)
                    drop_map();
                place_seen = gen;
                last_battle = battle;
                last_world = world;
            }
            had = true;
            x.ga = ga;
            x.battle = battle;
            x.world = world;
            x.qpc = p0.QuadPart;
            x.qf = qf.QuadPart ? qf.QuadPart : 1;
            x.ms = (long long)GetTickCount64();
            x.have_cam = esp_cam_get(x.cam);
            float gd = (float)(x.cfg.dist < 10 ? 10 : x.cfg.dist);
            for (int i = 0; i < wc_cat_n; i++) {
                float d = x.cfg.cat_dist[i] > 0 ? (float)x.cfg.cat_dist[i] : gd;
                if (d < 10.f)
                    d = 10.f;
                x.dist2[i] = d * d;
            }
            tab.world = world;
            tab.tick++;
            world_scan(tab, x);
            world_locate(tab, x);
            if (!x.have_cam) {
                Sleep(40);
                continue;
            }
            cs.clear();
            tab.nearby.clear();
            {
                const float* c = x.cam.cam;
                for (int i = 0; i < (int)tab.e.size(); i++) {
                    const went& e = tab.e[i];
                    if (e.stage < 1)
                        continue;
                    float dx = e.p[0] - c[0];
                    float dy = e.p[1] - c[1];
                    float dz = e.p[2] - c[2];
                    float d2 = dx * dx + dy * dy + dz * dz;
                    if (d2 > x.dist2[wk_cat_of[e.kind]])
                        continue;
                    cs.push_back({ d2, i });
                }
                constexpr int near_cap = 256;
                auto by_d = [](const cand& a, const cand& b) { return a.d2 < b.d2; };
                std::sort(cs.begin(), cs.end(), by_d);
                int box_n = 0;
                for (const cand& q : cs) {
                    if ((int)tab.nearby.size() >= near_cap)
                        break;
                    if (tab.e[q.i].kind == wk_container) {
                        if (box_n >= 32)
                            continue;
                        box_n++;
                    }
                    tab.nearby.push_back(q.i);
                    tab.e[q.i].near_ms = x.ms;
                }
            }
            world_state(tab, x);
            world_inv(tab, x);
            world_publish(tab, x, fr);
            LARGE_INTEGER pub{};
            QueryPerformanceCounter(&pub);
            fr.qpc = pub.QuadPart;
            world_snap_put(fr);
            if (g_world_probe.exchange(0))
                world_probe(tab, x);
            LARGE_INTEGER p1{};
            QueryPerformanceCounter(&p1);
            int us = (int)((p1.QuadPart - p0.QuadPart) * 1000000 / x.qf);
            if (us > g_diag[dg_world].load())
                g_diag[dg_world].store(us);
            int left = 16 - us / 1000;
            if (left < 8)
                left = 8;
            Sleep(left);
        }
        return 0;
    }, nullptr, 0, nullptr);
    if (th)
        CloseHandle(th);
}

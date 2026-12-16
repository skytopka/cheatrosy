#include "aim_part.h"
#include "aim-bone-get/aim_bone_get.h"
#include "esp-cache/esp_cache.h"
#include "esp-cam-get/esp_cam_get.h"
#include "esp-project/esp_project.h"
#include "flag-read/flag_read.h"
#include <Windows.h>
#include <atomic>
#include <cmath>
#include <cstdint>

/* sng: wall check gate — verg_bridge mirrors g_cfg.aim_visible_only here.
   When nonzero, we reject picks whose bone is occluded by static geometry
   (PhysicsScene snapshot built by rr_los). UNKNOWN (return value 2) means the
   LOS cache isn't fresh yet → fail-open (allow pick) so aim doesn't stall
   while geometry initializes after a scene load. */
extern std::atomic<int> g_aim_los_on;
extern "C" {
    struct RR_V3 { float x, y, z; };
    int rr_los_check(RR_V3 start, RR_V3 end);
    int rr_los_check_ex(RR_V3 start, RR_V3 end, int ignore_dynamic);
}

std::atomic<int> g_aim_pick_mid{ 0 };
std::atomic<int> g_aim_pick_hold{ -1 };
std::atomic<int> g_aim_pick_pub{ 0 };
aim_pick g_aim_pick_slot[3]{};

void aim_part_start()
{
    static std::atomic<int> once{ 0 };
    if (once.exchange(1))
        return;
    HANDLE th = CreateThread(nullptr, 0, [](void*) -> DWORD {
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
        const int bones[4] = { 4, 3, 2, 1 };
        auto bone_pt = [](const aim_bone_ent& e, int b, float* o) {
            o[0] = e.sk[b][0];
            o[1] = e.sk[b][1];
            o[2] = e.sk[b][2];
            if (b != 4)
                return;
            float dx = 0.f, dy = 1.f, dz = 0.f;
            if ((e.mask >> 3) & 1) {
                float vx = e.sk[4][0] - e.sk[3][0];
                float vy = e.sk[4][1] - e.sk[3][1];
                float vz = e.sk[4][2] - e.sk[3][2];
                float len = sqrtf(vx * vx + vy * vy + vz * vz);
                if (len > 0.01f) {
                    dx = vx / len;
                    dy = vy / len;
                    dz = vz / len;
                }
            }
            o[0] += dx * 0.025f;
            o[1] += dy * 0.025f;
            o[2] += dz * 0.025f;
        };
        static int stick_id = 0;
        while (g_esp_run.load()) {
            aim_pick pick{};
            int key_ab = g_aim_key_ab.load();
            int key_sa = g_aim_key_sa.load();
            bool ab_down = g_aim_on_ab.load() && key_ab && (GetAsyncKeyState(key_ab) & 0x8000);
            bool sa_down = g_aim_on_sa.load() && key_sa && (GetAsyncKeyState(key_sa) & 0x8000);
            bool key_down = ab_down || sa_down;
            int mode = (ab_down || (g_aim_on_ab.load() && !sa_down)) ? 0 : 1;
            if (!key_down || !g_aim_sticky.load())
                stick_id = 0;
            int sw = g_esp_w.load();
            int sh = g_esp_h.load();
            esp_cam_sample cam{};
            aim_bone_frame fr{};
            if (g_aim_on.load() && sw > 0 && sh > 0 && esp_cam_get(cam) && aim_bone_get(fr)) {
                int part = g_aim_bone.load() & 3;
                int by_dist = mode == 1 && g_aim_closest.load() != 0;
                int closest = g_aim_bone_mode.load() != 0;
                unsigned pool = closest ? g_aim_bone_mask.load() : (1u << part);
                if (!pool)
                    pool = 1u << part;
                int mask = g_aim_mask.load();
                float r = (float)g_aim_fov_r.load();
                float lim = r * r;
                float best = by_dist ? 1.e12f : lim;
                int best_i = -1;
                int best_k = part;
                int stick_i = -1;
                int stick_k = part;
                for (int i = 0; i < fr.n; i++) {
                    const aim_bone_ent& e = fr.e[i];
                    int bit = e.role == 1 ? 1 : e.role == 2 ? 2 : 4;
                    if (!(mask & bit))
                        continue;
                    int team = 0;
                    int mates = g_party_n.load();
                    for (int t = 0; t < mates; t++) {
                        if (e.id > 0 && g_party_id[t] == e.id) {
                            team = 1;
                            break;
                        }
                    }
                    if ((team || esp_friend_has(e.id, nullptr)) && g_aim_skip_team.load())
                        continue;
                    int skip_ko = (mode == 0) ? g_aim_skip_ko_ab.load() : g_aim_skip_ko.load();
                    if (skip_ko && (e.flags & fl_knocked))
                        continue;

                    /* Corpses stay in the entity list — this build has no dead
                     * flag (fl_reload, fl_knocked, fl_cuffing, fl_cuffed,
                     * fl_surrender, fl_sprint, fl_crouch, fl_vehicle, fl_armor,
                     * fl_melee, fl_arrest). A body on the floor is geometrically
                     * distinguishable: standing ~1.7, crouched ~1.2, down <0.9.
                     * Without this, aim locks onto the player you just killed. */
                    {
                        float lo = 1e9f, hi = -1e9f;
                        int seen = 0;
                        for (int bi = 0; bi < 19; ++bi) {
                            float by;
                            if (!((e.mask >> bi) & 1)) continue;
                            by = e.sk[bi][1];
                            if (by < lo) lo = by;
                            if (by > hi) hi = by;
                            ++seen;
                        }
                        if (!(e.flags & fl_vehicle) && seen >= 4 && (hi - lo) < 0.9f)
                            continue;
                    }
                    int local_k = -1;
                    float local = 0.f;
                    auto take = [&](int k) {
                        int b = bones[k];
                        float wp[3];
                        bone_pt(e, b, wp);
                        float x, y;
                        if (!((e.mask >> b) & 1) || !esp_project(cam, sw, sh, wp[0], wp[1], wp[2], x, y))
                            return;
                        x -= sw * 0.5f;
                        y -= sh * 0.5f;
                        float d = x * x + y * y;
                        if (local_k < 0 || d < local) {
                            local = d;
                            local_k = k;
                        }
                    };
                    for (int k = 0; k < 4; k++) {
                        if (pool & (1u << k))
                            take(k);
                    }
                    if (local_k < 0) {
                        for (int k = 0; k < 4; k++) {
                            if (!(pool & (1u << k)))
                                take(k);
                        }
                    }
                    if (local_k < 0 || local > lim)
                        continue;
                    int b = bones[local_k];
                    float wp[3];
                    bone_pt(e, b, wp);
                    float wx = wp[0] - cam.cam[0];
                    float wy = wp[1] - cam.cam[1];
                    float wz = wp[2] - cam.cam[2];
                    float dist_max = (float)g_aim_dist.load();
                    if (dist_max > 0.f) {
                        float d3 = wx * wx + wy * wy + wz * wz;
                        if (d3 > dist_max * dist_max)
                            continue;
                    }
                    /* sng: wall check. rr_los_check returns 0=blocked, 1=clear,
                       2=unknown-stale. ONLY 1 may be aimed at.
                       Allowing 2 was fail-open: "no capture yet" and "this scene
                       isn't one we can read" both mean the wall check cannot
                       answer, and treating that as visible is what put shots
                       through walls. */
                    if (g_aim_los_on.load()) {
                        RR_V3 from = { cam.cam[0], cam.cam[1], cam.cam[2] };
                        RR_V3 to   = { wp[0],      wp[1],      wp[2]      };
                        if (rr_los_check_ex(from, to, (e.flags & fl_vehicle) ? 1 : 0) != 1)
                            continue;
                    }
                    float score = by_dist ? wx * wx + wy * wy + wz * wz : local;
                    if (stick_id && e.id == stick_id) {
                        stick_i = i;
                        stick_k = local_k;
                    }
                    if (score >= best)
                        continue;
                    best = score;
                    best_i = i;
                    best_k = local_k;
                }
                if (g_aim_sticky.load() && key_down) {
                    if (stick_i >= 0) {
                        best_i = stick_i;
                        best_k = stick_k;
                    } else if (best_i >= 0)
                        stick_id = fr.e[best_i].id;
                    else
                        stick_id = 0;
                }
                int use_k = best_k;
                if (best_i >= 0 && mode == 1 && g_aim_rand_bone.load()) {
                    static unsigned xs = 0xA5A5u;
                    static long long next_us = 0;
                    static int held = -1;
                    LARGE_INTEGER qf{}, qc{};
                    QueryPerformanceFrequency(&qf);
                    QueryPerformanceCounter(&qc);
                    long long now_us = qf.QuadPart ? qc.QuadPart * 1000000 / qf.QuadPart : 0;
                    int gap = g_aim_rand_us.load();
                    if (gap < 1000)
                        gap = 1000;
                    if (gap > 1000000)
                        gap = 1000000;
                    int held_ok = held >= 0 && ((fr.e[best_i].mask >> bones[held & 3]) & 1);
                    if (held < 0 || !held_ok || now_us >= next_us) {
                        xs ^= xs << 13;
                        xs ^= xs >> 17;
                        xs ^= xs << 5;
                        if (!xs)
                            xs = 1;
                        next_us = now_us + gap;
                        held = (xs & 1u) ? best_k : (int)(xs % 4u);
                        if (!((fr.e[best_i].mask >> bones[held & 3]) & 1))
                            held = best_k;
                    }
                    use_k = held;
                }
                if (best_i >= 0) {
                    int b = bones[use_k & 3];
                    const aim_bone_ent& e = fr.e[best_i];
                    if ((e.mask >> b) & 1) {
                        float aim[3];
                        bone_pt(e, b, aim);
                        pick.have = 1;
                        pick.id = e.id;
                        pick.part = use_k & 3;
                        pick.p[0] = aim[0];
                        pick.p[1] = aim[1];
                        pick.p[2] = aim[2];
                        LARGE_INTEGER qc{};
                        QueryPerformanceCounter(&qc);
                        pick.qpc = qc.QuadPart;
                    }
                }
            }
            int mid = g_aim_pick_mid.load(std::memory_order_acquire);
            int hold = g_aim_pick_hold.load(std::memory_order_acquire);
            int wr = -1;
            for (int i = 0; i < 3; i++) {
                if (i != mid && i != hold) {
                    wr = i;
                    break;
                }
            }
            if (wr < 0)
                wr = (mid + 1) % 3;
            g_aim_pick_slot[wr] = pick;
            g_aim_pick_mid.store(wr, std::memory_order_release);
            g_aim_pick_pub.store(1, std::memory_order_release);
            Sleep(1);
        }
        return 0;
    }, nullptr, 0, nullptr);
    if (th)
        CloseHandle(th);
}

#include "aim_write.h"
#include "aim-part/aim_part.h"
#include "aim-part-get/aim_part_get.h"
#include "aim-bone/aim_bone.h"
#include "aim-bone-get/aim_bone_get.h"
#include "flag-read/flag_read.h"
#include "gui/state/state.h"
#include "esp-cache/esp_cache.h"
#include "esp-cam-get/esp_cam_get.h"
#include "esp-project/esp_project.h"
#include "driver-read/driver_read.h"
#include "driver-write/driver_write.h"
#include "offsets-load/offsets_load.h"
#include "sng_obf.hpp"
#include <Windows.h>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

extern "C" void boot_crumb_c(const char* msg);

#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif

#if 0
static void trigger_start()
{
    static std::atomic<int> tb_once{ 0 };
    if (tb_once.exchange(1))
        return;
    HANDLE th = CreateThread(nullptr, 0, [](void*) -> DWORD {
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
        HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
        if (!timer)
            timer = CreateWaitableTimerW(nullptr, FALSE, nullptr);
        LARGE_INTEGER qf{};
        QueryPerformanceFrequency(&qf);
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
        auto dot3 = [](const float* a, const float* b) {
            return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
        };
        auto ray_sphere = [&](const float* O, const float* D, const float* C, float max_d, float rad) -> bool {
            float w[3] = { C[0] - O[0], C[1] - O[1], C[2] - O[2] };
            float t = dot3(w, D);
            if (t < 0.35f || t > max_d)
                return false;
            float d2 = dot3(w, w) - t * t;
            return d2 <= rad * rad;
        };
        auto ray_seg = [&](const float* O, const float* D, const float* A, const float* B, float max_d, float rad) -> bool {
            float v[3] = { B[0] - A[0], B[1] - A[1], B[2] - A[2] };
            float c = dot3(v, v);
            if (c < 1e-8f)
                return ray_sphere(O, D, A, max_d, rad);
            float w0[3] = { O[0] - A[0], O[1] - A[1], O[2] - A[2] };
            float b = dot3(D, v);
            float d = dot3(D, w0);
            float e = dot3(v, w0);
            float denom = c - b * b;
            float s = 0.f;
            if (denom > 1e-6f) {
                s = (e - b * d) / denom;
                if (s < 0.f) s = 0.f;
                if (s > 1.f) s = 1.f;
            } else {
                s = (e < 0.f) ? 0.f : (e > c ? 1.f : e / c);
            }
            float t = s * b - d;
            if (t < 0.35f) {
                t = 0.35f;
                s = (t * b + e) / c;
                if (s < 0.f) s = 0.f;
                if (s > 1.f) s = 1.f;
            }
            if (t > max_d)
                return false;
            float dx = w0[0] + t * D[0] - s * v[0];
            float dy = w0[1] + t * D[1] - s * v[1];
            float dz = w0[2] + t * D[2] - s * v[2];
            return (dx * dx + dy * dy + dz * dz) <= (rad * rad);
        };
        auto lmb = [](bool down) {
            INPUT in{};
            in.type = INPUT_MOUSE;
            in.mi.dwFlags = down ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP;
            SendInput(1, &in, sizeof in);
        };

        bool toggled = false;
        bool prev_key = false;
        bool on_tgt = false;
        long long enter_qpc = 0;
        long long last_shot_qpc = 0;
        bool lmb_down = false;
        long long down_qpc = 0;
        unsigned hit_xs = 0x9E37u;

        while (g_esp_run.load()) {
            LARGE_INTEGER qc{};
            QueryPerformanceCounter(&qc);
            long long now_qpc = qc.QuadPart;

            if (lmb_down) {
                long long held_ms = qf.QuadPart ? (now_qpc - down_qpc) * 1000 / qf.QuadPart : 20;
                if (held_ms >= 16 || !g_tb_on.load()) {
                    lmb(false);
                    lmb_down = false;
                }
            }

            if (!g_tb_on.load()) {
                toggled = false;
                prev_key = false;
                on_tgt = false;
                g_tb_active.store(0);
                pace(15000);
                continue;
            }

            int mode = g_tb_mode.load();
            int key = g_tb_key.load();
            bool kdown = key > 0 && (GetAsyncKeyState(key) & 0x8000) != 0;
            bool armed = false;
            if (mode == 2) {
                armed = true;
            } else if (mode == 1) {
                if (kdown && !prev_key && !menu_on)
                    toggled = !toggled;
                armed = toggled;
            } else {
                armed = kdown;
            }
            prev_key = kdown;
            g_tb_active.store(armed ? 1 : 0);

            HWND gw = reinterpret_cast<HWND>(g_game_hwnd.load());
            bool focus_ok = g_esp_pid.load() != 0 && (!gw || GetForegroundWindow() == gw);
            bool ads_ok = !g_tb_req_ads.load() || ((GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0);
            bool can_run = armed && !menu_on && focus_ok && ads_ok;

            bool hit = false;
            if (can_run) {
                esp_cam_sample cam{};
                aim_bone_frame fr{};
                if (esp_cam_get(cam) && aim_bone_get(fr)) {
                    float flen = sqrtf(dot3(cam.fwd, cam.fwd));
                    if (flen > 1e-4f) {
                        float D[3] = { cam.fwd[0] / flen, cam.fwd[1] / flen, cam.fwd[2] / flen };
                        int who = g_tb_who.load();
                        unsigned bmask = g_tb_bones.load();
                        int scale_i = g_tb_scale.load();
                        if (scale_i < 40) scale_i = 40;
                        if (scale_i > 125) scale_i = 125;
                        float scale = (float)scale_i * 0.01f;
                        int dist_m = g_tb_dist.load();
                        if (dist_m < 10) dist_m = 10;
                        if (dist_m > 1000) dist_m = 1000;
                        float max_d = (float)dist_m;
                        int skip_team = g_tb_skip_team.load();
                        int skip_fr = g_tb_skip_friends.load();
                        int skip_ko = g_tb_skip_ko.load();
                        int skip_veh = g_tb_skip_veh.load();

                        for (int i = 0; i < fr.n && !hit; i++) {
                            const aim_bone_ent& e = fr.e[i];
                            int bit = e.role == 1 ? 1 : e.role == 2 ? 2 : 4;
                            if (!(who & bit))
                                continue;
                            if (skip_ko && (e.flags & fl_knocked))
                                continue;
                            if (skip_veh && (e.flags & fl_vehicle))
                                continue;
                            if (skip_team) {
                                bool team = false;
                                int mates = g_party_n.load();
                                for (int t = 0; t < mates; t++) {
                                    if (e.id > 0 && g_party_id[t] == e.id) {
                                        team = true;
                                        break;
                                    }
                                }
                                if (team)
                                    continue;
                            }
                            if (skip_fr && esp_friend_has(e.id, nullptr))
                                continue;

                            auto hasb = [&](int b) { return ((e.mask >> b) & 1u) != 0; };
                            bool full_skel = hasb(2) && hasb(3);
                            if (full_skel) {
                                if ((bmask & 1u) && hasb(4)) {
                                    float dir[3] = { 0.f, 1.f, 0.f };
                                    if (hasb(3)) {
                                        float vx = e.raw[4][0] - e.raw[3][0];
                                        float vy = e.raw[4][1] - e.raw[3][1];
                                        float vz = e.raw[4][2] - e.raw[3][2];
                                        float vl = sqrtf(vx * vx + vy * vy + vz * vz);
                                        if (vl > 0.01f) {
                                            dir[0] = vx / vl; dir[1] = vy / vl; dir[2] = vz / vl;
                                        }
                                    }
                                    float hc[3] = { e.raw[4][0] + dir[0] * 0.08f, e.raw[4][1] + dir[1] * 0.08f, e.raw[4][2] + dir[2] * 0.08f };
                                    if (ray_sphere(cam.cam, D, hc, max_d, 0.115f * scale))
                                        hit = true;
                                }
                                if (!hit && (bmask & 2u) && hasb(3) && hasb(4)) {
                                    if (ray_seg(cam.cam, D, e.raw[3], e.raw[4], max_d, 0.075f * scale))
                                        hit = true;
                                }
                                if (!hit && (bmask & 4u)) {
                                    if (hasb(2) && hasb(3) && ray_seg(cam.cam, D, e.raw[2], e.raw[3], max_d, 0.165f * scale))
                                        hit = true;
                                    if (!hit && hasb(7) && hasb(8) && ray_seg(cam.cam, D, e.raw[7], e.raw[8], max_d, 0.110f * scale))
                                        hit = true;
                                }
                                if (!hit && (bmask & 8u)) {
                                    if (hasb(0) && hasb(2) && ray_seg(cam.cam, D, e.raw[0], e.raw[2], max_d, 0.155f * scale))
                                        hit = true;
                                    if (!hit && hasb(1) && hasb(2) && ray_seg(cam.cam, D, e.raw[1], e.raw[2], max_d, 0.155f * scale))
                                        hit = true;
                                }
                                if (!hit && (bmask & 16u)) {
                                    if (hasb(3) && hasb(7) && ray_seg(cam.cam, D, e.raw[3], e.raw[7], max_d, 0.065f * scale)) hit = true;
                                    if (!hit && hasb(7) && hasb(9) && ray_seg(cam.cam, D, e.raw[7], e.raw[9], max_d, 0.065f * scale)) hit = true;
                                    if (!hit && hasb(9) && hasb(11) && ray_seg(cam.cam, D, e.raw[9], e.raw[11], max_d, 0.065f * scale)) hit = true;
                                    if (!hit && hasb(3) && hasb(8) && ray_seg(cam.cam, D, e.raw[3], e.raw[8], max_d, 0.065f * scale)) hit = true;
                                    if (!hit && hasb(8) && hasb(10) && ray_seg(cam.cam, D, e.raw[8], e.raw[10], max_d, 0.065f * scale)) hit = true;
                                    if (!hit && hasb(10) && hasb(12) && ray_seg(cam.cam, D, e.raw[10], e.raw[12], max_d, 0.065f * scale)) hit = true;
                                }
                                if (!hit && (bmask & 32u) && hasb(0)) {
                                    if (hasb(13) && ray_seg(cam.cam, D, e.raw[0], e.raw[13], max_d, 0.085f * scale)) hit = true;
                                    if (!hit && hasb(13) && hasb(15) && ray_seg(cam.cam, D, e.raw[13], e.raw[15], max_d, 0.085f * scale)) hit = true;
                                    if (!hit && hasb(15) && hasb(17) && ray_seg(cam.cam, D, e.raw[15], e.raw[17], max_d, 0.085f * scale)) hit = true;
                                    if (!hit && hasb(14) && ray_seg(cam.cam, D, e.raw[0], e.raw[14], max_d, 0.085f * scale)) hit = true;
                                    if (!hit && hasb(14) && hasb(16) && ray_seg(cam.cam, D, e.raw[14], e.raw[16], max_d, 0.085f * scale)) hit = true;
                                    if (!hit && hasb(16) && hasb(18) && ray_seg(cam.cam, D, e.raw[16], e.raw[18], max_d, 0.085f * scale)) hit = true;
                                }
                            } else {
                                // Primitive feet+head fallback before skeleton bones resolve
                                if ((bmask & 1u) && hasb(4) && ray_sphere(cam.cam, D, e.raw[4], max_d, 0.12f * scale))
                                    hit = true;
                                if (!hit && (bmask & (2u | 4u | 8u)) && hasb(1) && hasb(4)) {
                                    float mid[3] = { e.raw[1][0], e.raw[1][1] + (e.raw[4][1] - e.raw[1][1]) * 0.50f, e.raw[1][2] };
                                    if (ray_seg(cam.cam, D, mid, e.raw[4], max_d, 0.16f * scale))
                                        hit = true;
                                }
                                if (!hit && (bmask & 32u) && hasb(1) && hasb(4)) {
                                    float mid[3] = { e.raw[1][0], e.raw[1][1] + (e.raw[4][1] - e.raw[1][1]) * 0.50f, e.raw[1][2] };
                                    if (ray_seg(cam.cam, D, e.raw[1], mid, max_d, 0.13f * scale))
                                        hit = true;
                                }
                            }
                        }
                    }
                }
            }

            if (hit) {
                if (!on_tgt) {
                    on_tgt = true;
                    enter_qpc = now_qpc;
                }
                long long held_ms = qf.QuadPart ? (now_qpc - enter_qpc) * 1000 / qf.QuadPart : 0;
                long long cd_elapsed = (last_shot_qpc && qf.QuadPart) ? (now_qpc - last_shot_qpc) * 1000 / qf.QuadPart : 1000000;
                int delay_ms = g_tb_delay_ms.load();
                int cd_ms = g_tb_cd_ms.load();
                if (delay_ms < 0) delay_ms = 0;
                if (cd_ms < 20) cd_ms = 20;
                if (!lmb_down && held_ms >= delay_ms && cd_elapsed >= cd_ms) {
                    last_shot_qpc = now_qpc;
                    int pct = g_tb_hit_pct.load();
                    if (pct < 1) pct = 1;
                    if (pct > 100) pct = 100;
                    bool allow = true;
                    if (pct < 100) {
                        hit_xs ^= hit_xs << 13;
                        hit_xs ^= hit_xs >> 17;
                        hit_xs ^= hit_xs << 5;
                        if (!hit_xs) hit_xs = 1;
                        allow = (int)(hit_xs % 100u) + 1 <= pct;
                    }
                    if (allow && !(GetAsyncKeyState(VK_LBUTTON) & 0x8000)) {
                        lmb(true);
                        lmb_down = true;
                        down_qpc = now_qpc;
                    }
                }
            } else {
                on_tgt = false;
                enter_qpc = 0;
            }
            pace(1000);
        }
        if (lmb_down)
            lmb(false);
        if (timer)
            CloseHandle(timer);
        return 0;
        }
    }, nullptr, 0, nullptr);
    (void)th;
}
#endif /* sng: dead triggerbot thread removed */


void aim_write_start()
{
    static std::atomic<int> once{ 0 };
    if (once.exchange(1))
        return;
    aim_bone_start();
    aim_part_start();
    HANDLE th = CreateThread(nullptr, 0, [](void*) -> DWORD {
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
        esp_cam_sample cam{};
        auto rdu = [](std::uintptr_t a) -> std::uintptr_t {
            std::uintptr_t v = 0;
            if (a < 0x10000 || !driver_read(a, &v, 8))
                return 0;
            return v;
        };
        std::uintptr_t s_sa_input = 0;
        std::uintptr_t s_sa_sp[2] = { 0, 0 };
        DWORD s_sa_burst_end = 0;
        bool s_sa_prev_lmb = false;
        int s_sa_wrote = 0;
        while (g_esp_run.load()) {
            int key_ab = g_aim_key_ab.load();
            int key_sa = g_aim_key_sa.load();
            std::uintptr_t battle = g_battle.load();
            int sw = g_esp_w.load();
            int sh = g_esp_h.load();
            bool ab_down = g_aim_on_ab.load() && key_ab && (GetAsyncKeyState(key_ab) & 0x8000);
            bool sa_down = g_aim_on_sa.load() && key_sa && (GetAsyncKeyState(key_sa) & 0x8000);
            bool lmb_down = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
            DWORD now_ms = GetTickCount();
            if (lmb_down && !s_sa_prev_lmb)
                s_sa_burst_end = now_ms + 140U;
            s_sa_prev_lmb = lmb_down;
            bool sa_burst = (int)(s_sa_burst_end - now_ms) > 0;

            /* Diagnostic: what silent actually sees, every 2 s. The "twitches
             * with nothing held" report has outlived three guesses, so record
             * the truth instead of inferring it. */
            {
                static DWORD s_dbg = 0;
                DWORD nd = GetTickCount();
                if ((DWORD)(nd - s_dbg) >= 2000U && (g_aim_on_sa.load() || s_sa_wrote || sa_down)) {
                    const char* la = getenv("LOCALAPPDATA");
                    s_dbg = nd;
                    if (la && la[0]) {
                        char dp[MAX_PATH];
                        FILE* df = NULL;
                        snprintf(dp, sizeof dp, "%s\\RobRun\\run\\aim_dbg.log", la);
                        if (fopen_s(&df, dp, "a") == 0 && df) {
                            fprintf(df, "sa_on=%d key=%d sa_down=%d gate=%d inp=0x%llX sp0=0x%llX sp1=0x%llX\n",
                                    g_aim_on_sa.load(), key_sa, sa_down ? 1 : 0, s_sa_wrote,
                                    (unsigned long long)s_sa_input,
                                    (unsigned long long)s_sa_sp[0],
                                    (unsigned long long)s_sa_sp[1]);
                            fclose(df);
                        }
                    }
                }
            }

            /* Toggle edge: if silent is switched off while nothing is held, the
             * release branch below never runs and the last look we wrote stays
             * in the game. Clear here as well. */
            {
                static int s_sa_prev_on = 0;
                int sa_on_now = g_aim_on_sa.load();
                if (s_sa_prev_on && !sa_on_now && s_sa_input >= 0x10000) {
                    unsigned char z8 = 0;
                    int z32 = 0;
                    float live[2]{};
                    std::uintptr_t rot = battle ? rdu(battle + 0x40) : 0;
                    driver_write(s_sa_input + off::input_look_changed, &z8, 1);
                    driver_write(s_sa_input + off::input_shot_look, &z32, sizeof z32);
                    if (rot >= 0x10000 && driver_read(rot + 0x10, live, 8) && std::isfinite(live[0]) && std::isfinite(live[1]))
                        driver_write(s_sa_input + off::input_look, live, 8);
                    float z3[3] = { 0.f, 0.f, 0.f };
                    if (s_sa_sp[0] >= 0x10000) driver_write(s_sa_sp[0] + off::shot_look, z3, 12);
                    if (s_sa_sp[1] >= 0x10000) driver_write(s_sa_sp[1] + off::shot_look, z3, 12);
                }
                s_sa_prev_on = sa_on_now;
            }
            bool key_down = ab_down || sa_down;
            int mode = (ab_down || (g_aim_on_ab.load() && !sa_down)) ? 0 : 1;
            const float* tgt = nullptr;
            float pred[3]{};
            float hit_x = 0.f, hit_y = 0.f;
            int have_hit = 0;
            int shown_part = -1;
            bool have_cam = sw > 0 && sh > 0 && esp_cam_get(cam);
            aim_pick pick{};
            bool has_pick = key_down && aim_part_get(pick);
            g_aim_target_id.store(has_pick ? pick.id : -1);
            {
                static DWORD s_last_aim_dbg = 0;
                DWORD now_dbg = GetTickCount();
                if (g_aim_on.load() && now_dbg - s_last_aim_dbg >= 5000) {
                    s_last_aim_dbg = now_dbg;
                    aim_bone_frame df{};
                    int bone_ok = aim_bone_get(df);
                    char dbgbuf[224];
                    _snprintf_s(dbgbuf, sizeof dbgbuf, _TRUNCATE,
                        "aimdbg: on=%d ab=%d key=%d down=%d pick=%d id=%d bone=%d n=%d tgt=%d",
                        g_aim_on.load(), g_aim_on_ab.load(), key_ab, key_down ? 1 : 0,
                        has_pick ? 1 : 0, has_pick ? pick.id : -1,
                        bone_ok ? 1 : 0, bone_ok ? df.n : -1, g_aim_target_id.load());
                    boot_crumb_c(dbgbuf);
                }
            }
            if (key_down && has_pick && have_cam) {
                pred[0] = pick.p[0];
                pred[1] = pick.p[1];
                pred[2] = pick.p[2];
                float x = 0.f, y = 0.f;
                if (g_aim_pred_x.load()) {
                    struct mark { int id; float p[3]; long long qpc; float v[3]; int used; };
                    static mark hist[48];
                    LARGE_INTEGER qf{};
                    QueryPerformanceFrequency(&qf);
                    int slot = -1;
                    int free_s = -1;
                    for (int h = 0; h < 48; h++) {
                        if (hist[h].used && hist[h].id == pick.id) {
                            slot = h;
                            break;
                        }
                        if (free_s < 0 && !hist[h].used)
                            free_s = h;
                    }
                    if (slot < 0)
                        slot = free_s < 0 ? 0 : free_s;
                    mark& m = hist[slot];
                    if (!m.used || m.id != pick.id) {
                        m.v[0] = 0.f;
                        m.v[1] = 0.f;
                        m.v[2] = 0.f;
                        m.qpc = 0;
                    }
                    int fresh = pick.qpc && pick.qpc != m.qpc;
                    if (m.used && m.id == pick.id && fresh && m.qpc && qf.QuadPart) {
                        float dtv = (float)(pick.qpc - m.qpc) / (float)qf.QuadPart;
                        if (dtv > 0.005f && dtv < 0.25f) {
                            float nv[3] = {
                                (pred[0] - m.p[0]) / dtv,
                                (pred[1] - m.p[1]) / dtv,
                                (pred[2] - m.p[2]) / dtv
                            };
                            float sp = sqrtf(nv[0] * nv[0] + nv[1] * nv[1] + nv[2] * nv[2]);
                            if (sp < 20.f) {
                                for (int a = 0; a < 3; a++)
                                    m.v[a] = m.v[a] * 0.45f + nv[a] * 0.55f;
                            } else {
                                m.v[0] = m.v[1] = m.v[2] = 0.f;
                            }
                        }
                    }
                    if (!m.used || m.id != pick.id || fresh) {
                        m.id = pick.id;
                        m.p[0] = pred[0];
                        m.p[1] = pred[1];
                        m.p[2] = pred[2];
                        m.qpc = pick.qpc;
                        m.used = 1;
                    }
                    /* Focus sub_18014E480: suppress stationary jitter below 0.5 m/s XZ and cap lead at <=0.5 m. */
                    float xz_sp2 = m.v[0] * m.v[0] + m.v[2] * m.v[2];
                    if (xz_sp2 >= 0.25f) {
                        constexpr float cfg_scale = 1.0f;
                        float pdx = m.p[0] - cam.cam[0];
                        float pdy = m.p[1] - cam.cam[1];
                        float pdz = m.p[2] - cam.cam[2];
                        float pdist = sqrtf(pdx * pdx + pdy * pdy + pdz * pdz);
                        float lead_ms = fminf(0.5f * pdist + 10.f, 90.f) * cfg_scale;
                        float lead_s = lead_ms * 0.001f;
                        float lx = m.v[0] * lead_s;
                        float lz = m.v[2] * lead_s;
                        float lxz = sqrtf(lx * lx + lz * lz);
                        if (lxz > 0.5f) {
                            float s = 0.5f / lxz;
                            lx *= s;
                            lz *= s;
                        }
                        pred[0] = m.p[0] + lx;
                        pred[2] = m.p[2] + lz;
                    }
                }
                if (esp_project(cam, sw, sh, pred[0], pred[1], pred[2], x, y)) {
                    hit_x = x - sw * 0.5f;
                    hit_y = y - sh * 0.5f;
                    tgt = pred;
                    have_hit = 1;
                    shown_part = pick.part;
                }
            }
            g_aim_part.store(shown_part);
            if (tgt && have_hit) {
                g_aim_tgt_x.store(hit_x);
                g_aim_tgt_y.store(hit_y);
                g_aim_tgt_on.store(1);
            } else
                g_aim_tgt_on.store(0);
            std::uintptr_t model = 0;
            if (battle) {
                std::uintptr_t ents = rdu(battle + off::battle_entities);
                std::uintptr_t player = rdu(ents + off::player);
                model = rdu(player + off::player_server);
            }
            unsigned char silent = 0;
            float aimdir[3]{};
            if (tgt && have_cam) {
                float dx = tgt[0] - cam.cam[0];
                float dy = tgt[1] - cam.cam[1];
                float dz = tgt[2] - cam.cam[2];
                float hyp = sqrtf(dx * dx + dz * dz);
                float len = sqrtf(hyp * hyp + dy * dy);
                if (len > 0.001f) {
                    aimdir[0] = dx / len;
                    aimdir[1] = dy / len;
                    aimdir[2] = dz / len;
                    silent = 1;
                }
            }
            static float ax = 0.f;
            static float ay = 0.f;
            static LARGE_INTEGER qf{};
            static long long pt = 0;
            if (!qf.QuadPart)
                QueryPerformanceFrequency(&qf);
            LARGE_INTEGER now{};
            QueryPerformanceCounter(&now);
            float dt = 0.001f;
            if (pt && qf.QuadPart)
                dt = (float)(now.QuadPart - pt) / (float)qf.QuadPart;
            pt = now.QuadPart;
            if (dt < 0.f)
                dt = 0.f;
            if (dt > 0.02f)
                dt = 0.02f;
            if (ab_down && have_hit) {
                float smooth = g_aim_smooth.load();
                float speed = g_aim_speed.load();
                if (smooth < 1.f)
                    smooth = 1.f;
                if (smooth > 4.f)
                    smooth = 4.f;
                if (speed < 1.f)
                    speed = 1.f;
                if (speed > 10.f)
                    speed = 10.f;
                float tau = 0.006f + (smooth - 1.f) * 0.008f;
                float a = 1.f - expf(-dt / tau);
                float dx = hit_x * a;
                float dy = hit_y * a;
                float cap = speed * 1800.f * dt;
                float mag = sqrtf(dx * dx + dy * dy);
                if (mag > cap && mag > 0.f) {
                    dx *= cap / mag;
                    dy *= cap / mag;
                }
                if (hit_x * hit_x + hit_y * hit_y < 0.16f) {
                    dx = 0.f;
                    dy = 0.f;
                }
                ax += dx;
                ay += dy;
                int mx = (int)ax;
                int my = (int)ay;
                ax -= (float)mx;
                ay -= (float)my;
                if (mx || my) {
                    INPUT in{};
                    in.type = INPUT_MOUSE;
                    in.mi.dwFlags = MOUSEEVENTF_MOVE;
                    in.mi.dx = mx;
                    in.mi.dy = my;
                    SendInput(1, &in, sizeof in);
                }
            } else {
                ax = ay = 0.f;
            }
            int allow = 1;
            if (g_aim_hit_on.load()) {
                int pct = g_aim_hit_pct.load();
                if (pct < 1)
                    pct = 1;
                if (pct > 100)
                    pct = 100;
                static int last_tick = 0;
                static int have_tick = 0;
                static int allow_s = 1;
                static unsigned hit_xs = 0xC3C3u;
                int tick = 0;
                int got = 0;
                if (model >= 0x10000) {
                    std::uintptr_t pm = rdu(model + off::bc_click);
                    std::uintptr_t data = rdu(pm + off::pm_data);
                    if (data >= 0x10000 && driver_read(data + off::prim_value, &tick, 4))
                        got = 1;
                }
                if (got && (!have_tick || tick != last_tick)) {
                    have_tick = 1;
                    last_tick = tick;
                    hit_xs ^= hit_xs << 13;
                    hit_xs ^= hit_xs >> 17;
                    hit_xs ^= hit_xs << 5;
                    if (!hit_xs)
                        hit_xs = 1;
                    allow_s = (int)(hit_xs % 100u) + 1 <= pct;
                }
                allow = allow_s;
            }
            /* sng: if silent aim shares the same key as aimbot, disable silent
               aim. Both firing at once snapped the player's view to garbage
               picks (twitching when sprinting + ADS). Aimbot wins on key
               collision because it's the user-visible mouse movement. */
            bool sa_vs_ab_collision = (key_sa && key_sa == key_ab && g_aim_on_ab.load());
            if (sa_down && sa_burst && silent && battle && allow && !sa_vs_ab_collision) {
                float look[2];
                float hyp = sqrtf(aimdir[0] * aimdir[0] + aimdir[2] * aimdir[2]);
                const float kPitchLimit = 1.21f;
                float pitch = -atan2f(aimdir[1], hyp);
                if (pitch >  kPitchLimit) pitch =  kPitchLimit;
                if (pitch < -kPitchLimit) pitch = -kPitchLimit;
                float yaw = atan2f(aimdir[0], aimdir[2]);
                float live[2]{};
                std::uintptr_t rot = rdu(battle + 0x40);
                if (rot >= 0x10000 && driver_read(rot + 0x10, live, 8) && std::isfinite(live[0]))
                    yaw = live[0] + std::remainderf(yaw - live[0], 6.2831855f);
                look[0] = yaw;
                look[1] = pitch;

                unsigned char one = 1;
                int zero = 0;
                std::uintptr_t inp = rdu(battle + off::battle_input);
                if (inp >= 0x10000) {
                    s_sa_input = inp;
                    driver_write(inp + off::input_shot_look, &zero, sizeof zero);
                    driver_write(inp + off::input_look, look, sizeof look);
                    driver_write(inp + off::input_look_changed, &one, 1);
                }

                std::uintptr_t sp = rdu(battle + off::battle_shot_auto);
                if (sp >= 0x10000) {
                    s_sa_sp[0] = sp;
                    driver_write(sp + off::shot_look, aimdir, 12);
                }
                sp = rdu(battle + off::battle_shot_single);
                if (sp >= 0x10000) {
                    s_sa_sp[1] = sp;
                    driver_write(sp + off::shot_look, aimdir, 12);
                }
                s_sa_wrote = 1;
            } else if (s_sa_wrote) {
                s_sa_wrote = 0;
                if (s_sa_input >= 0x10000) {
                    unsigned char z8 = 0;
                    int z32 = 0;
                    float live[2]{};
                    std::uintptr_t rot = battle ? rdu(battle + 0x40) : 0;
                    driver_write(s_sa_input + off::input_look_changed, &z8, 1);
                    driver_write(s_sa_input + off::input_shot_look, &z32, sizeof z32);
                    if (rot >= 0x10000 && driver_read(rot + 0x10, live, 8) && std::isfinite(live[0]) && std::isfinite(live[1]))
                        driver_write(s_sa_input + off::input_look, live, 8);
                }
                float z3[3] = { 0.f, 0.f, 0.f };
                if (s_sa_sp[0] >= 0x10000) driver_write(s_sa_sp[0] + off::shot_look, z3, 12);
                if (s_sa_sp[1] >= 0x10000) driver_write(s_sa_sp[1] + off::shot_look, z3, 12);
            }
            Sleep(1);
        }
        { float z3[3] = {0,0,0}; if (s_sa_sp[0] >= 0x10000) driver_write(s_sa_sp[0] + off::shot_look, z3, 12); if (s_sa_sp[1] >= 0x10000) driver_write(s_sa_sp[1] + off::shot_look, z3, 12); }
        return 0;
    }, nullptr, 0, nullptr);
    if (th)
        CloseHandle(th);
}

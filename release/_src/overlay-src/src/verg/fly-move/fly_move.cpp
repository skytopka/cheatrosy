#include "fly_move.h"
#include "esp-cache/esp_cache.h"
#include "esp-cam-get/esp_cam_get.h"
#include "offsets-load/offsets_load.h"
#include "driver-read/driver_read.h"
#include "driver-write/driver_write.h"
#include "driver-alloc/driver_alloc.h"
#include <Windows.h>
#include <cstdint>
#include <cstring>

void fly_move_start()
{
    static std::atomic<int> once{ 0 };
    if (once.exchange(1))
        return;
    CreateThread(nullptr, 0, [](void*) -> DWORD {
        const std::uintptr_t ctrl_at = 0x2D8;
        const std::uintptr_t state_at = 0x20;
        const std::uintptr_t air_y = 0x8C;
        const std::uintptr_t air_x = 0x90;
        const std::uintptr_t air_z = 0x94;
        const std::uintptr_t impulse = 0x98;
        const std::uintptr_t cfg_at = 0x50;
        const std::uintptr_t rad_vs = 0x14;
        const std::uintptr_t rad = 0x18;
        const std::uintptr_t stand_l = 0x1C;
        const std::uintptr_t crouch_l = 0x20;
        const std::uintptr_t grav_up = 0x58;
        const std::uintptr_t grav_dn = 0x5C;
        struct keep {
            std::uintptr_t cfg;
            float vs, r, stand, crouch, g0, g1;
            int have;
        };
        keep saved{};
        std::uintptr_t prev_state = 0;
        int state_held = 0;
        float hold[3]{};
        int have_pos = 0;
        int was = 0;
        unsigned long long last_ms = 0;
        auto rdu = [](std::uintptr_t a) -> std::uintptr_t {
            std::uintptr_t v = 0;
            if (a < 0x10000 || !driver_read(a, &v, 8))
                return 0;
            return v;
        };
        auto rdf = [](std::uintptr_t a, float& o) -> bool {
            return a >= 0x10000 && driver_read(a, &o, 4);
        };
        const std::uintptr_t rep_rva = 0xE6BEC0;
        const std::uintptr_t set_rva = 0x3900FE0;
        const unsigned char pro[15] = {
            0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18
        };
        std::uintptr_t cave = 0;
        std::uintptr_t hooked_ga = 0;
        auto patch = [&](std::uintptr_t site, std::uintptr_t dest) {
            unsigned char cur[15]{};
            if (!driver_read(site, cur, 15))
                return;
            if (cur[0] == 0xFF && cur[1] == 0x25)
                return;
            if (std::memcmp(cur, pro, 15))
                return;
            unsigned char jmp[15] = { 0xFF, 0x25, 0, 0, 0, 0 };
            std::memcpy(jmp + 6, &dest, 8);
            jmp[14] = 0x90;
            driver_write(site, jmp, 15);
        };
        auto arm = [&](std::uintptr_t ga) {
            if (!ga || ga == hooked_ga)
                return;
            if (!cave && !driver_alloc(cave, 0x1000))
                return;
            unsigned char z[0x20]{};
            driver_write(cave, z, 0x20);
            auto stub = [&](std::uintptr_t at, int kind, std::uintptr_t back) {
                unsigned char sc[96]{};
                int n = 0;
                auto b = [&](unsigned char x) { sc[n++] = x; };
                auto u64 = [&](std::uint64_t v) { std::memcpy(sc + n, &v, 8); n += 8; };
                b(0x48); b(0xB8); u64(kind ? cave + 8 : cave);
                if (kind) {
                    b(0x48); b(0x39); b(0x10);
                    b(0x75); b(0x18);
                    b(0x48); b(0xB8); u64(cave + 0x10);
                    b(0x4C); b(0x8B); b(0x10);
                    b(0x4C); b(0x89); b(0x11);
                    b(0x44); b(0x8B); b(0x50); b(0x08);
                    b(0x44); b(0x89); b(0x51); b(0x08);
                } else {
                    b(0x48); b(0x39); b(0x08);
                    b(0x75); b(0x01);
                    b(0xC3);
                }
                std::memcpy(sc + n, pro, 15);
                n += 15;
                b(0xFF); b(0x25); b(0); b(0); b(0); b(0);
                u64(back);
                driver_write(at, sc, n);
            };
            stub(cave + 0x40, 0, ga + rep_rva + 15);
            stub(cave + 0xA0, 1, ga + set_rva + 15);
            patch(ga + rep_rva, cave + 0x40);
            patch(ga + set_rva, cave + 0xA0);
            hooked_ga = ga;
        };
        while (g_esp_run.load()) {
            int fly_key = g_fly_key.load();
            int clip_key = g_noclip_key.load();
            int fly = g_fly_on.load() && fly_key && (GetAsyncKeyState(fly_key) & 0x8000);
            int clip = g_noclip_on.load() && clip_key && (GetAsyncKeyState(clip_key) & 0x8000);
            std::uintptr_t battle = g_battle.load();
            arm(g_ga.load());
            std::uintptr_t ctrl = 0;
            std::uintptr_t model = 0;
            if (battle) {
                std::uintptr_t ents = rdu(battle + off::battle_entities);
                std::uintptr_t player = rdu(ents + off::player);
                model = rdu(player + off::player_server);
                std::uintptr_t priv = rdu(model + off::char_private);
                std::uintptr_t at = off::priv_ctrl ? off::priv_ctrl : ctrl_at;
                ctrl = rdu(priv + at);
            }
            std::uintptr_t cfg = ctrl ? rdu(ctrl + cfg_at) : 0;
            if (saved.have && saved.cfg && saved.cfg != cfg) {
                driver_write(saved.cfg + rad_vs, &saved.vs, 4);
                driver_write(saved.cfg + rad, &saved.r, 4);
                driver_write(saved.cfg + stand_l, &saved.stand, 4);
                driver_write(saved.cfg + crouch_l, &saved.crouch, 4);
                driver_write(saved.cfg + grav_up, &saved.g0, 4);
                driver_write(saved.cfg + grav_dn, &saved.g1, 4);
                saved.have = 0;
                saved.cfg = 0;
            }
            if (cfg && !saved.have) {
                if (rdf(cfg + rad_vs, saved.vs) && rdf(cfg + rad, saved.r)
                    && rdf(cfg + stand_l, saved.stand) && rdf(cfg + crouch_l, saved.crouch)
                    && rdf(cfg + grav_up, saved.g0) && rdf(cfg + grav_dn, saved.g1)) {
                    saved.cfg = cfg;
                    saved.have = 1;
                }
            }
            if (!fly && !clip && saved.have) {
                driver_write(saved.cfg + rad_vs, &saved.vs, 4);
                driver_write(saved.cfg + rad, &saved.r, 4);
                driver_write(saved.cfg + stand_l, &saved.stand, 4);
                driver_write(saved.cfg + crouch_l, &saved.crouch, 4);
                driver_write(saved.cfg + grav_up, &saved.g0, 4);
                driver_write(saved.cfg + grav_dn, &saved.g1, 4);
            }
            int on = ctrl && model && (fly || clip);
            unsigned long long now = GetTickCount64();
            float dt = last_ms ? (float)(now - last_ms) * 0.001f : 0.f;
            if (dt < 0.f) dt = 0.f;
            if (dt > 0.05f) dt = 0.05f;
            last_ms = now;
            if (on && !was) {
                std::uintptr_t tr = rdu(model + 0x58);
                std::uintptr_t prim = rdu(ctrl + state_at);
                if (tr && driver_read(tr + 0x10, hold, 12))
                    have_pos = 1;
                prev_state = rdu(prim + off::prim_value);
                state_held = prev_state ? 1 : 0;
            }
            if (!on) {
                if (state_held && prev_state && ctrl) {
                    std::uintptr_t prim = rdu(ctrl + state_at);
                    if (prim)
                        driver_write(prim + off::prim_value, &prev_state, 8);
                }
                state_held = 0;
                prev_state = 0;
                have_pos = 0;
            }
            if (!on && cave) {
                std::uintptr_t z = 0;
                driver_write(cave, &z, 8);
                driver_write(cave + 8, &z, 8);
            }
            was = on;
            if (on && have_pos) {
                int fw = (GetAsyncKeyState('W') & 0x8000) ? 1 : 0;
                int bk = (GetAsyncKeyState('S') & 0x8000) ? 1 : 0;
                int lf = (GetAsyncKeyState('A') & 0x8000) ? 1 : 0;
                int rt = (GetAsyncKeyState('D') & 0x8000) ? 1 : 0;
                int up = (GetAsyncKeyState(VK_SPACE) & 0x8000) ? 1 : 0;
                int dn = (GetAsyncKeyState(VK_LCONTROL) & 0x8000) ? 1 : 0;
                float mx = (float)(fw - bk);
                float my = (float)(rt - lf);
                float mz = (float)(up - dn);
                int moving = mx != 0.f || my != 0.f || mz != 0.f;
                if (moving) {
                    esp_cam_sample cam{};
                    if (esp_cam_get(cam)) {
                        float sp = g_fly_speed.load();
                        if (sp < 1.f) sp = 1.f;
                        if (sp > 30.f) sp = 30.f;
                        float step = sp * dt;
                        hold[0] += (cam.fwd[0] * mx + cam.right[0] * my) * step;
                        hold[1] += (cam.fwd[1] * mx + cam.right[1] * my + mz) * step;
                        hold[2] += (cam.fwd[2] * mx + cam.right[2] * my) * step;
                    }
                }
                auto put = [&](std::uintptr_t obj, std::uintptr_t at) {
                    if (obj >= 0x10000)
                        driver_write(obj + at, hold, 12);
                };
                put(rdu(model + 0x58), 0x10);
                put(rdu(model + 0x68), 0x10);
                std::uintptr_t rep = rdu(model + 0x60);
                put(rdu(rep + 0x10), off::prim_value);
                float z3[3]{};
                std::uintptr_t vel = rdu(model + 0xB8);
                if (vel >= 0x10000)
                    driver_write(vel + 0x10, z3, 12);
                driver_write(ctrl + air_x, z3, 4);
                driver_write(ctrl + air_y, z3, 4);
                driver_write(ctrl + air_z, z3, 4);
                driver_write(ctrl + impulse, z3, 12);
                if (saved.have) {
                    float gz = 0.f;
                    driver_write(saved.cfg + grav_up, &gz, 4);
                    driver_write(saved.cfg + grav_dn, &gz, 4);
                }
                std::uintptr_t prim = rdu(ctrl + state_at);
                if (state_held && prim)
                    driver_write(prim + off::prim_value, &prev_state, 8);
                if (cave) {
                    std::uintptr_t tr = rdu(model + 0x58);
                    driver_write(cave, &model, 8);
                    driver_write(cave + 8, &tr, 8);
                    driver_write(cave + 0x10, hold, 12);
                }
                if (clip && saved.have) {
                    float tiny = 0.02f;
                    driver_write(saved.cfg + rad_vs, &tiny, 4);
                    driver_write(saved.cfg + rad, &tiny, 4);
                    driver_write(saved.cfg + stand_l, &tiny, 4);
                    driver_write(saved.cfg + crouch_l, &tiny, 4);
                }
            }
            Sleep(1);
        }
        return 0;
    }, nullptr, 0, nullptr);
}

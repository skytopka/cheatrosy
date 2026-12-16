// gui — Neverlose menu host + live diagnostic panel.
//
// All data on the diagnostic panel comes from the ported RRTool runtime
// (rr_drv_live, game_status). No more references to the stale world.hpp /
// drv.hpp / mem.hpp modules — those are replaced by the rrtool/ port.

#include "sng_gui.hpp"
#include "config.hpp"
#include "overlay.hpp"
/* sng: neverlose_menu.hpp deleted — verg's gui() replaces our menu. */
#include "image.hpp"

/* sng UI port: verg's menu entry & keybinds HUD, declared at file scope. */
void gui();
void keybinds_bar(ImU32 black, ImU32 inset);
extern int menu_on;
/* sng: aim.hpp retired — verg aim engine replaces it. HUD aim diag block below is dead-coded. */
#include <imgui.h>
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <string>
#include <atomic>

extern "C" {
    #include "rrtool/rr_mem.h"
    #include "rrtool/rr_game.h"
    #include "rrtool/rr_aim.h"
    int rr_bush_snapshot(RR_V3* pos, int* tier, int* mature, int max);
    int rr_fast_loot_count(void);
    void rr_fast_loot_sites(uint64_t* scan, uint64_t* shine, uint64_t* icon);
    int rr_fast_loot_phase(void);
    uint64_t rr_fast_loot_fastbyte(void);
    int rr_fast_loot_v2_desc_count(void);
    int rr_fast_loot_v2_patched(void);
    uint64_t rr_fast_loot_v2_class(void);
    int rr_bush_debug(int* cargo_n, int* wb_n, int* any_bush,
                     char* last_id, int last_id_cap,
                     char* first_id, int first_id_cap);
    int rr_bush_debug_ex(char* first_cls, int first_cls_cap,
                         unsigned char* wb_raw, int wb_raw_cap);
}
int weapon_icon_probe();  // C++ linkage, global scope — defined in esp.cpp

namespace sng_gui {

static char s_status[128] = "not attached";
static std::atomic<bool>          s_attached{false};
static std::atomic<std::uintptr_t> s_base{0};
static std::atomic<unsigned long> s_pid{0};
static std::atomic<int>           s_chars{0};

bool is_attached() { return s_attached.load(); }
void set_status(const char* s) { std::snprintf(s_status, sizeof s_status, "%s", s); }
void set_attached(bool v, std::uintptr_t b, unsigned long p, int c) {
    s_attached.store(v); s_base.store(b); s_pid.store(p); s_chars.store(c);
}

static void draw_diagnostic_panel() {
    ImGuiIO& io = ImGui::GetIO();
    ImVec2 sz(400.f, 420.f);
    ImVec2 p(io.DisplaySize.x - sz.x - 14.f, 14.f);
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    dl->AddRectFilled(p, ImVec2(p.x+sz.x, p.y+sz.y), IM_COL32(13,15,22,235), 10.f);
    dl->AddRect(p, ImVec2(p.x+sz.x, p.y+sz.y), IM_COL32(96,165,250,200), 10.f, 0, 1.4f);

    ImU32 ok   = IM_COL32( 80,220,120, 255);
    ImU32 bad  = IM_COL32(255, 80, 80, 255);
    ImU32 txt  = IM_COL32(220,224,232, 255);
    ImU32 sub  = IM_COL32(140,148,162, 255);
    float y = p.y + 14.f;
    dl->AddText(ImVec2(p.x+14, y), txt, "DIAGNOSTIC");  y += 18.f;
    dl->AddLine(ImVec2(p.x+14, y-2), ImVec2(p.x+sz.x-14, y-2), IM_COL32(36,42,56,255));

    char buf[160];
    int drv_ready = rr_drv_ready();
    std::snprintf(buf, sizeof buf, "driver:  %s   fps: %.0f",
                  drv_ready ? "OPEN" : "closed", io.Framerate);
    dl->AddText(ImVec2(p.x+14, y), drv_ready?ok:bad, buf); y += 16.f;

    unsigned long pid = s_pid.load();
    std::snprintf(buf, sizeof buf, "pid:     %lu", pid);
    dl->AddText(ImVec2(p.x+14, y), pid?ok:bad, buf); y += 16.f;

    std::snprintf(buf, sizeof buf, "chars:   %d", s_chars.load());
    dl->AddText(ImVec2(p.x+14, y), s_chars.load()>0?ok:sub, buf); y += 16.f;

    // Live bush count. Non-zero means CargoModel walk + Id classifier work.
    {
        RR_V3 bp[64]; int bt[64], bm[64];
        int bn = rr_bush_snapshot(bp, bt, bm, 64);
        std::snprintf(buf, sizeof buf, "bushes:  %d", bn);
        dl->AddText(ImVec2(p.x+14, y), bn>0?ok:sub, buf); y += 18.f;
    }

    char status[128] = {0};
    game_status(status, sizeof status);
    if (status[0]) {
        dl->AddText(ImVec2(p.x+14, y), sub, "game:"); y += 14.f;
        dl->AddText(ImVec2(p.x+22, y), txt, status); y += 16.f;
    }

    std::snprintf(buf, sizeof buf, "status: %s", s_status);
    dl->AddText(ImVec2(p.x+14, y), sub, buf); y += 16.f;

    double mb = (double)(unsigned long)rr_stat_bytes() / (1024.0 * 1024.0);
    std::snprintf(buf, sizeof buf, "IOCTLs: %lu   bytes: %.1f MB",
                  (unsigned long)rr_stat_calls(), mb);
    dl->AddText(ImVec2(p.x+14, y), sub, buf); y += 16.f;

    // Debug: fast-loot discovery count + site addresses + v2 class probe.
    {
        int flc = rr_fast_loot_count();
        int phase = rr_fast_loot_phase();
        uint64_t b3 = rr_fast_loot_fastbyte();
        const char* phase_s =
            phase == 0 ? "init" :
            phase == 1 ? "no module" :
            phase == 2 ? "fast-path OK" :
            phase == 3 ? "fast-path miss" :
            phase == 4 ? "scanning..." :
            phase == 5 ? "scan OK" :
            phase == 6 ? "scan miss" : "?";
        std::snprintf(buf, sizeof buf, "fast-loot: slots=%d phase=%s b3=%02X",
                      flc, phase_s,
                      b3 ? (unsigned)(b3 & 0xFF) : 0u);
        dl->AddText(ImVec2(p.x+14, y), flc>0?ok:bad, buf); y += 16.f;
        // v2: class-based descriptor patch, worker thread.
        {
            uint64_t cls = rr_fast_loot_v2_class();
            int dn = rr_fast_loot_v2_desc_count();
            int pt = rr_fast_loot_v2_patched();
            std::snprintf(buf, sizeof buf, "fastloot_v2: cls=%s desc=%d%s",
                          cls ? "ok" : "miss", dn, pt ? " PATCHED" : "");
            dl->AddText(ImVec2(p.x+14, y), (cls && dn>0) ? ok : (cls ? sub : bad), buf);
            y += 14.f;
        }
        if (flc > 0) {
            uint64_t s1=0, s2=0, s3=0;
            rr_fast_loot_sites(&s1, &s2, &s3);
            unsigned long base_lo = (unsigned long)(s1 & 0xFFFFFF);
            std::snprintf(buf, sizeof buf, "  sites: +0x%06lX/+0x%06lX/+0x%06lX",
                          (unsigned long)(s1 & 0xFFFFFF),
                          (unsigned long)(s2 & 0xFFFFFF),
                          (unsigned long)(s3 & 0xFFFFFF));
            (void)base_lo;
            dl->AddText(ImVec2(p.x+14, y), sub, buf); y += 14.f;
        }
    }

    // Bush walk diag — tells us whether the WEM dicts exist and what IL2CPP
    // is actually naming them. If cargo_n > 0 but any_bush = 0, the classifier
    // string pattern is wrong and we see the real name in first_id.
    {
        int cn = -1, wb = -1, any = 0;
        char first[32] = "-", last[32] = "-";
        int snap_n = rr_bush_debug(&cn, &wb, &any, last, sizeof last, first, sizeof first);
        std::snprintf(buf, sizeof buf, "bush walk: cargo=%d wb=%d any=%d stage=%d",
                      cn, wb, any, snap_n);
        dl->AddText(ImVec2(p.x+14, y), (cn > 0 && any) ? ok : bad, buf); y += 16.f;
        std::snprintf(buf, sizeof buf, "  first cargo id: %s", first);
        dl->AddText(ImVec2(p.x+14, y), sub, buf); y += 14.f;
        std::snprintf(buf, sizeof buf, "  last seen  id: %s",  last);
        dl->AddText(ImVec2(p.x+14, y), sub, buf); y += 16.f;

        /* Extended bush diag. first_cls = class name of entries[0].value in
         * the WEM_CARGOS dict BEFORE any filter. wb_raw = first 16 bytes of
         * the dict ptr at WEM+0xE8 (buckets/entries pointer leads). */
        char first_cls[48] = "-";
        unsigned char wb_raw[0x30] = {0};
        int wb_ok = rr_bush_debug_ex(first_cls, sizeof first_cls, wb_raw, sizeof wb_raw);
        std::snprintf(buf, sizeof buf, "  first cls: %s", first_cls);
        dl->AddText(ImVec2(p.x+14, y), sub, buf); y += 14.f;
        if (wb_ok) {
            std::snprintf(buf, sizeof buf, "  wb+0: %02X %02X %02X %02X %02X %02X %02X %02X",
                          wb_raw[0], wb_raw[1], wb_raw[2], wb_raw[3],
                          wb_raw[4], wb_raw[5], wb_raw[6], wb_raw[7]);
            dl->AddText(ImVec2(p.x+14, y), sub, buf); y += 14.f;
            std::snprintf(buf, sizeof buf, "  wb+8: %02X %02X %02X %02X %02X %02X %02X %02X",
                          wb_raw[8], wb_raw[9], wb_raw[10], wb_raw[11],
                          wb_raw[12], wb_raw[13], wb_raw[14], wb_raw[15]);
            dl->AddText(ImVec2(p.x+14, y), sub, buf); y += 14.f;
        } else {
            dl->AddText(ImVec2(p.x+14, y), sub, "  wb dict ptr: null"); y += 14.f;
        }
    }

    // Allies counter — shows how many nicknames are in the whitelist.
    {
        int ally_n = 0;
        if (g_cfg.aim_allies[0]) {
            ally_n = 1;
            for (const char* s = g_cfg.aim_allies; *s; ++s) if (*s == ',') ++ally_n;
        }
        const char* mk;
        switch (g_cfg.menu_key) {
            case 0x2D: mk = "Insert"; break;
            case VK_HOME: mk = "Home"; break;
            case VK_END: mk = "End"; break;
            case VK_F1: mk = "F1"; break;
            case VK_F2: mk = "F2"; break;
            default: {
                static char kbuf[8];
                std::snprintf(kbuf, sizeof kbuf, "0x%02X", g_cfg.menu_key);
                mk = kbuf;
            }
        }
        std::snprintf(buf, sizeof buf, "allies: %d  menu: %s", ally_n, mk);
        dl->AddText(ImVec2(p.x+14, y), sub, buf); y += 14.f;
    }

    /* sng: aim HUD diag removed — our aim.cpp retired. Verg's aim engine
       exposes its own diag via g_aim_* atomics; wire into HUD in Phase A UI port. */

    // Aim pipeline diag — exposes which stage the bone resolver fails at.
    //   battle=0  : scene scan hasn't landed (scanner busy or world not found)
    //   upd=0     : BattleEntitiesUpdater not resolved
    //   aim=0     : BattleAimTargetUpdater not resolved
    //   views=-3  : updater has null RR_OFF_VIEWS_CHARACTERS field (0x110 stale)
    //   views=-2  : dict ptr valid but u_dict parse failed (stride shift)
    //   views>=0  : character views dict count. 0 = empty scene, >0 = healthy.
    {
        uint64_t bu = 0, au = 0, bo = 0; int views = -1;
        game_aim_debug(&bu, &au, &bo, &views);
        std::snprintf(buf, sizeof buf, "battle=%s upd=%s aim=%s views=%d",
                      bo?"ok":"0", bu?"ok":"0", au?"ok":"0", views);
        dl->AddText(ImVec2(p.x+14, y),
                    (bu && au && views > 0) ? ok : bad, buf); y += 16.f;
    }

    // Debug: find the first REMOTE player and dump their weapon/role/rel.
    // Looking at slot 0 shows the local player whose weapon field is empty.
    {
        static RR_PLAYER* tmp = (RR_PLAYER*)malloc(sizeof(RR_PLAYER) * RR_MAX_PLAYERS);
        if (tmp) {
            RR_CAMERA cam{};
            int n = game_snapshot(tmp, RR_MAX_PLAYERS, &cam);
            int found = -1, aimables = 0;
            for (int i = 0; i < n; ++i) {
                if (tmp[i].valid && !tmp[i].dead && !tmp[i].local &&
                    !tmp[i].is_loot && !tmp[i].is_vehicle) {
                    if (found < 0) found = i;
                    if (tmp[i].nbones) ++aimables;
                }
            }
            if (found >= 0) {
                std::snprintf(buf, sizeof buf, "p[%d] role=%s weap=%s hp=%d%s",
                              found,
                              tmp[found].role[0]   ? tmp[found].role   : "-",
                              tmp[found].weapon[0] ? tmp[found].weapon : "-",
                              tmp[found].health,
                              tmp[found].knocked ? " KNOCKED" : "");
                dl->AddText(ImVec2(p.x+14, y), txt, buf); y += 16.f;
                std::snprintf(buf, sizeof buf, "  nbones=%d full_rig=%d dist=%.0fm",
                              tmp[found].nbones, tmp[found].full_rig, tmp[found].dist);
                dl->AddText(ImVec2(p.x+14, y), sub, buf); y += 16.f;
            } else {
                dl->AddText(ImVec2(p.x+14, y), sub, "no remote player visible"); y += 16.f;
            }
            std::snprintf(buf, sizeof buf, "aim-able (has bones): %d  cam_fov=%s",
                          aimables, cam.valid ? "ok" : "stale");
            dl->AddText(ImVec2(p.x+14, y), aimables > 0 ? ok : bad, buf); y += 16.f;

            // Icon load probe — fixed exe-relative path to jp7_m1.png. If this
            // is "ok" the loader + path + WIC all work; a remaining black box
            // on live players means the weapon-string -> basename map is off.
            int probe = ::weapon_icon_probe();
            std::snprintf(buf, sizeof buf, "icon probe (jp7_m1): %s",
                          probe==1?"OK":(probe==-1?"FAIL (WIC/path)":"skipped"));
            dl->AddText(ImVec2(p.x+14, y), probe==1?ok:bad, buf);
        }
    }
}

void draw() {
    menu_on = overlay::g_ov.show_menu ? 1 : 0;
    if (overlay::g_ov.show_menu) {
        static ID3D11ShaderResourceView* s_avatar = nullptr;
        static bool s_avatar_tried = false;
        if (!s_avatar_tried && overlay::g_ov.dev) {
            s_avatar_tried = true;
            // Exe-relative load. The exe dir is the only reliable anchor
            // across Explorer / batch / scheduled-task launches.
            wchar_t exe[MAX_PATH]{};
            GetModuleFileNameW(nullptr, exe, MAX_PATH);
            std::wstring dir = exe;
            size_t slash = dir.find_last_of(L"\\/");
            if (slash != std::wstring::npos) dir.resize(slash + 1);
            const wchar_t* rels[] = {
                L"assets\\avatar.jpg", L"assets\\avatar.png"
            };
            for (const wchar_t* r : rels) {
                std::wstring full = dir + r;
                s_avatar = load_image_srv(overlay::g_ov.dev, full.c_str());
                if (s_avatar) break;
            }
        }
        /* sng UI port: swapped from RenderNeverloseMenu to verg's gui().
           Forward-decl at global scope so lookup escapes `namespace sng_gui {`. */
        ::gui();
    }
    ::keybinds_bar(IM_COL32(0, 0, 0, 255), IM_COL32(14, 15, 20, 255));
    // Draw the diagnostic HUD whenever debug_hud is on — not just when the
    // menu is open. Users can't debug what they can't see.
    if (g_cfg.debug_hud) draw_diagnostic_panel();
}

} // namespace gui

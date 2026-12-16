#include "esp_cache.h"
#include "esp-camera/esp_camera.h"
#include "world-read/world_read.h"
#include "aim-write/aim_write.h"
#include "no-recoil/no_recoil.h"
#include "fly-move/fly_move.h"
#include "cam-mod/cam_mod.h"
#include "esp-reader/esp_reader.h"
#include "esp-resolver/esp_resolver.h"
#include "esp-snap-put/esp_snap_put.h"
#include "offsets-load/offsets_load.h"
#include "driver-read/driver_read.h"
#include "driver-connect/driver_connect.h"
#include "comm-init/comm_init.h"
#include "diag-hitch/diag_hitch.h"
#include <Windows.h>
#include <TlHelp32.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <mutex>

#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif

std::atomic<int> g_esp_run{ 0 };
std::atomic<unsigned long> g_esp_pid{ 0 };
std::atomic<int> g_esp_box{ 0 };
std::atomic<int> g_esp_box_type{ 0 };
std::atomic<int> g_esp_fill{ 0 };
std::atomic<int> g_esp_cat{ 0 };
std::atomic<int> g_esp_skel{ 1 };
std::atomic<int> g_esp_name{ 1 };
std::atomic<int> g_esp_head{ 0 };
std::atomic<int> g_esp_dbg{ 0 };
std::atomic<int> g_esp_item{ 1 };
std::atomic<int> g_esp_item_mode{ 3 };
std::atomic<unsigned> g_esp_item_col{ 0xffffffff };
std::atomic<int> g_esp_dist{ 1 };
std::atomic<int> g_esp_max_dist{ 300 };
std::atomic<unsigned> g_esp_dist_col{ 0xffffffff };
std::atomic<unsigned> g_esp_box_col{ 0xffffffff };
std::atomic<unsigned> g_esp_fill_col{ 0x59ffffff };std::atomic<unsigned> g_esp_skel_col{ 0xffffffff };
std::atomic<unsigned> g_esp_name_col{ 0xffffffff };
std::atomic<unsigned> g_esp_head_col{ 0xffffffff };
std::atomic<int> g_esp_w{ 0 };
std::atomic<int> g_esp_h{ 0 };
std::atomic<int> g_esp_fps{ 0 };
std::atomic<int> g_esp_hz{ 0 };
esp_frame g_esp_slot[3]{};
std::atomic<int> g_esp_mid{ 0 };
esp_frame g_esp_last{};
std::atomic<std::uintptr_t> g_cam_obj{ 0 };
std::atomic<std::uintptr_t> g_cam_fov_obj{ 0 };
std::atomic<int> g_resolve_us{ 0 };
std::atomic<int> g_read_us{ 0 };
std::atomic<std::uintptr_t> g_ga{ 0 };
std::atomic<std::uintptr_t> g_battle{ 0 };
std::atomic<std::uintptr_t> g_updater{ 0 };
std::atomic<int> g_world_epoch{ 0 };
std::atomic<int> g_world_probe{ 0 };
std::atomic<int> g_aim_on{ 0 };
std::atomic<int> g_aim_key{ 0 };
std::atomic<int> g_aim_on_sa{ 0 };
std::atomic<int> g_aim_on_ab{ 0 };
std::atomic<int> g_aim_target_id{ -1 };
std::atomic<int> g_esp_target_hl{ 1 };
std::atomic<unsigned> g_esp_target_col{ 0xff01d5fcu };
std::atomic<int> g_aim_key_sa{ 0 };
std::atomic<int> g_aim_key_ab{ 0 };
std::atomic<int> g_aim_dist{ 1000 };
std::atomic<int> g_aim_tracer{ 0 };
std::atomic<unsigned> g_aim_tracer_col{ 0xffffffffu };
std::atomic<int> g_aim_skip_team{ 1 };
std::atomic<int> g_aim_tgt_on{ 0 };
std::atomic<float> g_aim_tgt_x{ 0.f };
std::atomic<float> g_aim_tgt_y{ 0.f };
std::atomic<int> g_aim_type{ 1 };
std::atomic<float> g_aim_smooth{ 2.f };
std::atomic<float> g_aim_speed{ 5.f };
std::atomic<int> g_aim_pred_x{ 0 };
std::atomic<int> g_aim_pred_y{ 1 };
std::atomic<int> g_aim_bone{ 0 };
std::atomic<int> g_aim_bone_mode{ 0 };
std::atomic<unsigned> g_aim_bone_mask{ 15 };
std::atomic<int> g_aim_part{ -1 };
std::atomic<int> g_aim_rand_bone{ 0 };
std::atomic<int> g_aim_rand_us{ 200000 };
std::atomic<int> g_aim_sticky{ 0 };
std::atomic<int> g_aim_closest{ 0 };
std::atomic<int> g_aim_skip_ko{ 0 };
std::atomic<int> g_aim_skip_ko_ab{ 0 };
std::atomic<int> g_aim_hit_on{ 0 };
std::atomic<int> g_aim_hit_pct{ 100 };
std::atomic<int> g_aim_fov{ 0 };
std::atomic<unsigned> g_aim_fov_col{ 0xffffffff };
std::atomic<int> g_aim_fov_r{ 150 };
std::atomic<int> g_aim_fov_style{ 1 };
std::atomic<int> g_aim_mask{ 7 };
std::atomic<int> g_aim_los_on{ 0 };   /* sng: wall check gate */
std::atomic<int> g_aim_spread{ 0 };
std::atomic<int> g_nr_on{ 0 };
std::atomic<int> g_fly_on{ 0 };
std::atomic<int> g_fly_key{ 0 };
std::atomic<float> g_fly_speed{ 8.f };
std::atomic<int> g_noclip_on{ 0 };
std::atomic<int> g_noclip_key{ 0 };
std::atomic<int> g_esp_skip_fac{ 0 };
std::atomic<int> g_esp_friend{ 0 };
std::atomic<int> g_esp_friend_mode{ 0 };
std::atomic<unsigned> g_esp_friend_col{ 0xff66ff66u };
std::atomic<int> g_pl_open{ 0 };
std::atomic<std::uintptr_t> g_game_hwnd{ 0 };
std::atomic<int> g_tb_on{ 0 };
std::atomic<int> g_tb_mode{ 0 };
std::atomic<int> g_tb_key{ 0 };
std::atomic<int> g_tb_active{ 0 };
std::atomic<int> g_tb_who{ 7 };
std::atomic<unsigned> g_tb_bones{ 1u };
std::atomic<int> g_tb_delay_ms{ 15 };
std::atomic<int> g_tb_cd_ms{ 120 };
std::atomic<int> g_tb_scale{ 85 };
std::atomic<int> g_tb_dist{ 300 };
std::atomic<int> g_tb_hit_pct{ 100 };
std::atomic<int> g_tb_skip_team{ 1 };
std::atomic<int> g_tb_skip_friends{ 1 };
std::atomic<int> g_tb_skip_ko{ 1 };
std::atomic<int> g_tb_skip_veh{ 1 };
std::atomic<int> g_tb_req_ads{ 0 };
namespace {
    struct friend_entry {
        int id;
        char name[40];
        bool used;
    };
    std::mutex g_fr_mtx;
    friend_entry g_fr_list[64]{};
    std::atomic<int> g_fr_n{ 0 };

    bool friend_match(const friend_entry& s, int id, const char* name)
    {
        if (!s.used)
            return false;
        if (id > 0 && s.id == id)
            return true;
        if (name && name[0] && s.name[0] && _stricmp(s.name, name) == 0)
            return true;
        return false;
    }
}
bool esp_friend_has(int id, const char* name)
{
    if (g_fr_n.load(std::memory_order_relaxed) <= 0)
        return false;
    std::lock_guard<std::mutex> lk(g_fr_mtx);
    for (const auto& s : g_fr_list) {
        if (friend_match(s, id, name))
            return true;
    }
    return false;
}
void esp_friend_set(int id, const char* name, bool on)
{
    if (id <= 0 && (!name || !name[0]))
        return;
    std::lock_guard<std::mutex> lk(g_fr_mtx);
    int free_i = -1;
    int hit_i = -1;
    for (int i = 0; i < 64; i++) {
        if (friend_match(g_fr_list[i], id, name)) {
            if (!on)
                g_fr_list[i] = {};
            else if (hit_i < 0)
                hit_i = i;
        } else if (free_i < 0 && !g_fr_list[i].used) {
            free_i = i;
        }
    }
    if (on) {
        int dst = hit_i >= 0 ? hit_i : (free_i >= 0 ? free_i : 0);
        g_fr_list[dst].used = true;
        if (id > 0)
            g_fr_list[dst].id = id;
        if (name && name[0]) {
            std::snprintf(g_fr_list[dst].name, sizeof g_fr_list[dst].name, "%s", name);
        }
    }
    int cnt = 0;
    for (const auto& s : g_fr_list)
        if (s.used)
            cnt++;
    g_fr_n.store(cnt, std::memory_order_relaxed);
}
int esp_friend_count()
{
    return g_fr_n.load(std::memory_order_relaxed);
}
int esp_friend_list(char out[][40], int max)
{
    if (!out || max <= 0)
        return 0;
    std::lock_guard<std::mutex> lk(g_fr_mtx);
    int n = 0;
    for (const auto& s : g_fr_list) {
        if (!s.used || !s.name[0])
            continue;
        std::snprintf(out[n], 40, "%s", s.name);
        if (++n >= max)
            break;
    }
    return n;
}
void esp_friend_sync_from_csv(const char* csv)
{
    if (!csv || !csv[0])
        return;
    const char* p = csv;
    while (*p) {
        while (*p == ' ' || *p == '\t' || *p == ',')
            ++p;
        if (!*p)
            break;
        char name[40]{};
        int k = 0;
        while (*p && *p != ',' && k < 39)
            name[k++] = *p++;
        while (k > 0 && (name[k - 1] == ' ' || name[k - 1] == '\t'))
            name[--k] = 0;
        name[k] = 0;
        if (name[0])
            esp_friend_set(0, name, true);
    }
}
void esp_friend_to_csv(char* out, int cap)
{
    if (!out || cap <= 0)
        return;
    out[0] = 0;
    std::lock_guard<std::mutex> lk(g_fr_mtx);
    int pos = 0;
    for (const auto& s : g_fr_list) {
        if (!s.used || !s.name[0])
            continue;
        int len = (int)std::strlen(s.name);
        if (pos > 0) {
            if (pos + 1 + len >= cap)
                break;
            out[pos++] = ',';
        } else if (len >= cap) {
            break;
        }
        std::memcpy(out + pos, s.name, (size_t)len);
        pos += len;
        out[pos] = 0;
    }
}
int g_party_id[16]{};
std::atomic<int> g_party_n{ 0 };
std::atomic<int> g_esp_self_role{ 0 };
std::atomic<int> g_self_id{ 0 };
char g_self_nick[2][40]{};
std::atomic<int> g_self_nick_i{ 0 };
std::atomic<int> g_esp_fac_on[3] = { { 1 }, { 1 }, { 1 } };
std::atomic<unsigned> g_esp_fac_box[3] = { { 0xffff8c40u }, { 0xff1e96ffu }, { 0xffffffffu } };
std::atomic<unsigned> g_esp_fac_name[3] = { { 0xffff8c40u }, { 0xff1e96ffu }, { 0xffffffffu } };
std::atomic<unsigned> g_esp_fac_el[3] = { { 63u }, { 63u }, { 63u } };
std::atomic<unsigned> g_esp_flag_mask{ (1u << 11) - 1 };
std::atomic<unsigned> g_esp_flag_col{ 0xffffffffu };
std::atomic<int> g_scr_radar{ 0 };
std::atomic<int> g_scr_arrow{ 0 };
std::atomic<int> g_scr_arrow_dist{ 120 };
std::atomic<int> g_scr_world_a{ 0 };
std::atomic<int> g_scr_world_b{ 500 };
std::atomic<unsigned> g_scr_arrow_who{ 7 };
std::atomic<unsigned> g_scr_arrow_mask{ 31 };
std::atomic<unsigned> g_scr_arrow_col{ 0xffffffffu };
std::atomic<int> g_scr_radar_range{ 500 };
std::atomic<unsigned> g_scr_radar_who{ 7 };
std::atomic<unsigned> g_scr_radar_mask{ 13 };
std::atomic<int> g_cham_on{ 0 };
std::atomic<int> g_cham_mat{ 0 };
std::atomic<unsigned> g_cham_col{ 0xff0000ffu };
std::atomic<int> g_cham_wall{ 0 };
std::atomic<unsigned> g_cham_wall_col{ 0xffffa000u };
void esp_cache()
{
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_NORMAL);
    esp_camera_start();
    world_read_start();
    aim_write_start();
    no_recoil_start();
    fly_move_start();
    cam_mod_start();

    auto st = std::make_unique<esp_state>();
    esp_state& s = *st;
    s.buf.resize(0x100000);
    s.sbuf.resize(0x20000);
    s.sp.reserve(16384);
    esp_frame fr{};
    const esp_frame z{};
    ULONGLONG hz_t = 0;
    ULONGLONG starve_t = GetTickCount64();
    int hz_n = 0;
    long long last_pub = 0;
    HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    if (!timer)
        timer = CreateWaitableTimerW(nullptr, FALSE, nullptr);
    LARGE_INTEGER qf{};
    QueryPerformanceFrequency(&qf);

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
    auto mark_hz = [&]() {
        ULONGLONG t = GetTickCount64();
        if (!hz_t)
            hz_t = t;
        hz_n++;
        if (t - hz_t >= 1000) {
            g_esp_hz.store(hz_n);
            hz_n = 0;
            hz_t = t;
        }
    };
    auto drop = [&](int why) {
        s.battle = 0;
        s.updater = 0;
        s.ok = 0;
        s.n = 0;
        s.cam = 0;
        s.bad = 0;
        s.sc = {};
        s.ups.clear();
        s.upd_t = 0;
        s.resolve_due = 0;
        s.resolve_retry = 0;
        g_battle.store(0);
        g_updater.store(0);
        g_diag[dg_drops].fetch_add(1);
        g_diag[dg_why].store(why);
    };
    auto pace = [&](const LARGE_INTEGER& t0) {
        if (!qf.QuadPart) {
            Sleep(1);
            return;
        }
        LARGE_INTEGER t1{};
        QueryPerformanceCounter(&t1);
        long long us = ((t1.QuadPart - t0.QuadPart) * 1000000ll) / qf.QuadPart;
        long long remain = 7000 - us;
        if (remain <= 0)
            return;
        if (!timer) {
            Sleep(1);
            return;
        }
        LARGE_INTEGER due{};
        due.QuadPart = -(remain * 10);
        if (!SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE)) {
            Sleep(1);
            return;
        }
        WaitForSingleObject(timer, 20);
    };

    while (g_esp_run.load()) {
        LARGE_INTEGER t0{};
        QueryPerformanceCounter(&t0);
        if (!g_esp_box.load() && !g_esp_fill.load() && !g_esp_cat.load() && !g_esp_skel.load() && !g_esp_name.load() && !g_esp_head.load() && !g_esp_item.load() && !g_esp_dist.load() && !g_esp_flag_mask.load() && !g_esp_friend.load() && !g_cham_on.load() && !g_cham_wall.load() && !g_aim_on.load() && !g_tb_on.load() && !g_pl_open.load() && !g_scr_radar.load() && !g_scr_arrow.load() && esp_friend_count() <= 0) {
            Sleep(30);
            continue;
        }
        unsigned long pid = g_esp_pid.load();
        if (!pid) {
            Sleep(200);
            continue;
        }
        if (!s.ga)
            modbase(pid);
        if (s.ga)
            g_ga.store(s.ga);
        if (!s.ga) {
            Sleep(200);
            continue;
        }
        if (!s.klass)
            s.klass = rdu(s.ga + off::battle_model_ti);
        if (!s.upk)
            s.upk = rdu(s.ga + off::updater_ti);
        if (!s.klass) {
            Sleep(200);
            continue;
        }
        if (s.battle)
            g_battle.store(s.battle);
        if (s.updater)
            g_updater.store(s.updater);

        if (s.battle && !s.ok) {
            std::uintptr_t cls = rdu(s.battle);
            if (cls && cls != s.klass) {
                if (++s.bad >= 25)
                    drop(1);
                pace(t0);
                continue;
            }
            if (cls)
                s.bad = 0;
        }

        int sr = esp_resolver(s, pid);
        if (!s.battle) {
            if (sr < 0)
                Sleep(50);
            else
                pace(t0);
            continue;
        }
        if (sr == 2 && s.n == 0) {
            esp_snap_put(z);
            mark_hz();
            starve_t = GetTickCount64();
        } else if (s.n > 0) {
            int r = esp_reader(s, fr);
            if (r < 0) {
                drop(2);
                pace(t0);
                continue;
            }
            if (r > 0) {
                esp_snap_put(fr);
                mark_hz();
                starve_t = GetTickCount64();
                if (last_pub) {
                    int gap = (int)((fr.qpc - last_pub) * 1000 / qf.QuadPart);
                    if (gap > g_diag[dg_rd_gap].load())
                        g_diag[dg_rd_gap].store(gap);
                }
                last_pub = fr.qpc;
            }
        }
        if (s.n > 0 && GetTickCount64() - starve_t > 5000) {
            /* Do NOT re-run comm_init()/driver_connect() here. The rr_mem
             * channel is shared with the ESP reader and skin worker; resetting
             * g_comm/g_drv_up underneath them caused transient read failures
             * and silent ESP dropouts. Let the main reader own reconnects. */
            drop(3);
            starve_t = GetTickCount64();
        }
        pace(t0);
    }
    if (timer)
        CloseHandle(timer);
}

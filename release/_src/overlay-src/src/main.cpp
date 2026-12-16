// sng rob run cheat — overlay entrypoint.
//
// Reader pulls RR_PLAYER arrays + RR_CAMERA from the RRTool-backed game walker.
// Render thread reads the published snapshot and hands it to esp/aim.
// Menu lives in neverlose_menu.cpp and writes to g_cfg; sng_bridge mirrors that
// into the BR_Config the ported RRTool reads from.

#include "overlay.hpp"
#include "esp.hpp"
#include "verg/esp-cache/esp_cache.h"
#include "verg/esp-snap-get/esp_snap_get.h"
#include "verg/cam-mod/cam_mod.h"
#include "verg/offsets-load/offsets_load.h"
/* sng: aim.hpp retired — verg aim engine replaces it. */
#include "sng_gui.hpp"
#include "config.hpp"
#include "sng_session.hpp"

extern "C" {
    #include "rrtool/rr_mem.h"
    #include "rrtool/rr_game.h"
    #include "rrtool/rr_chain.h"
    #include "rrtool/rr_los.h"
    #include "rrtool/rr_skin.h"
    void sng_br_init(void);
    void sng_sync_to_br(void);
    void rr_bush_refresh(uint64_t world);
    void rr_fast_loot_tick(int enabled);
    void rr_fast_loot_v2_tick(int enabled);
    void rr_fast_loot_dump(void);
    void rr_fast_loot_dump_reset(void);
    void rr_antiflash_tick(int enabled);
    int  rr_fast_loot_count(void);
    void sng_set_auto_loot_last_count(int cnt);
}

#include <windows.h>
#include <timeapi.h>
#pragma comment(lib, "winmm.lib")
#include <thread>
#include <atomic>
#include <mutex>
#include <vector>
#include <string>
#include <wincrypt.h>
#include <shellapi.h>
#pragma comment(lib, "crypt32.lib")
#pragma comment(lib, "shell32.lib")

/* Verg engine entry + atomics we drive from the reader thread. */
void esp_cache();  /* C++ linkage - his .cpp doesn't use extern "C" */
void esp_draw();   /* owner's esp_cache/esp_frame renderer */
/* sng: fast snapshot adapter - pulls from verg's esp-cache into RR_PLAYER[]. */
extern "C" int sng_snapshot_from_verg(RR_PLAYER* out, int max, RR_CAMERA* cam);
extern "C" void rrtool_crosshair_tick(int);
extern std::atomic<int>           g_esp_run;
extern std::atomic<unsigned long> g_esp_pid;
extern void verg_bridge_sync();

static std::atomic<bool> g_run{true};
// Double-buffered player snapshot. Reader fills the back buffer, flips.
// Renderer reads the front without copying: ~55 MB/s saved at 144 Hz.
static std::mutex        g_mu;
static RR_CAMERA         g_cam{};
static std::vector<RR_PLAYER> g_players_buf[2];
static std::atomic<int>  g_players_front{0};
static std::atomic<uint32_t> g_players_gen{0};

/* Use the owner's fast esp_frame renderer for players. Our rr_game snapshot
 * remains available as a fallback for vehicle/bag extras, but it competes
 * with his reader and is the main lag source. */
static const bool s_use_owner_esp = true;

/* Build an RR_CAMERA from the owner esp_frame for our bush overlay. The owner
 * renderer uses its own camera; this is only for features that still need the
 * RR_CAMERA shape. */
static bool sng_owner_cam(RR_CAMERA& c) {
    esp_frame f{};
    if (!esp_snap_get(f) || f.fov < 5.f || f.fov > 170.f) return false;
    c.pos.x = f.cam[0]; c.pos.y = f.cam[1]; c.pos.z = f.cam[2];
    c.fwd.x = f.fwd[0]; c.fwd.y = f.fwd[1]; c.fwd.z = f.fwd[2];
    c.right.x = f.right[0]; c.right.y = f.right[1]; c.right.z = f.right[2];
    c.up.x = f.up[0]; c.up.y = f.up[1]; c.up.z = f.up[2];
    c.rot.w = 1.f;
    c.fov = f.fov;
    c.valid = 1;
    return true;
}

/* Skin worker wake event. The UI queues a request directly with
 * rr_skin_request_apply_ex(); this wakes the worker immediately instead of
 * waiting for the 500 ms guard tick. */
static HANDLE g_skin_wake = NULL;
extern "C" void sng_skin_kick(void) {
    if (g_skin_wake) SetEvent(g_skin_wake);
}

// Breadcrumb helper forward decl so the reader's crash handler can log.
static void boot_crumb(const char* msg);

// Reader thread body — wrapped in __try. On 24H2 some kernel reads return
// garbage pointers that AV in the game walk; instead of killing the whole
// overlay, log the exception to status.log and respawn the loop so the user
// still sees whatever data IS good.
static void reader_thread_body();
static void reader_thread() {
    int crashes = 0;
    while (g_run.load() && crashes < 50) {
        DWORD caught_code = 0;
        __try {
            reader_thread_body();
            break; /* clean exit */
        } __except (caught_code = GetExceptionCode(), EXCEPTION_EXECUTE_HANDLER) {
            ++crashes;
            char buf[128];
            _snprintf_s(buf, sizeof buf, _TRUNCATE,
                "reader AV caught #%d code=0x%08lX — restarting loop",
                crashes, (unsigned long)caught_code);
            boot_crumb(buf);
            Sleep(200);
        }
    }
    if (crashes >= 50) {
        boot_crumb("reader thread gave up after 50 AVs");
        g_run.store(false);
    }
}

static void reader_thread_body() {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
    bool attached = false;

    while (g_run.load()) {
        if (!attached) {
            /* sng egor transport: must attach to target BEFORE opening driver. */
            if (!rr_attach("ROB RUN.exe")) {
                static int logged = 0;
                if (!logged) { logged = 1; boot_crumb("attach: ROB RUN.exe not found in process list"); }
                sng_gui::set_status("waiting for ROB RUN.exe"); Sleep(500); continue;
            }
            {
                static int logged = 0;
                if (!logged) {
                    logged = 1;
                    char buf[96];
                    _snprintf_s(buf, sizeof buf, _TRUNCATE, "attach: found ROB RUN.exe pid=%lu", (unsigned long)g_rr_pid);
                    boot_crumb(buf);
                }
            }
            if (!rr_drv_open()) { sng_gui::set_status("driver not mapped"); Sleep(500); continue; }
            /* sng diagnostic: fires once per successful bind. Lets smoke tests
               confirm the driver <-> overlay handshake completed. */
            {
                static int s_bind_logged = 0;
                if (!s_bind_logged) {
                    char buf[160];
                    _snprintf_s(buf, sizeof buf, _TRUNCATE,
                        "driver bound: pid=%lu base=0x%llX peb=0x%llX",
                        (unsigned long)g_rr_pid,
                        (unsigned long long)rr_image_base(),
                        (unsigned long long)rr_peb());
                    boot_crumb(buf);
                    s_bind_logged = 1;
                }
            }
            uint64_t base = 0; uint32_t size = 0;
            if (!rr_module("GameAssembly.dll", &base, &size) || !base) {
                sng_gui::set_status("waiting for GameAssembly.dll");
                Sleep(500); continue;
            }
            // Optional chain file. Not required: game_init re-discovers from
            // runtime hints and class-scan, exactly like MI5's build does.
            // This just skips a scan if the hints are already fresh.
            chain_load("robrun_chain.txt");
            if (!game_init()) { sng_gui::set_status("discovering world"); Sleep(300); continue; }
            attached = true;
            sng_gui::set_attached(true, (std::uintptr_t)base, (unsigned long)g_rr_pid, 0);
            sng_gui::set_status("attached");
        }

        // Push live config into BR_Config BEFORE each snapshot — RRTool reads
        // settings mid-scan to decide whether to walk loot/vehicles.
        sng_sync_to_br();
        // Pipe our cfg into verg's atomic globals so his aim/esp engine
        // sees the latest UI state. Called every tick, ~zero cost.
        verg_bridge_sync();

        // LOS runtime: only needed when aim visibility-check is on. Our chams
        // are wire-chams (no occlusion test on the GPU side), so cham_on does
        // not need the LOS runtime running.
        static int s_los_on = 0;
        int want_los = g_cfg.aim_visible_only;
        if (want_los && !s_los_on) { rr_los_start(); s_los_on = 1; }
        else if (!want_los && s_los_on) { rr_los_stop();  s_los_on = 0; }

        // RR_PLAYER is ~6KB each × 320 = 1.9MB. Allocate on the heap, once,
        // per thread. Thread stack is 1MB by default so stack-allocating this
        // blows up immediately (0xC00000FD).
        static RR_PLAYER* buf = (RR_PLAYER*)malloc(sizeof(RR_PLAYER) * RR_MAX_PLAYERS);
        if (!buf) { Sleep(100); continue; }
        RR_CAMERA cam{};
        ULONGLONG t_snap0 = GetTickCount64();
        /* sng: ESP snapshot path.
           Path A (verg's esp-cache adapter) broke aim/chams/radar/arrows
           because esp_frame doesn't carry many of RR_PLAYER's fields
           (health, vehicle data, cham matrices, relationships). Reverted to
           rr_game.c::game_snapshot as default. Adapter kept for reference
           — define USE_VERG_SNAPSHOT to re-enable (will break many features
           until the adapter learns to fill every RR_PLAYER field). */
#ifdef USE_VERG_SNAPSHOT
        int n = sng_snapshot_from_verg(buf, RR_MAX_PLAYERS, &cam);
#else
        int n = 0;
        if (!s_use_owner_esp) {
            n = game_snapshot(buf, RR_MAX_PLAYERS, &cam);
        } else {
            sng_owner_cam(cam);
        }
#endif
        ULONGLONG t_snap1 = GetTickCount64();

        /* Publish the fresh snapshot IMMEDIATELY. Per-tick maintenance below
         * (skin context walk, bush/loot refresh) used to run before this flip;
         * once op 12 made rr_skin_on_tick() do real reads, that delayed ESP by
         * 10-20 s and then froze it. Renderer sees the new frame now.
         *
         * sng: hold the last-good snapshot for up to 1s when n==0 while we
         * still have players cached. World resets / lobby load transitions
         * briefly return 0, which otherwise flashes ESP off. */
        {
            static ULONGLONG s_last_good = 0;
            static RR_CAMERA s_last_cam{};
            int front_now = g_players_front.load(std::memory_order_relaxed);
            size_t prev_n = g_players_buf[front_now].size();
            ULONGLONG nowp = GetTickCount64();
            bool skip_publish = (n == 0 && prev_n > 0 && s_last_good != 0 && nowp - s_last_good < 1000);
            if (cam.valid) s_last_cam = cam;
            if (!skip_publish) {
                int back = 1 - front_now;
                g_players_buf[back].assign(buf, buf + n);
                std::lock_guard<std::mutex> lk(g_mu);
                g_cam = cam.valid ? cam : s_last_cam;
                g_players_front.store(back, std::memory_order_release);
                g_players_gen.fetch_add(1, std::memory_order_release);
                if (n > 0) s_last_good = nowp;
            }
        }
        sng_gui::set_attached(true, 0, (unsigned long)g_rr_pid, n);

        /* Bush cache is our own; it does not need the player snapshot. Keep it
         * alive in owner-ESP mode on a slow timer. */
        static ULONGLONG s_last_bush = 0;
        ULONGLONG nowb = GetTickCount64();
        if (g_cfg.bushes_enable && nowb - s_last_bush > 1000) {
            s_last_bush = nowb;
            uint64_t world = game_world_addr();
            if (!world) {
                uintptr_t bat = g_battle.load();
                uint64_t ents = bat ? rr_u64(bat + off::battle_entities) : 0;
                world = ents ? rr_u64(ents + off::world_entities) : 0;
            }
            rr_bush_refresh(world);
        }

        /* sng: fast loot + anti-flash moved OUT of the s_use_owner_esp gate.
         * They're ~handful of float writes per 500ms — negligible driver
         * contention vs esp_cache's scatter reads. Gating them off broke the
         * user's "fast loot toggle fires but doesn't do anything" symptom. */
        {
        static ULONGLONG s_last_fl = 0;
        static int       s_last_fl_state = 0;
        if (nowb - s_last_fl > 500 || s_last_fl_state != (g_cfg.fast_loot ? 1 : 0)) {
            s_last_fl = nowb;
            s_last_fl_state = g_cfg.fast_loot ? 1 : 0;
            int fl_on = g_cfg.fast_loot ? 1 : 0;
            int mode  = fl_on ? g_cfg.fast_loot_mode : 2;
            /* One mode, one implementation. Mode 0 = v1 (opcode patch + direct
             * data path). Mode 1 = rrtool_fast_loot_v2.c, which also records the
             * original durations and restores them on disable. Running both in
             * the same mode double-wrote the same floats and left the entry
             * without restore bookkeeping winning. */
            rr_fast_loot_tick    (mode == 0 ? 1 : 0);
            rr_fast_loot_v2_tick (mode == 1 ? 1 : 0);
            rr_antiflash_tick(g_cfg.anti_flash ? 1 : 0);
            static ULONGLONG s_last_dump = 0;
            if (nowb - s_last_dump > 60000) {
                s_last_dump = nowb;
                rr_fast_loot_dump_reset();
                rr_fast_loot_dump();
            }
        }
        }

        /* Below remains gated — game_snapshot + FOV writes + auto-loot all
         * hammer the same channel as his esp_cache reader. */
        if (!s_use_owner_esp) {

        /* FOV override — write Cinemachine lens every tick when set. Cheap
         * (~1 IOCTL) and persistent across camera blends which otherwise
         * re-blend our value away within a few frames. */
        extern volatile int g_sng_fov_live;
        {
            static bool s_fov_was_on = false;
            bool fov_on = (g_cfg.view_fov > 0 && g_cfg.view_fov <= 170);
            if (fov_on) {
                int ok = game_set_fov((float)g_cfg.view_fov);
                g_sng_fov_live = ok;
                s_fov_was_on = true;
            } else {
                /* Toggle went off: put the camera back. Without this the lens
                 * keeps the last value we wrote and the button looks dead. */
                if (s_fov_was_on && game_reset_fov()) {
                    s_fov_was_on = false;
                    sng_gui::set_status("fov restored");
                }
                g_sng_fov_live = -1;  /* disabled */
            }
        }

        /* Auto-loot by rarity on keybind (e.g., press/hold 'B' to vacuum matching rarity items). */
        if (g_cfg.auto_loot_enable && g_cfg.auto_loot_key > 0 && g_cfg.auto_loot_rarity_mask != 0) {
            static ULONGLONG s_last_al = 0;
            if ((GetAsyncKeyState(g_cfg.auto_loot_key) & 0x8000) != 0 && (nowb - s_last_al >= 150ULL)) {
                s_last_al = nowb;
                int al_ok = 0, al_skip = 0;
                rr_loot_vacuum_rarity(g_cfg.auto_loot_rarity_mask, 0, &al_ok, &al_skip);
                if (al_ok > 0) {
                    sng_set_auto_loot_last_count(al_ok);
                    sng_gui::set_status("auto-looted matching rarity items");
                }
            }
        }
        } /* !s_use_owner_esp */

        /* sng: skin ticking lives on its OWN thread now. In the last test a
         * single rr_skin_on_tick() blocked for 60+ seconds inline and froze
         * ESP. Reader thread is the hot path — it NEVER calls skin work.
         * Skin thread is spawned once below on first entry to this loop. */
        static int s_skin_thread_started = 0;
        if (!s_skin_thread_started) {
            s_skin_thread_started = 1;
            std::thread([]{
                SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
                while (g_run.load()) {
                    /* Wake immediately when the UI queues a skin. While a skin
                       is queued or held, the game reverts the value every
                       rendered frame (SkinCenterContextsLastCanApplyModelUpdater
                       -> RejectCanNotApplyValues), so a 500 ms guard loses the
                       race and the skin visibly flickers. Drop to 100 ms while
                       anything is applied or pending, then fall back. Each tick
                       already costs 60-90 ms of driver work, so this lands at
                       roughly 5 Hz without monopolising the shared channel. */
                    /* Reverted to the fixed 500 ms cadence. The 100 ms guard
                       wrote five model sites ten times a second with readback
                       on every write -- roughly a thousand driver round-trips
                       per second on the channel the ESP/aim reader shares. That
                       showed up as sluggish input and a camera that snapped to
                       stale targets. A flickering skin is a cosmetic problem; a
                       character that will not respond is unplayable. */
                    const DWORD skin_wait = 500UL;
                    if (g_skin_wake) WaitForSingleObject(g_skin_wake, skin_wait);
                    else Sleep(skin_wait);
                    /* END = panic off. Releases every held skin and rewrites the
                       originals we recorded, so the game returns to your real
                       outfit without a restart. Checked outside the menu so it
                       works while playing. */
                    static bool s_end_held = false;
                    if ((GetAsyncKeyState(VK_END) & 0x8000) != 0) {
                        if (!s_end_held) {
                            s_end_held = true;
                            rr_skin_stop_all();
                        }
                    } else {
                        s_end_held = false;
                    }
                    __try { rr_skin_on_tick(); }
                    __except (EXCEPTION_EXECUTE_HANDLER) {}
                    __try { rrtool_crosshair_tick(g_cfg.hide_default_crosshair ? 1 : 0); }
                    __except (EXCEPTION_EXECUTE_HANDLER) {}
                }
            }).detach();
        }
        ULONGLONG t_skin0 = GetTickCount64();
        ULONGLONG t_skin1 = t_skin0;   /* kept for the "reader slow:" breadcrumb */

        /* One-shot skin apply. Menu sets skin_apply_pending; try once, clear.
         * Failure stays cleared — user re-pastes the address and re-applies,
         * not a silent-retry loop. */
        if (g_cfg.skin_apply_pending) {
            g_cfg.skin_apply_pending = false;
            uint64_t ga = 0; uint32_t ga_sz = 0;
            rr_module("GameAssembly.dll", &ga, &ga_sz);
            RR_SKIN_REQ req{};
            req.gameassembly_base    = ga;
            req.customization_loader = std::strtoull(g_cfg.skin_loader_addr, nullptr, 16);
            req.temporary_character  = std::strtoull(g_cfg.skin_temp_addr,   nullptr, 16);
            int cat = g_cfg.skin_category;
            if (cat < 0 || cat > 7) cat = 0;
            req.skin_typeinfo_rva = g_cfg.skin_cat_rva[cat] ? g_cfg.skin_cat_rva[cat] : g_cfg.skin_typeinfo_rva;
            req.category_offset   = (uint16_t)(g_cfg.skin_cat_off[cat] ? g_cfg.skin_cat_off[cat] : g_cfg.skin_category_off);
            strncpy_s(req.wanted_id, sizeof(req.wanted_id), g_cfg.skin_wanted_id, _TRUNCATE);
            req.pick_index = g_cfg.skin_pick_index;
            int ok = rr_skin_apply(&req);
            sng_gui::set_status(ok ? "skin applied" : "skin apply failed");
        }

        static ULONGLONG s_game_gone_since = 0;
        static ULONGLONG s_driver_lost_since = 0;
        bool drv_live = rr_drv_live();
        bool proc_ok = drv_live ? true : (rr_process_visible(g_rr_pid) != 0);
        if (!drv_live && proc_ok) {
            /* A single failed read can clear g_ok transiently. Do not tear the
             * ESP down and start the 3 s WinMain exit for a sub-2 s blip. */
            ULONGLONG nowl = GetTickCount64();
            if (!s_driver_lost_since) s_driver_lost_since = nowl;
            if (nowl - s_driver_lost_since < 2000ULL) { Sleep(50); continue; }
        } else {
            s_driver_lost_since = 0;
        }
        if (!drv_live || !proc_ok) {
            // Process gone or driver died. Reset and reattach.
            attached = false;
            sng_gui::set_attached(false, 0, 0, 0);
            sng_gui::set_status("game closed, waiting");
            game_reattach_reset();
            s_driver_lost_since = 0;

            ULONGLONG nowg = GetTickCount64();
            if (!s_game_gone_since) s_game_gone_since = nowg;
            /* If the game stays gone for 10 seconds, exit cleanly so the
             * overlay disappears from the desktop when the user closes
             * Rob Run. Exit code 0 = watchdog won't respawn. */
            if (nowg - s_game_gone_since > 10000ULL) {
                boot_crumb("game gone >10s, exiting overlay cleanly");
                ExitProcess(0);
            }
            Sleep(300);
            continue;
        } else {
            s_game_gone_since = 0;   /* game alive again; reset timer */
        }

        /* Slow-loop breadcrumb: snapshot vs skin is the difference between a
         * driver-cost problem and a per-tick maintenance problem. */
        {
            ULONGLONG total = GetTickCount64() - t_snap0;
            if ((t_snap1 - t_snap0) > 150 || (t_skin1 - t_skin0) > 500 || total > 1500) {
                static ULONGLONG s_last_slow = 0;
                ULONGLONG now_slow = GetTickCount64();
                if (now_slow - s_last_slow > 2000) {
                    s_last_slow = now_slow;
                    char sbuf[192];
                    _snprintf_s(sbuf, sizeof sbuf, _TRUNCATE,
                        "reader slow: snapshot=%llums skin=%llums loop=%llums chars=%d",
                        (unsigned long long)(t_snap1 - t_snap0),
                        (unsigned long long)(t_skin1 - t_skin0),
                        (unsigned long long)total, n);
                    boot_crumb(sbuf);
                }
            }
        }
        /* Periodic perf line even when the snapshot is healthy, so the next
         * test can prove the timer-quantum fix instead of guessing. */
        {
            static ULONGLONG s_last_perf = 0;
            ULONGLONG now_perf = GetTickCount64();
            if (n > 0 && now_perf - s_last_perf > 10000) {
                s_last_perf = now_perf;
                char pbuf[160];
                _snprintf_s(pbuf, sizeof pbuf, _TRUNCATE,
                    "reader perf: snapshot=%llums loop=%llums chars=%d",
                    (unsigned long long)(t_snap1 - t_snap0),
                    (unsigned long long)(GetTickCount64() - t_snap0), n);
                boot_crumb(pbuf);
            }
        }
        /* Keep the driver hot. Phase 2 lowered its idle threshold to 200
         * loops (~6 ms); an 8 ms reader sleep lets it enter the 15.6 ms
         * timer-quantum sleep. A 2 ms yield arrives before that threshold. */
        Sleep(2);
    }
}

static int toggle_scan_last = 0;

// Silent unhandled-exception filter. Logs code+addr+module-rel offset to
// status.log and terminates so the loader's watchdog relaunches. No popup.
static LONG WINAPI sng_crash_handler(EXCEPTION_POINTERS* ep) {
    DWORD code = ep ? ep->ExceptionRecord->ExceptionCode : 0;
    void* addr = ep ? ep->ExceptionRecord->ExceptionAddress : nullptr;
    HMODULE mod = GetModuleHandleW(nullptr);
    uintptr_t rva = addr && mod ? (uintptr_t)addr - (uintptr_t)mod : 0;
    char line[160];
    _snprintf_s(line, sizeof line, _TRUNCATE,
                "UNHANDLED code=0x%08lX addr=%p rva=0x%llX — exiting for watchdog respawn",
                (unsigned long)code, addr, (unsigned long long)rva);
    boot_crumb(line);
    return EXCEPTION_EXECUTE_HANDLER;
}

// Loader hands us creds via `--sng-cred <base64(user|key)>` on the command line.
// We stash them in two globals the overlay's own auth code (future) reads from.
// Nothing sensitive goes to log; we only keep them in memory.
std::string g_sng_user, g_sng_key;

static void parse_sng_cred_from_cmdline() {
    LPWSTR cl = GetCommandLineW();
    if (!cl) return;
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(cl, &argc);
    if (!argv) return;
    for (int i = 1; i + 1 < argc; ++i) {
        if (wcscmp(argv[i], L"--sng-cred") == 0) {
            // Decode base64 payload.
            char u8[1024]{};
            int n = WideCharToMultiByte(CP_UTF8, 0, argv[i+1], -1, u8, sizeof u8, nullptr, nullptr);
            if (n <= 0) break;
            DWORD need = 0;
            CryptStringToBinaryA(u8, 0, CRYPT_STRING_BASE64, nullptr, &need, nullptr, nullptr);
            if (!need || need > 2048) break;
            std::vector<BYTE> out(need);
            if (!CryptStringToBinaryA(u8, 0, CRYPT_STRING_BASE64, out.data(), &need, nullptr, nullptr)) break;
            std::string combined((char*)out.data(), need);
            size_t sep = combined.find('|');
            if (sep == std::string::npos) break;
            g_sng_user = combined.substr(0, sep);
            g_sng_key  = combined.substr(sep + 1);
            break;
        }
    }
    LocalFree(argv);
}

/* Breadcrumb trail written to %LOCALAPPDATA%\RobRun\run\status.log — fresh
 * on each launch. Whenever we hit a potentially-dangerous step we flush a
 * line so a mid-init crash on 24H2 leaves a readable trail. Status.log being
 * truncated at line X with X being the last written breadcrumb tells us
 * exactly which step blew up. */
/* sng: C-linkage alias so rr_mem.c (C) can log into status.log. */
extern "C" void boot_crumb_c(const char* msg);
static void boot_crumb(const char* msg) {
    char appdata[MAX_PATH]{};
    DWORD n = GetEnvironmentVariableA("LOCALAPPDATA", appdata, MAX_PATH);
    if (!n || n >= MAX_PATH) return;
    char dir[MAX_PATH]; _snprintf_s(dir, sizeof dir, _TRUNCATE, "%s\\RobRun\\run", appdata);
    CreateDirectoryA(appdata, nullptr);
    char rroot[MAX_PATH]; _snprintf_s(rroot, sizeof rroot, _TRUNCATE, "%s\\RobRun", appdata);
    CreateDirectoryA(rroot, nullptr);
    CreateDirectoryA(dir, nullptr);
    char path[MAX_PATH]; _snprintf_s(path, sizeof path, _TRUNCATE, "%s\\status.log", dir);
    /* Rotate at 1 MB so long-running sessions don't fill the disk. One
     * rotation slot — status.log.1. Older rotations are overwritten. */
    {
        WIN32_FILE_ATTRIBUTE_DATA fa{};
        if (GetFileAttributesExA(path, GetFileExInfoStandard, &fa)) {
            uint64_t sz = ((uint64_t)fa.nFileSizeHigh << 32) | fa.nFileSizeLow;
            if (sz > (1u << 20)) {
                char old[MAX_PATH];
                _snprintf_s(old, sizeof old, _TRUNCATE, "%s\\status.log.1", dir);
                DeleteFileA(old);
                MoveFileA(path, old);
            }
        }
    }
    HANDLE h = CreateFileA(path, FILE_APPEND_DATA, FILE_SHARE_READ, nullptr,
                           OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    SetFilePointer(h, 0, nullptr, FILE_END);
    SYSTEMTIME st; GetLocalTime(&st);
    char line[256];
    int ln = _snprintf_s(line, sizeof line, _TRUNCATE,
        "[%02d:%02d:%02d.%03d] %s\r\n",
        st.wHour, st.wMinute, st.wSecond, st.wMilliseconds, msg);
    if (ln > 0) { DWORD w = 0; WriteFile(h, line, ln, &w, nullptr); }
    CloseHandle(h);
}

/* sng: C-linkage bridge for rr_mem.c diagnostics. */
extern "C" void boot_crumb_c(const char* msg) { boot_crumb(msg); }

/* Free function hosting the SEH __try. Separate from WinMain's frame so
 * the C2712 "cannot __try in unwindable function" rule stays satisfied. */
void sng_draw_guarded(const RR_CAMERA& cam, const std::vector<RR_PLAYER>& players,
                      float dt, DWORD& out_code, int& ok_counter_or_fail) {
    __try {
        /* Owner's esp_frame renderer: boxes, corner brackets, names, item
         * icons, skeleton, flags, radar/arrows and world objects. */
        esp_draw();
        {
            cam_map_state ms{};
            bool map_open = g_map_esp_on.load() && cam_mod_map_get(ms) && ms.active;
            if (!map_open) {
                esp::draw_bushes(cam);
                esp::draw_crosshair();
            }
        }
        esp::draw_welcome();
        /* sng: swapped our DVD-bouncer watermark for verg's logo+uptime+user+id
           bar. Already renders "sng" fallback text and uses lazy_logo_tex() for
           the S logo — nothing verg-branded visible. User can drag it in menu.
           Only drawn while the menu is open: the bar is chrome for the menu, not
           something to hand a stream viewer during play. */
        {
            extern void watermark_bar(ImU32, ImU32, ImVec2, ImVec2);
            if (g_cfg.watermark_enable && overlay::g_ov.show_menu)
                watermark_bar(0, 0, ImVec2(0.f, 0.f), ImVec2(0.f, 0.f));
        }
        esp::draw_revoke_banner();
        /* sng: our aim.cpp retired. Verg's aim_write engine runs in its own
           thread, driven by g_cfg via verg_bridge_sync(). */
    } __except (out_code = GetExceptionCode(), EXCEPTION_EXECUTE_HANDLER) {
        ++ok_counter_or_fail;
    }
}

/* Second SEH guard around the gui/menu render + present. sng_gui::draw() iterates
 * player data too (Status tab, aim-target list, Friends-tab lobby) and reads
 * rr_stats — any of those on 24H2 with partially-populated structures can
 * AV just like the ESP path. Wrap it here so the main message loop survives. */
void sng_gui_guarded(DWORD& out_code, int& ok_counter_or_fail) {
    __try {
        sng_gui::draw();
        overlay::frame_end();
    } __except (out_code = GetExceptionCode(), EXCEPTION_EXECUTE_HANDLER) {
        ++ok_counter_or_fail;
    }
}

/* Last-chance guard: wraps overlay::frame_begin() + follow_game() + any other
 * early per-frame work. Separate function so SEH gets its own stack frame
 * with no C++ unwinding. */
void sng_begin_guarded(DWORD& out_code, int& ok_counter_or_fail) {
    __try {
        overlay::follow_game();
        overlay::frame_begin();
    } __except (out_code = GetExceptionCode(), EXCEPTION_EXECUTE_HANDLER) {
        ++ok_counter_or_fail;
    }
}

/* Window-style + cursor + cfg-save glue between draw and gui. AV here means
 * our config struct or window handle got stomped — rare but possible when
 * reader thread races with cfg save. */
void sng_glue_guarded(DWORD& out_code, int& ok_counter_or_fail) {
    __try {
        /* sng: only touch GWL_EXSTYLE when the desired transparent-state actually
           flips. Calling Get/SetWindowLongW every frame on a layered topmost
           window stalls DWM composition + input pipeline — was the primary cause
           of the "mouse lag" symptom on strong PCs at 270 FPS. */
        static int s_last_transparent = -1;
        int want_transparent = overlay::g_ov.show_menu ? 0 : 1;
        if (want_transparent != s_last_transparent) {
            s_last_transparent = want_transparent;
            LONG ex = GetWindowLongW(overlay::g_ov.hwnd, GWL_EXSTYLE);
            if (want_transparent) ex |= WS_EX_TRANSPARENT;
            else                  ex &= ~WS_EX_TRANSPARENT;
            SetWindowLongW(overlay::g_ov.hwnd, GWL_EXSTYLE, ex);
        }
    } __except (out_code = GetExceptionCode(), EXCEPTION_EXECUTE_HANDLER) {
        ++ok_counter_or_fail;
    }
}

// Supervisor loop: launch self as --sng-child, relaunch on crash exit codes.
// Caps at 10 respawns per 60s window to avoid tight crash loops nuking the box.
static int sng_watchdog_main() {
    wchar_t exe[MAX_PATH]; GetModuleFileNameW(nullptr, exe, MAX_PATH);
    LPWSTR orig = GetCommandLineW();
    // Build child cmdline: "exe" <orig args minus --sng-watchdog> --sng-child
    std::wstring base = L"\""; base += exe; base += L"\" ";
    // Strip leading program token from orig
    int argc = 0; LPWSTR* argv = CommandLineToArgvW(orig, &argc);
    for (int i = 1; i < argc; ++i) {
        if (!wcscmp(argv[i], L"--sng-watchdog")) continue;
        base += L"\""; base += argv[i]; base += L"\" ";
    }
    base += L"--sng-child";
    int respawns = 0; ULONGLONG window_start = GetTickCount64();
    for (;;) {
        std::wstring cmd = base;
        STARTUPINFOW si{}; si.cb = sizeof si;
        PROCESS_INFORMATION pi{};
        if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE,
                            CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi))
            return 1;
        WaitForSingleObject(pi.hProcess, INFINITE);
        DWORD code = 0; GetExitCodeProcess(pi.hProcess, &code);
        CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
        // Clean exit (0) or user-requested exit: stop.
        if (code == 0) return 0;
        ULONGLONG now = GetTickCount64();
        if (now - window_start > 60000) { window_start = now; respawns = 0; }
        if (++respawns > 10) {
            boot_crumb("watchdog giving up: >10 crashes in 60s");
            return 2;
        }
        char line[96];
        _snprintf_s(line, sizeof line, _TRUNCATE,
                    "watchdog: child exited 0x%08lX, respawn #%d", code, respawns);
        boot_crumb(line);
        Sleep(400);
    }
}

static bool sng_is_child_mode() {
    int argc = 0; LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    for (int i = 1; i < argc; ++i) if (!wcscmp(argv[i], L"--sng-child")) return true;
    return false;
}

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    // Parent mode: spawn and supervise child. Child mode: run normally.
    if (!sng_is_child_mode()) {
        boot_crumb("watchdog parent start");
        return sng_watchdog_main();
    }
    /* First breadcrumb before ANY work — if we never get past this,
     * crash is inside VMP's unpacking stub or the CRT startup. */
    boot_crumb("WinMain enter (child)");
    SetUnhandledExceptionFilter(sng_crash_handler);
    boot_crumb("crash handler installed");
    SetProcessDPIAware();
    boot_crumb("DPI aware set");
    parse_sng_cred_from_cmdline();
    boot_crumb("cmdline parsed");
    /* Open-source build: credential gate removed. Overlay runs standalone. */
    boot_crumb("standalone launch (open-source build)");
    /* Sleep(2) must actually be 2 ms, not the default 15.6 ms timer quantum.
     * The egor driver's idle-wait threshold is 200 * 30 µs ≈ 6 ms. */
    timeBeginPeriod(1);
    if (!g_skin_wake) g_skin_wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    boot_crumb("1ms timer + skin wake initialized");
    sng_session::start();  // 30s heartbeat if creds present
    boot_crumb("session started");
    g_cfg.load();
    boot_crumb("cfg loaded");
    sng_br_init();          // populate BR_Config defaults
    sng_sync_to_br();       // overwrite with current g_cfg values
    boot_crumb("br initialized");

    /* Pull offset feed before any game reads. Falls back to offsets-cache.json
     * next to the exe when the live feed is unreachable (which is the default
     * state for the open-source build — the awaky1337 pages are gone). If
     * both fail, every ESP/aim read gets a zero offset and nothing works;
     * surface that loudly in the status bar so users don't blame the overlay. */
    {
        extern bool offsets_load();
        bool off_ok = offsets_load();
        if (!off_ok) sng_gui::set_status("offsets-cache.json missing - redownload the release");
        boot_crumb(off_ok ? "offsets loaded" : "offsets FAILED - no live feed, no cache");
    }

    /* Start verg's aim / esp / no-recoil / world-read / fly-move engine. */
    g_esp_run.store(1);
    g_esp_pid.store(0);
    {
        HANDLE cache = CreateThread(nullptr, 0,
            [](LPVOID) -> DWORD { esp_cache(); return 0; }, nullptr, 0, nullptr);
        if (cache) CloseHandle(cache);
    }
    boot_crumb("sng engine threads spawned");

    if (!overlay::init(L"ROB RUN")) {
        boot_crumb("overlay init FAILED");
        MessageBoxW(nullptr, L"overlay init failed", L"sng", MB_OK | MB_ICONERROR);
        return 1;
    }
    boot_crumb("overlay initialized");

    boot_crumb("spawning reader thread");
    std::thread rd(reader_thread);
    boot_crumb("entering main loop");

    ULONGLONG last = GetTickCount64();
    MSG msg{};
    bool running = true;
    while (running) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) running = false;
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (!running) break;

        // Track whether WE (not the user) requested the game's pause menu.
        // We send ESC on open only if we didn't send it yet; and send ESC on
        // close only to undo our own open. If the user had the pause menu up
        // before opening ours, we leave it alone on close.
        static bool s_we_paused_game = false;
        int mk = g_cfg.menu_key ? g_cfg.menu_key : VK_INSERT;
        int cur = (GetAsyncKeyState(mk) & 0x8000) ? 1 : 0;
        if (cur && !toggle_scan_last) {
            bool was_open = overlay::g_ov.show_menu;
            overlay::g_ov.show_menu = !was_open;
            bool now_open = overlay::g_ov.show_menu;

            auto send_esc = []() {
                INPUT ks[2]{};
                ks[0].type = INPUT_KEYBOARD; ks[0].ki.wVk = VK_ESCAPE;
                ks[1].type = INPUT_KEYBOARD; ks[1].ki.wVk = VK_ESCAPE;
                ks[1].ki.dwFlags = KEYEVENTF_KEYUP;
                SendInput(2, ks, sizeof(INPUT));
            };

            if (now_open && !s_we_paused_game) {
                send_esc();
                s_we_paused_game = true;
            } else if (!now_open && s_we_paused_game) {
                send_esc();
                s_we_paused_game = false;
            }
        }
        toggle_scan_last = cur;

        if (GetAsyncKeyState(VK_F11) & 0x8000) break;
        if (!g_run.load()) break;

        // Auto-save cfg: every 1500 ms, hash the struct bytes and persist if
        // they changed since last write. Cheap, no bookkeeping in every widget.
        {
            static ULONGLONG s_last_check = 0;
            static uint64_t  s_last_hash  = 0;
            ULONGLONG nn = GetTickCount64();
            if (!s_last_check || nn - s_last_check > 1500) {
                s_last_check = nn;
                const unsigned char* p = (const unsigned char*)&g_cfg;
                uint64_t h = 1469598103934665603ULL;
                for (size_t i = 0; i < sizeof(g_cfg); ++i) {
                    h ^= p[i]; h *= 1099511628211ULL;
                }
                if (h != s_last_hash) {
                    s_last_hash = h;
                    g_cfg.save();
                }
            }
        }

        // Auto-exit when the game has been gone for 3s. Once we were attached
        // at least once, a sustained "game closed" state means the player
        // actually quit — there's no reason to leave the overlay (and the
        // DX11 ESP/menu) hanging on their desktop.
        {
            static bool      s_was_attached = false;
            static ULONGLONG s_gone_since   = 0;
            bool live = sng_gui::is_attached();
            if (live) { s_was_attached = true; s_gone_since = 0; }
            else if (s_was_attached) {
                ULONGLONG nn = GetTickCount64();
                if (!s_gone_since) s_gone_since = nn;
                if (nn - s_gone_since > 3000) break;
            }
        }

        {
            static int s_begin_av = 0;
            static DWORD s_begin_code = 0;
            extern void sng_begin_guarded(DWORD&, int&);
            sng_begin_guarded(s_begin_code, s_begin_av);
            if (s_begin_av > 0 && (s_begin_av == 1 || (s_begin_av % 60) == 0)) {
                char buf[128];
                _snprintf_s(buf, sizeof buf, _TRUNCATE,
                    "begin AV caught (count=%d code=0x%08lX)",
                    s_begin_av, (unsigned long)s_begin_code);
                boot_crumb(buf);
            }
        }

        RR_CAMERA cam;
        /* Reader thread fills the back buffer and flips atomically. Hold
         * the mutex across the whole ESP draw pass so reader blocks on flip
         * until we're done iterating — zero-copy render, no race. Blocking
         * window is ~2 ms; reader is 5 ms/cycle, no starvation. */
        std::unique_lock<std::mutex> lk(g_mu);
        cam = g_cam;
        const std::vector<RR_PLAYER>& players =
            g_players_buf[g_players_front.load(std::memory_order_acquire)];

        /* SEH guard around game-data draw calls. On Win11 24H2 we've seen
         * access violations inside ESP float math when a reader-published
         * RR_PLAYER contains garbage bone data (likely from ntoskrnl layout
         * changes we haven't fully adapted to yet). Catching the exception
         * keeps the overlay alive; status.log records the step that blew
         * up so we can isolate the exact failing offset. */
        ULONGLONG now = GetTickCount64();
        float dt = (float)(now - last);
        if (dt < 0.1f) dt = 0.1f;
        last = now;
        static int s_av_counter = 0;
        static DWORD s_last_av_code = 0;
        /* SEH can't share a frame with C++ objects requiring unwinding
         * (std::unique_lock above). Route through a free function so the
         * __try/__except gets its own activation record. */
        extern void sng_draw_guarded(const RR_CAMERA&, const std::vector<RR_PLAYER>&,
                                     float, DWORD&, int&);
        sng_draw_guarded(cam, players, dt, s_last_av_code, s_av_counter);
        if (s_av_counter > 0 && (s_av_counter == 1 || (s_av_counter % 60) == 0)) {
            char buf[128];
            _snprintf_s(buf, sizeof buf, _TRUNCATE,
                "ESP/aim AV caught (count=%d code=0x%08lX)",
                s_av_counter, (unsigned long)s_last_av_code);
            boot_crumb(buf);
            s_av_counter = -s_av_counter; /* mark as logged; next AV re-increments past */
            if (s_av_counter < 0) s_av_counter = -s_av_counter + 1;
        }
        lk.unlock();  // release reader after last use of players buffer

        {
            static int s_glue_av = 0;
            static DWORD s_glue_code = 0;
            extern void sng_glue_guarded(DWORD&, int&);
            sng_glue_guarded(s_glue_code, s_glue_av);
            if (s_glue_av > 0 && (s_glue_av == 1 || (s_glue_av % 60) == 0)) {
                char buf[128];
                _snprintf_s(buf, sizeof buf, _TRUNCATE,
                    "glue AV caught (count=%d code=0x%08lX)",
                    s_glue_av, (unsigned long)s_glue_code);
                boot_crumb(buf);
            }
        }

        // Mouse handling across the menu boundary. Rob Run (Unity) clips the
        // cursor to its own window every frame, which traps the mouse inside
        // the game viewport even when our transparent overlay sits on top.
        // When the menu opens we have to:
        //   1. ClipCursor(nullptr) — release the game's clip
        //   2. ShowCursor until the counter is positive — Unity hides the
        //      system cursor via a negative counter; counter the counter.
        //   3. Pull the overlay topmost so clicks land on us, not the game.
        // When the menu closes, let the game re-grab the cursor naturally.
        static bool s_menu_prev = false;
        if (overlay::g_ov.show_menu && !s_menu_prev) {
            ClipCursor(nullptr);
            int c; for (c = 0; c < 8 && ShowCursor(TRUE) < 0; ++c) {}
            SetWindowPos(overlay::g_ov.hwnd, HWND_TOPMOST, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            SetForegroundWindow(overlay::g_ov.hwnd);
        } else if (!overlay::g_ov.show_menu && s_menu_prev) {
            // Hide the system cursor again on close so the game recovers its
            // FPS look. Push counter down to -1 like Unity expects.
            int c; for (c = 0; c < 8 && ShowCursor(FALSE) >= 0; ++c) {}
            // Give focus back to the game so look resumes without alt-tab.
            if (overlay::g_ov.game && IsWindow(overlay::g_ov.game))
                SetForegroundWindow(overlay::g_ov.game);
        }
        // While menu is up, keep the cursor free every frame — the game's
        // input system re-clips on every tick.
        if (overlay::g_ov.show_menu) ClipCursor(nullptr);
        s_menu_prev = overlay::g_ov.show_menu;

        static int s_gui_av_counter = 0;
        static DWORD s_gui_av_code = 0;
        extern void sng_gui_guarded(DWORD&, int&);
        sng_gui_guarded(s_gui_av_code, s_gui_av_counter);
        if (s_gui_av_counter > 0 && (s_gui_av_counter == 1 || (s_gui_av_counter % 60) == 0)) {
            char buf[128];
            _snprintf_s(buf, sizeof buf, _TRUNCATE,
                "gui AV caught (count=%d code=0x%08lX)",
                s_gui_av_counter, (unsigned long)s_gui_av_code);
            boot_crumb(buf);
        }
    }

    g_run.store(false);
    if (rd.joinable()) rd.join();
    rr_los_stop();          // tear down the LOS capture thread if it was up
    overlay::shutdown();
    rr_drv_close();
    g_cfg.save();
    timeEndPeriod(1);
    return 0;
}

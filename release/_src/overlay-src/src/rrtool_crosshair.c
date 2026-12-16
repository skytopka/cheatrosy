/* rrtool_crosshair.c — hide/restore the game's default crosshair by
 * redirecting PlayerAimPointerUpdater's ScreenOpenChecker pointer.
 * Lifted from user-supplied snippet, adapted to our rr_u32/rr_u64/rr_write/u_is. */

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include "rrtool/rr_mem.h"
#include "rrtool/rr_unity.h"

#define PLX(v) ((v) >= 0x10000ULL && (v) < 0x00007FFFFFFFFFFFULL)

static struct {
    uint64_t updater;
    uint64_t original;
    int      hidden;
} g_cx = {0, 0, 0};

/* Caller passes the live PlayerAimPointerUpdater instance address. We don't
 * resolve it here; caller does (or we discover lazily — see tick below).
 * Returns 1 on hide-applied / already-hidden, 0 on any gate fail. */
static int cx_hide(uint64_t updater) {
    if (!u_is(updater, "PlayerAimPointerUpdater")) return 0;
    if (g_cx.hidden && g_cx.updater == updater) {
        uint64_t cur = rr_u64(updater + 0xD8);
        uint64_t chk = rr_u64(updater + 0xB8);
        if (cur == chk) return 1;
    }

    uint64_t original = rr_u64(updater + 0xD8);
    uint64_t screen_open_checker = rr_u64(updater + 0xB8);
    if (!PLX(original) || !u_is(screen_open_checker, "ScreenOpenChecker")) return 0;

    if (original == screen_open_checker) {
        /* Already redirected (e.g. from an earlier session) — keep original unknown. */
        g_cx.updater = updater;
        g_cx.hidden  = 1;
        return 1;
    }

    if (!rr_write(updater + 0xD8, &screen_open_checker, sizeof(screen_open_checker))) return 0;
    g_cx.updater  = updater;
    g_cx.original = original;
    g_cx.hidden   = 1;
    return 1;
}

static int cx_restore(void) {
    if (!g_cx.hidden) return 1;
    if (!PLX(g_cx.updater) || !u_is(g_cx.updater, "PlayerAimPointerUpdater")) {
        g_cx.updater  = 0;
        g_cx.original = 0;
        g_cx.hidden   = 0;
        return 1;
    }
    if (PLX(g_cx.original) && g_cx.original != rr_u64(g_cx.updater + 0xB8)) {
        if (!rr_write(g_cx.updater + 0xD8, &g_cx.original, sizeof(g_cx.original))) return 0;
    }
    g_cx.updater  = 0;
    g_cx.original = 0;
    g_cx.hidden   = 0;
    return 1;
}

/* Called every tick from main.cpp with the live PlayerAimPointerUpdater and
 * the user's toggle. game_player_aim_updater() returns 0 outside a match. */
extern uint64_t game_player_aim_updater(void);
void rrtool_crosshair_tick(int enabled) {
    if (enabled) {
        uint64_t upd = game_player_aim_updater();
        if (PLX(upd)) cx_hide(upd);
    } else {
        cx_restore();
    }
}

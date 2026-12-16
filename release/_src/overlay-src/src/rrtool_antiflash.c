/* rrtool_antiflash — port of ncHoax's Anti-Flash feature.
 *
 * Patches flashbang / stun-grenade effect descriptors so the screen never
 * goes white or blurred. Uses the same class-walk primitive we built for
 * fast-loot v2 (incremental scan on worker thread, zero stall).
 *
 * ncHoax patches these effect-description floats (saw `dword_1400C36B0`
 * patched-count counter). We zero the effect duration / intensity fields.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <string.h>

#include "rrtool/rr_mem.h"
#include "rrtool/rr_game.h"
#include "rrtool/rr_unity.h"

#define AF_MAX     32
#define AF_OFF_A   0x30u   /* intensity / amount — most common first float */
#define AF_OFF_B   0x34u   /* duration */

typedef struct { uint64_t obj; float orig_a; float orig_b; } AF_DESC;
static AF_DESC    g_af[AF_MAX];
static int        g_af_n       = 0;
static int        g_af_patched = 0;
static uint64_t   g_af_cls     = 0;

static int af_find(void) {
    if (!g_af_cls) {
        static const char* kNames[] = {
            "FlashEffectDescription",
            "FlashbangEffectDescription",
            "BlindEffectDescription",
            "StunEffectDescription",
            "ScreenFlashDescription",
            "FlashGrenadeEffectDescription",
            "CameraFlashDescription"
        };
        for (int i = 0; i < (int)(sizeof(kNames)/sizeof(kNames[0])); ++i) {
            g_af_cls = game_resolve_class(kNames[i]);
            if (g_af_cls) break;
        }
        if (!g_af_cls) return 0;
    }
    /* Heap scan — bounded to 32 MB for speed. Flash descriptors live early
     * in the Resources arena like loot descs do. */
    extern long rr_stat_calls(void);
    uint64_t addr = 0;
    RR_REGION region;
    int found = 0;
    uint8_t buf[0x1000];
    uint64_t scanned = 0;
    while (found < AF_MAX && rr_query_region(addr, &region)) {
        uint64_t next = region.base + region.size;
        if (region.state != 0x1000 ||
            (region.protect != 0x04 && region.protect != 0x40)) {
            addr = next; if (!addr) break; continue;
        }
        uint64_t end = next;
        if (region.size > 0x400000) end = region.base + 0x400000;
        for (uint64_t off = region.base; off < end && found < AF_MAX; off += sizeof(buf)) {
            size_t n = (size_t)((end - off) < sizeof(buf) ? (end - off) : sizeof(buf));
            if (!rr_read(off, buf, n)) continue;
            scanned += n;
            if (scanned > 0x2000000ULL) break;
            for (size_t i = 0; i + 8 <= n && found < AF_MAX; i += 8) {
                uint64_t k;
                memcpy(&k, buf + i, 8);
                if (k != g_af_cls) continue;
                uint64_t obj = off + i;
                int dup = 0;
                for (int q = 0; q < found; ++q)
                    if (g_af[q].obj == obj) { dup = 1; break; }
                if (dup) continue;
                float a = rr_f32(obj + AF_OFF_A);
                float b = rr_f32(obj + AF_OFF_B);
                if (!(a >= 0.f && a <= 100.f) || !(b >= 0.f && b <= 60.f)) continue;
                g_af[found].obj = obj;
                g_af[found].orig_a = a;
                g_af[found].orig_b = b;
                ++found;
            }
            if (scanned > 0x2000000ULL) break;
        }
        addr = next; if (!addr) break;
        if (scanned > 0x2000000ULL) break;
    }
    g_af_n = found;
    return found;
}

/* Worker thread — scans every 60 s. */
static volatile LONG g_af_worker_started = 0;
static DWORD WINAPI af_worker(LPVOID u) {
    (void)u;
    while (1) {
        af_find();
        /* Rescan every 60 s. */
        Sleep(60000);
    }
    return 0;
}

void rr_antiflash_tick(int enabled) {
    if (InterlockedCompareExchange(&g_af_worker_started, 1, 0) == 0) {
        HANDLE h = CreateThread(NULL, 0, af_worker, NULL, 0, NULL);
        if (h) CloseHandle(h);
    }
    if (g_af_n == 0) { g_af_patched = 0; return; }
    if (enabled && !g_af_patched) {
        float z = 0.f;
        for (int i = 0; i < g_af_n; ++i) {
            rr_write(g_af[i].obj + AF_OFF_A, &z, 4);
            rr_write(g_af[i].obj + AF_OFF_B, &z, 4);
        }
        g_af_patched = 1;
    } else if (!enabled && g_af_patched) {
        for (int i = 0; i < g_af_n; ++i) {
            rr_write(g_af[i].obj + AF_OFF_A, &g_af[i].orig_a, 4);
            rr_write(g_af[i].obj + AF_OFF_B, &g_af[i].orig_b, 4);
        }
        g_af_patched = 0;
    }
}

int rr_antiflash_count(void)   { return g_af_n; }
int rr_antiflash_patched(void) { return g_af_patched; }
uint64_t rr_antiflash_class(void) { return g_af_cls; }

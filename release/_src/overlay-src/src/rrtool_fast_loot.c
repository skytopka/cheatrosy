/* rrtool_fast_loot — patches the 3 reveal-deadline advance sites in
 * InventoryCellsRevealSlotUpdater.OnUpdate.
 *
 * Instruction at each site:
 *   F3 41 0F 58 C1     addss  xmm0, xmm9        (xmm0 += xmm9 = elapsed)
 *   F3 0F 11 83 ?? 00 00 00  movss  [rbx+field], xmm0
 *
 * We flip the 58 (addss) -> 10 (movss) so the stored deadline is *the current
 * time*, not current+duration. The state machine checks "now > deadline" and
 * now always wins. Each phase opens instantly.
 *
 * Fields are at RBX+0x98 (_scanEndTime), +0x9C (_shineEndTime),
 * +0xA0 (_iconRevealEndTime) on InventoryCellsRevealSlotUpdater (SDK 42424-42426).
 *
 * RVAs in current GameAssembly.dll (verified via IDA):
 *   0xA49C77  scan site   (opcode byte at +3 = 0xA49C7A)
 *   0xA49EF2  shine site  (0xA49EF5)
 *   0xA49F66  icon site   (0xA49F69)
 *
 * We validate the 13-byte pattern at each RVA before writing. If the game
 * updates and shifts offsets, validation fails -> no write, no crash.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

#include "rrtool/rr_mem.h"
#include "rrtool/rr_game.h"

/* 2026-11-20 build RVAs (GameAssembly.dll MD5 ad5db80b, verified via
 * Python PE scan). Shape (a): F3 41 0F 58 C1 F3 0F 11 83 FIELD 00 00 00
 * — opcode at RVA+3. Runtime scan_site() auto-recovers if these shift. */
#define FL_RVA_SCAN   0xA5D097u
#define FL_RVA_SHINE  0xA5D312u
#define FL_RVA_ICON   0xA5D386u

/* Expected prefix pattern per site, for validation. The field byte (0x98/9C/A0)
 * at index 9 is the only thing that differs; the opcode at index 3 is 0x58
 * when off, 0x10 when patched. */
static const unsigned char kExpectPrefix[9] = {
    0xF3, 0x41, 0x0F, 0x00 /*opcode*/, 0xC1, 0xF3, 0x0F, 0x11, 0x83
};

/* g_site_* hold the absolute address of the addss opcode byte (the one that
 * toggles 0x58 <-> 0x10). We walk the three sites with a scan or fast-path. */
static uint64_t g_site_scan, g_site_shine, g_site_icon;
static int      g_active = 0;
static int      g_located = 0;

/* Validate 13 bytes at `site` and return 1 on match. `field` is 0x98/9C/A0. */
static int validate_site(uint64_t site_start, unsigned char field) {
    unsigned char buf[13] = {0};
    if (!rr_read(site_start, buf, sizeof buf)) return 0;
    for (int i = 0; i < 9; ++i) {
        if (i == 3) {
            if (buf[i] != 0x58 && buf[i] != 0x10) return 0;
            continue;
        }
        if (buf[i] != kExpectPrefix[i]) return 0;
    }
    if (buf[9]  != field) return 0;
    if (buf[10] != 0x00)  return 0;
    if (buf[11] != 0x00)  return 0;
    if (buf[12] != 0x00)  return 0;
    return 1;
}

/* Find first addss site. The original 2026-09 build emitted
 *   F3 41 0F 58 C1  addss xmm0, xmm9     (REX.B + no-prefix opcode)
 *   F3 0F 11 83 FIELD 00 00 00  movss [rbx+field], xmm0
 * The 2026-11-18 compiler re-emits with different registers. Try two shapes:
 *   (a) REX.B kept (xmm8..15 added): F3 41 0F ?? C1 F3 0F 11 83 FIELD 00 00 00
 *   (b) no REX (xmm1..7 added):       F3 0F ?? C1 F3 0F 11 83 FIELD 00 00 00
 * The movss destination is fixed at xmm0 ([rbx+field]) because the field write
 * commit uses the xmm0 live-out of addss.
 * Returns absolute address of the 13-byte prefix start (shape a) or 12 (b). */
/* Returns the ABSOLUTE address of the addss opcode byte for `field`, or 0.
 *
 * The 2026-11-18 compiler emits the reveal-deadline accumulator in multiple
 * shapes depending on inlining / register allocation:
 *   (a) old rbx-based, REX.B addend reg (xmm8..15):
 *       F3 41 0F 58 C1  addss xmm0, xmm9
 *       F3 0F 11 83 FIELD ...  movss [rbx+field], xmm0
 *   (b) old rbx-based, no REX (xmm1..7):
 *       F3 0F 58 ??  addss xmm0, xmmN
 *       F3 0F 11 83 FIELD ...
 *   (c) new rbx-based, addend from memory:
 *       F3 0F 58 43 78  addss xmm0, [rbx+0x78]
 *       F3 0F 11 83 FIELD ...  movss [rbx+field], xmm0
 *   (d) new rdi-based, addend from memory:
 *       F3 0F 58 47 78  addss xmm0, [rdi+0x78]
 *       F3 0F 11 87 FIELD ...  movss [rdi+field], xmm0
 *
 * We try them in order. The opcode byte toggled by the fast-loot patch is
 * the operand of movss (0x11 -> we flip the previous addss opcode), but
 * strictly we toggle the addss OPCODE byte between 0x58 (addss) and 0x10
 * (movss), i.e. the byte at the (a)+3 / (b,c,d)+2 position.
 */
static uint64_t scan_site(uint64_t base, uint32_t size, unsigned char field) {
    uint64_t hits[4] = {0};
    int n;
    /* (a) F3 41 0F ?? C1 F3 0F 11 83 FIELD 00 00 00 — opcode at +3 */
    {
        const uint8_t pat[13] = {
            0xF3, 0x41, 0x0F, 0x00, 0xC1, 0xF3, 0x0F, 0x11, 0x83, field, 0x00, 0x00, 0x00
        };
        const char mask[14] = "xxx?xxxxxxxxx";
        n = rr_scan(base, size, pat, mask, hits, 4);
        if (n >= 1) return hits[0] + 3;
    }
    /* (b) F3 0F ?? ?? F3 0F 11 83 FIELD 00 00 00 — opcode at +2 */
    {
        const uint8_t pat[12] = {
            0xF3, 0x0F, 0x00, 0x00, 0xF3, 0x0F, 0x11, 0x83, field, 0x00, 0x00, 0x00
        };
        const char mask[13] = "xx??xxxxxxxxx";
        n = rr_scan(base, size, pat, mask, hits, 4);
        if (n >= 1) return hits[0] + 2;
    }
    /* (c) F3 0F ?? 43 78 F3 0F 11 83 FIELD 00 00 00 — rbx addend from mem */
    {
        const uint8_t pat[13] = {
            0xF3, 0x0F, 0x00, 0x43, 0x78, 0xF3, 0x0F, 0x11, 0x83, field, 0x00, 0x00, 0x00
        };
        const char mask[14] = "xx?xxxxxxxxxx";
        n = rr_scan(base, size, pat, mask, hits, 4);
        if (n >= 1) return hits[0] + 2;
    }
    /* (d) F3 0F ?? 47 78 F3 0F 11 87 FIELD 00 00 00 — rdi addend from mem */
    {
        const uint8_t pat[13] = {
            0xF3, 0x0F, 0x00, 0x47, 0x78, 0xF3, 0x0F, 0x11, 0x87, field, 0x00, 0x00, 0x00
        };
        const char mask[14] = "xx?xxxxxxxxxx";
        n = rr_scan(base, size, pat, mask, hits, 4);
        if (n >= 1) return hits[0] + 2;
    }
    return 0;
}

/* Debug counters exposed so the HUD can pinpoint WHY locate fails. */
static int g_dbg_last_phase = 0;   /* 0=never ran, 1=no module, 2=fastpath hit,
                                      3=fastpath miss, 4=sig-scan running,
                                      5=sig-scan hit, 6=sig-scan miss */
static uint64_t g_dbg_fastpath_byte3 = 0;  /* actual byte at fast-path site+3 */

int rr_fast_loot_phase(void)        { return g_dbg_last_phase; }
uint64_t rr_fast_loot_fastbyte(void) { return g_dbg_fastpath_byte3; }

static int locate(void) {
    uint64_t base = 0; uint32_t size = 0;
    if (!rr_module("GameAssembly.dll", &base, &size) || !base) {
        g_dbg_last_phase = 1;
        return 0;
    }
    /* Fast path: the known RVAs still line up. */
    uint64_t s1 = base + FL_RVA_SCAN;
    uint64_t s2 = base + FL_RVA_SHINE;
    uint64_t s3 = base + FL_RVA_ICON;
    /* Capture the byte we expect to be 0x58 or 0x10 — if it's anything else,
     * the game shifted. Encoded as 0x1_00 | byte so 0 still reads as "unread". */
    unsigned char b3 = 0;
    rr_read(s1 + 3, &b3, 1);
    g_dbg_fastpath_byte3 = 0x100 | (uint64_t)b3;
    if (validate_site(s1, 0x98) && validate_site(s2, 0x9C) && validate_site(s3, 0xA0)) {
        g_site_scan  = s1 + 3;
        g_site_shine = s2 + 3;
        g_site_icon  = s3 + 3;
        g_located = 1;
        g_dbg_last_phase = 2;
        return 1;
    }
    g_dbg_last_phase = 3;
    /* Game updated: rediscover via module-wide signature scan. */
    g_dbg_last_phase = 4;
    uint64_t h1 = scan_site(base, size, 0x98);
    uint64_t h2 = scan_site(base, size, 0x9C);
    uint64_t h3 = scan_site(base, size, 0xA0);
    if (!h1 || !h2 || !h3) { g_dbg_last_phase = 6; return 0; }
    g_site_scan  = h1;
    g_site_shine = h2;
    g_site_icon  = h3;
    g_located = 1;
    g_dbg_last_phase = 5;
    return 1;
}

static int write_opcode_at(uint64_t addr, unsigned char want) {
    unsigned char cur = 0;
    if (!rr_read(addr, &cur, 1)) return 0;
    if (cur != 0x58 && cur != 0x10) return 0;
    if (cur == want) return 1;
    return rr_write(addr, &want, 1) ? 1 : 0;
}

/* ------------------------------------------------------------------------- */
/* Direct data path: no opcode patching, no RVAs.                            */
/* ------------------------------------------------------------------------- */
/*
 * The opcode flip above depends on three RVAs that move with every build. The
 * reveal timing also lives in plain data, so drive that instead:
 *
 *   BattleEntitiesUpdater+0x68        -> BattleScreenContent
 *   BattleScreenContent+0x540         -> reveal view instance
 *   inst+0x58                         -> TimeToOneCellBorder (float)
 *   inst+0x18                         -> List<Pair>, items at +0x10, size at +0x18
 *   items+0x20+(i*0x18)               -> Pair, Description* at +0x10
 *   desc+0x40                         -> shine duration (float)
 *   desc+0x68                         -> icon reveal duration (float)
 *
 * desc+0x58 holds GlowColor. Writing a float there corrupts it -- the compiler
 * cannot catch that, so the offsets above are the whole contract.
 */
static int rw_f32(uint64_t addr, float v) {
    float cur = 0.f;
    if (!addr) return 0;
    if (!rr_read(addr, &cur, sizeof cur)) return 0;
    if (cur == v) return 1;
    return rr_write(addr, &v, sizeof v) ? 1 : 0;
}

/* A reveal view instance is recognisable by its own data: a List<Pair> at
 * +0x18 whose first entry resolves to a Description with a readable float at
 * +0x40. That is enough to reject a stale +0x540 without guessing classes. */
static int reveal_view_ok(uint64_t inst) {
    uint64_t list = 0, items = 0, desc = 0;
    int32_t size = 0;
    float probe = 0.f;

    if (!rr_read(inst + 0x18U, &list, sizeof list) || !list) return 0;
    if (!rr_read(list + 0x10U, &items, sizeof items) || !items) return 0;
    if (!rr_read(list + 0x18U, &size, sizeof size)) return 0;
    if (size <= 0 || size > 500) return 0;
    if (!rr_read(items + 0x20U + 0x10U, &desc, sizeof desc) || !desc) return 0;
    if (!rr_read(desc + 0x40U, &probe, sizeof probe)) return 0;
    return 1;
}

/* One-shot diagnostic: which leg of the chain failed, logged once per reason. */
static void loot_fail(const char *why) {
    static const char *s_last = NULL;
    static DWORD s_at = 0;
    DWORD now = GetTickCount();
    char path[MAX_PATH];
    const char *local;
    FILE *f;

    if (s_last && strcmp(s_last, why) == 0 && (DWORD)(now - s_at) < 15000U) return;
    s_last = why;
    s_at = now;

    local = getenv("LOCALAPPDATA");
    if (!local || !local[0]) return;
    snprintf(path, sizeof path, "%s\\RobRun", local);
    CreateDirectoryA(path, NULL);
    snprintf(path, sizeof path, "%s\\RobRun\\run", local);
    CreateDirectoryA(path, NULL);
    snprintf(path, sizeof path, "%s\\RobRun\\run\\antigravity_skin.log", local);
    if (fopen_s(&f, path, "a") != 0 || !f) return;
    fprintf(f, "[LOOT] %s\n", why);
    fclose(f);
}

static int instant_loot_write(uint64_t updater, int enabled) {
    uint64_t content = 0, inst = 0, list = 0, items = 0;
    int32_t size = 0, i;
    int ok = 0;

    if (!enabled || !updater) {
        if (enabled && !updater) loot_fail("battle updater null - not in a battle?");
        return 0;
    }
    if (!rr_read(updater + 0x68U, &content, sizeof content) || !content) {
        loot_fail("updater+0x68 == 0 (BattleScreenContent missing)");
        return 0;
    }
    if (!rr_read(content + 0x540U, &inst, sizeof inst) || !inst) {
        loot_fail("content+0x540 == 0 (reveal view instance missing)");
        return 0;
    }
    if (!reveal_view_ok(inst)) {
        loot_fail("content+0x540 is not a reveal view (List<Pair> check failed)");
        return 0;
    }

    ok += rw_f32(inst + 0x58U, 0.0001f);

    if (!rr_read(inst + 0x18U, &list, sizeof list) || !list) return ok;
    if (!rr_read(list + 0x10U, &items, sizeof items) || !items) return ok;
    if (!rr_read(list + 0x18U, &size, sizeof size)) return ok;
    if (size <= 0 || size > 500) return ok;

    for (i = 0; i < size; ++i) {
        uint64_t pair = items + 0x20U + (uint64_t)i * 0x18U;
        uint64_t desc = 0;
        if (!rr_read(pair + 0x10U, &desc, sizeof desc) || !desc) continue;
        ok += rw_f32(desc + 0x40U, 0.0f);
        ok += rw_f32(desc + 0x68U, 0.0f);
    }

    /* One line so "it works" is visible in the log, not inferred. */
    {
        static DWORD s_at = 0;
        DWORD now = GetTickCount();
        if (ok > 0 && (s_at == 0 || (DWORD)(now - s_at) >= 30000U)) {
            char msg[160];
            s_at = now;
            snprintf(msg, sizeof msg, "ok inst=0x%llX cells=%d writes=%d",
                     (unsigned long long)inst, (int)size, ok);
            loot_fail(msg);
        }
    }
    return ok;
}

void rr_fast_loot_tick(int enabled) {
    /* Data path first: it survives game updates that the RVA patch does not. */
    {
        static DWORD s_last_data = 0;
        DWORD now = GetTickCount();
        if ((DWORD)(now - s_last_data) >= 500U) {
            uint64_t bm = 0, beu = 0;
            int scanning = 0;
            s_last_data = now;
            game_scene_debug(&bm, &beu, &scanning);
            if (beu) instant_loot_write(beu, enabled);
        }
    }

    if (!g_located && !locate()) return;
    unsigned char want = enabled ? 0x10 : 0x58;
    int ok = 1;
    ok &= write_opcode_at(g_site_scan,  want);
    ok &= write_opcode_at(g_site_shine, want);
    ok &= write_opcode_at(g_site_icon,  want);
    if (ok) g_active = enabled ? 1 : 0;
}
/* Diagnostic: 0 = not located, 1 = located + inactive, 2 = located + patched. */
int rr_fast_loot_count(void) {
    if (!g_located) return 0;
    return g_active ? 2 : 1;
}

/* HUD diag: expose the three resolved opcode addresses so we can verify the
 * sig scan landed on the right site. Zero if not yet located. */
void rr_fast_loot_sites(uint64_t* scan, uint64_t* shine, uint64_t* icon) {
    if (scan)  *scan  = g_site_scan;
    if (shine) *shine = g_site_shine;
    if (icon)  *icon  = g_site_icon;
}

/* Dump-to-file scanner — runs ONCE in a background thread on first call.
 * Walks the entire GameAssembly.dll image looking for every movss
 * [reg+field], xmm? with trailing 00 00 00 where field is in {0x90..0xB0}.
 * Writes absolute addresses + context to %LOCALAPPDATA%\RobRun\fastloot.log.
 *
 * User then sends me the file and I update the hardcoded RVAs.
 */
static volatile LONG g_dump_started = 0;

static DWORD WINAPI dump_thread(LPVOID unused) {
    (void)unused;
    uint64_t base = 0; uint32_t size = 0;
    if (!rr_module("GameAssembly.dll", &base, &size) || !base || !size) return 0;

    char log_path[MAX_PATH]; log_path[0] = 0;
    const char* local = getenv("LOCALAPPDATA");
    if (local && local[0]) {
        snprintf(log_path, sizeof log_path, "%s\\RobRun", local);
        CreateDirectoryA(log_path, NULL);
        snprintf(log_path, sizeof log_path, "%s\\RobRun\\fastloot.log", local);
    } else {
        snprintf(log_path, sizeof log_path, "fastloot.log");
    }

    FILE* f = fopen(log_path, "w");
    if (!f) return 0;
    fprintf(f, "GameAssembly.dll base=0x%llX size=0x%X\n\n",
            (unsigned long long)base, (unsigned)size);

    /* Walk 32 KB slabs — rr_read's per-req cap is 64 KiB; keep under it. */
    #define SLAB 0x8000u
    uint8_t* buf = (uint8_t*)malloc(SLAB + 32);
    if (!buf) { fclose(f); return 0; }
    uint32_t off = 0;
    int total_hits = 0;
    while (off < size) {
        uint32_t n = (size - off) < SLAB ? (size - off) : SLAB;
        if (!rr_read(base + off, buf, n)) { off += n; continue; }
        /* Find every  0F 11 modrm field 00 00 00  where modrm is mod=10 and
         * field is in {0x30..0xB0}. That covers whatever base register the
         * compiler picked. */
        for (uint32_t i = 0; i + 8 <= n; ++i) {
            if (buf[i] != 0x0F || buf[i+1] != 0x11) continue;
            uint8_t modrm = buf[i+2];
            if ((modrm & 0xC0) != 0x80) continue;  /* require disp32 form */
            uint8_t field = buf[i+3];
            if (field < 0x30 || field > 0xB0) continue;
            if (buf[i+4] != 0 || buf[i+5] != 0 || buf[i+6] != 0) continue;
            /* Capture 6 bytes before + 10 bytes after for context. */
            uint32_t ctx_lo = i >= 6 ? i - 6 : 0;
            uint32_t ctx_hi = (i + 14 < n) ? i + 14 : n;
            uint64_t abs_addr = base + off + i;
            fprintf(f, "0x%llX  field=0x%02X  modrm=0x%02X  bytes:",
                    (unsigned long long)abs_addr, field, modrm);
            for (uint32_t j = ctx_lo; j < ctx_hi; ++j) fprintf(f, " %02X", buf[j]);
            fprintf(f, "\n");
            ++total_hits;
            if (total_hits >= 2000) break;  /* safety */
        }
        if (total_hits >= 2000) break;
        off += n;
    }
    free(buf);
    fprintf(f, "\n[done, %d hits]\n", total_hits);
    fclose(f);
    return 0;
}

/* Public: fire the dump. Idempotent per process. */
void rr_fast_loot_dump(void) {
    if (InterlockedCompareExchange(&g_dump_started, 1, 0) != 0) return;
    HANDLE h = CreateThread(NULL, 0, dump_thread, NULL, 0, NULL);
    if (h) CloseHandle(h);
}

/* Force-rerun the dump — clears the sentinel so the next rr_fast_loot_dump()
 * call spawns a new thread. Used when the game updates mid-session. */
void rr_fast_loot_dump_reset(void) {
    InterlockedExchange(&g_dump_started, 0);
}

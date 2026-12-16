/* rrtool_fast_loot_v2 — descriptor-tree walk port with original-duration restore.
 *
 * Walk: scene_debug -> updater (BattleEntitiesUpdater)
 *   -> +0x68 content (BattleScreenContent)
 *   -> +0x540 inst (InventoryRevealViewDescriptions)
 *      -> inst+0x58  TimeToOneCellBorder (float, write 0.0001f)
 *      -> +0x18 list (List<Pair>) -> +0x10 array (Pair[]) -> +0x20 + i*0x18 + 0x10 desc (RevealViewDescription)
 *                     -> desc+0x40 ShineSettings.Duration (float, zero)
 *                     -> desc+0x68 IconRevealSettings.Duration (float, zero)
 *
 * Saves original floats before patching and restores them when disabled.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <string.h>
#include <math.h>

#include "rrtool/rr_mem.h"
#include "rrtool/rr_game.h"
#include "rrtool/rr_unity.h"

#define LOOT_REVEAL_LIST  0x540u
#define LOOT_CELL_DELAY   0x58u
#define LOOT_LIST_PTR     0x18u
#define LOOT_ARRAY_PTR    0x10u
#define LOOT_LIST_SIZE    0x18u
#define LOOT_ARRAY_DATA   0x20u
#define LOOT_STRIDE       0x18u
#define LOOT_DESC_IN_PAIR 0x10u
#define LOOT_SHINE        0x40u
#define LOOT_ICON         0x68u
#define LOOT_MAX_ITEMS    512
#define LOOT_SAVED_CAP    1280

typedef struct {
    uint64_t addr;
    float    orig;
} fl_saved_float_t;

static fl_saved_float_t g_saved[LOOT_SAVED_CAP];
static int              g_saved_n = 0;
static int              g_patched_this_tick = 0;
static uint64_t         g_last_updater = 0;
static uint64_t         g_saved_inst = 0;
static int              g_last_list_size = 0;

/* Dynamic IL2CPP FieldInfo lookup by field name (cached, fallback-safe). */
static uint32_t fl_field_offset(uint64_t obj, const char *field_name, uint32_t fallback) {
    static struct { uint64_t klass; const char *name; uint32_t off; } cache[8];
    if (!PL(obj) || !field_name) return fallback;
    uint64_t klass = u_klass(obj);
    if (!PL(klass)) return fallback;

    for (int i = 0; i < 8; ++i) {
        if (cache[i].klass == klass && cache[i].name == field_name)
            return cache[i].off ? cache[i].off : fallback;
    }

    uint32_t resolved = 0;
    uint64_t fields = rr_u64(klass + 0x80u);
    uint32_t count  = rr_u32(klass + 0x120u) & 0xFFFFu;
    if (PL(fields) && count > 0 && count <= 512) {
        for (uint32_t i = 0; i < count; ++i) {
            uint64_t np = rr_u64(fields + (uint64_t)i * 0x20u);
            if (!PL(np)) break;
            char fn[128] = {0};
            if (!rr_read(np, fn, sizeof(fn) - 1)) break;
            fn[sizeof(fn) - 1] = '\0';
            if ((unsigned char)fn[0] < 0x20 || (unsigned char)fn[0] > 0x7E) break;
            if (strcmp(fn, field_name) == 0) {
                int32_t off = (int32_t)rr_u32(fields + (uint64_t)i * 0x20u + 0x18u);
                if (off > 0 && off < 0x2000) resolved = (uint32_t)off;
                break;
            }
        }
    }

    for (int i = 0; i < 8; ++i) {
        if (!cache[i].klass || (cache[i].klass == klass && cache[i].name == field_name)) {
            cache[i].klass = klass;
            cache[i].name  = field_name;
            cache[i].off   = resolved;
            break;
        }
    }
    return resolved ? resolved : fallback;
}

static void patch_float(uint64_t addr, float target, float max_valid) {
    float cur = 0.0f;
    if (!rr_read(addr, &cur, sizeof(cur))) return;
    if (!isfinite(cur) || cur < 0.0f || cur > max_valid) return;

    int found = 0;
    for (int i = 0; i < g_saved_n; ++i) {
        if (g_saved[i].addr == addr) {
            found = 1;
            break;
        }
    }
    if (!found && cur > target + 0.0005f && g_saved_n < LOOT_SAVED_CAP) {
        g_saved[g_saved_n].addr = addr;
        g_saved[g_saved_n].orig = cur;
        ++g_saved_n;
    }
    if (fabsf(cur - target) > 0.00005f) {
        rr_write(addr, &target, sizeof(target));
    }
}

static uint64_t fl_resolve_reveal_inst(uint64_t *out_updater) {
    char cls[128] = {0};
    uint64_t updater = 0, content = 0, inst = 0;
    if (out_updater) *out_updater = 0;

    game_scene_debug(NULL, &updater, NULL);
    if (!PL(updater)) return 0;
    if (!u_class_name(u_klass(updater), cls, sizeof(cls)) ||
        !strstr(cls, "BattleEntitiesUpdater")) return 0;

    uint32_t content_off = fl_field_offset(updater, "_battleScreenContent", 0x68u);
    content = rr_u64(updater + content_off);
    if (!PL(content) || !u_class_name(u_klass(content), cls, sizeof(cls)) ||
        !strstr(cls, "BattleScreenContent")) return 0;

    uint32_t rev_off = fl_field_offset(content, "<RevealViewDescriptions>k__BackingField", LOOT_REVEAL_LIST);
    inst = rr_u64(content + rev_off);
    if (!PL(inst) || !u_class_name(u_klass(inst), cls, sizeof(cls)) ||
        !strstr(cls, "InventoryRevealViewDescriptions")) return 0;

    if (out_updater) *out_updater = updater;
    return inst;
}

static void restore_floats(void) {
    uint64_t live_inst = fl_resolve_reveal_inst(NULL);
    /* Only write back if the exact InventoryRevealViewDescriptions instance is still live;
       never write into freed heap addresses after match exit or scene reload. */
    if (PL(live_inst) && live_inst == g_saved_inst) {
        for (int i = 0; i < g_saved_n; ++i) {
            if (PL(g_saved[i].addr)) {
                rr_write(g_saved[i].addr, &g_saved[i].orig, sizeof(float));
            }
        }
    }
    g_saved_n = 0;
    g_saved_inst = 0;
}

void rr_fast_loot_v2_tick(int enabled)
{
    g_patched_this_tick = 0;
    if (!enabled) {
        if (g_saved_n > 0) restore_floats();
        return;
    }

    uint64_t updater = 0, inst = 0, list = 0, array = 0;
    int size = 0, cap = 0;

    inst = fl_resolve_reveal_inst(&updater);
    if (!PL(inst)) return;

    if (inst != g_saved_inst) {
        /* Scene/match re-allocated descriptors: drop old addresses rather than leaking/writing stale ptrs. */
        g_saved_n = 0;
        g_saved_inst = inst;
    }

    /* Outer border delay (TimeToOneCellBorder). Never confuse with desc+0x58 (GlowColor). */
    patch_float(inst + LOOT_CELL_DELAY, 0.0001f, 60.0f);

    /* Inner List<Pair> where list+0x10 is Pair[] _items and list+0x18 is int _size. */
    list = rr_u64(inst + LOOT_LIST_PTR);
    if (!PL(list)) return;
    array = rr_u64(list + LOOT_ARRAY_PTR);
    if (!PL(array) || !rr_read(list + LOOT_LIST_SIZE, &size, sizeof(size))) return;
    if (!rr_read(array + 0x18, &cap, sizeof(cap))) cap = size;
    if (size <= 0 || size > LOOT_MAX_ITEMS || cap < size || cap > 2048) return;

    g_last_updater = updater;
    g_last_list_size = size;

    for (int i = 0; i < size; ++i) {
        uint64_t desc = 0;
        if (!rr_read(array + LOOT_ARRAY_DATA + (uint64_t)i * LOOT_STRIDE + LOOT_DESC_IN_PAIR,
                     &desc, sizeof(desc))) continue;
        if (!PL(desc)) continue;

        patch_float(desc + LOOT_SHINE, 0.0f, 60.0f);
        patch_float(desc + LOOT_ICON,  0.0f, 60.0f);

        ++g_patched_this_tick;
    }
}

int      rr_fast_loot_v2_desc_count(void) { return g_last_list_size; }
int      rr_fast_loot_v2_patched(void)    { return g_patched_this_tick; }
uint64_t rr_fast_loot_v2_class(void)      { return g_last_updater; }

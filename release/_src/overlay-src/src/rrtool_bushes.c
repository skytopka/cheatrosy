/* rrtool_bushes — Weed-bush ESP by rarity tier.
 *
 * Rob Run's WorldEntitiesModel._cargos dictionary at WEM+0xC8 is a flat list
 * of all floor-droppable cargo (bushes, crystals, drugs, etc). We walk it,
 * read each CargoModel's Description.Id string, and classify the Bush ones
 * into tiers 1..3 (growing1..3 or mature1..3). Positions come from the
 * replicated Transform at CargoModel+0x30.
 *
 * Only the bushes are kept — the rest of the cargo dict (crystals etc) is
 * already covered by other markers.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

#include "rrtool/rr_mem.h"
#include "rrtool/rr_unity.h"
#include "rrtool/rr_game.h"

#define BUSH_MAX  128
/* World-level bush dicts containing CargoModel entries. */
#define WEM_CARGOS          0xC8u
/* Growing-table placements — entries are CargoOpenWorkbenchSlotModel. */
#define WEM_WB_SLOTS        0xE8u
/* Building-attached cargo — entries are BuildingStaticCargoModel / BuildingRandomCargoModel. */
#define WEM_BCARGOS         0x100u

/* BaseBuildingCargoModel + Location*CargoDescription offsets. */
#define BBC_FIRST           0x10u
#define BBC_DESC            0x18u
#define LBCD_POS            0x24u
#define LSCD_CARGO_FN       0x30u
#define DELEGATE_TARGET     0x20u

/* CargoModel offsets (SDK 2026-11-13). */
#define CM_DESC          0x28u
#define CM_INTERACT_POS  0x38u

/* CargoOpenWorkbenchSlotModel layout (SDK [4127]):
 *   +0x10 _data                  -> CargoOpenWorkbenchSlotPublicData
 *   +0x18 SlotDescription
 *   +0x20 InteractPositionModel  (IPositionModel ref) */
#define WBS_DATA         0x10u
#define WBS_POS          0x20u

/* CargoOpenWorkbenchSlotPublicData [5137]:
 *   +0x20 <Cargo>          (generic wrapper) */
#define WBSPD_CARGO      0x20u

/* ReplicatedPrimitive-ish wrapper has value at +0x18 (same convention used
 * elsewhere in the port for ReplicatedPrimitiveData/IntData etc). */
#define PRIM_VALUE       0x18u

/* CargoDescription inherits Identified; the Id string sits at +0x10. */
#define CD_ID_STRING     0x10u

/* PositionModel: three contiguous floats at +0x10. */
#define POSMODEL_X       0x10u

typedef struct {
    RR_V3   pos;
    int32_t id;
    int     tier;       /* 1=green, 2=epic/purple, 3=legendary/gold */
    int     mature;     /* 0 growing, 1 harvest-ready */
} BUSH;

static BUSH          g_bushes[BUSH_MAX];
static int           g_nbush = 0;
static CRITICAL_SECTION g_cs;
static int           g_cs_ready = 0;

/* Diagnostics the overlay HUD reads to tell us why bushes don't draw. */
static int           g_dbg_cargo_n   = -1;  /* entries in WEM_CARGOS dict, -1 unknown */
static int           g_dbg_wb_n      = -1;  /* entries in WEM_WB_SLOTS dict */
static int           g_dbg_any_bush_id = 0; /* set once when ANY classify_bush matched */
static char          g_dbg_last_id[32]   = "-";
static char          g_dbg_first_cargo_id[32] = "-";
/* Class name of the first entries[0].value we saw in the WEM_CARGOS dict,
 * BEFORE any u_is filter. Tells us what the game actually hands back when
 * CargoDescription.Id read fails. */
static char          g_dbg_first_cls[48]  = "-";
/* Raw bytes at WEM+0xE8 (first 0x30) when _cargoOpenWorkbenchSlots dict walk
 * fails. The handoff asked for a hex dump so we can see if the offset moved. */
static uint8_t       g_dbg_wb_raw[0x30]   = {0};
static int           g_dbg_wb_raw_ok      = 0;
int rr_bush_debug(int* cargo_n, int* wb_n, int* any_bush, char* last_id, int last_id_cap,
                  char* first_id, int first_id_cap) {
    if (cargo_n) *cargo_n = g_dbg_cargo_n;
    if (wb_n) *wb_n = g_dbg_wb_n;
    if (any_bush) *any_bush = g_dbg_any_bush_id;
    if (last_id && last_id_cap > 0) { strncpy(last_id, g_dbg_last_id, (size_t)last_id_cap - 1); last_id[last_id_cap-1] = 0; }
    if (first_id && first_id_cap > 0) { strncpy(first_id, g_dbg_first_cargo_id, (size_t)first_id_cap - 1); first_id[first_id_cap-1] = 0; }
    return g_nbush;
}
/* Extended diag: class name of first cargo dict entry (unconditional) and
 * raw hex of the first 0x30 bytes at WEM+0xE8. */
int rr_bush_debug_ex(char* first_cls, int first_cls_cap,
                     uint8_t* wb_raw, int wb_raw_cap) {
    if (first_cls && first_cls_cap > 0) {
        strncpy(first_cls, g_dbg_first_cls, (size_t)first_cls_cap - 1);
        first_cls[first_cls_cap - 1] = 0;
    }
    if (wb_raw && wb_raw_cap > 0) {
        int n = wb_raw_cap < (int)sizeof g_dbg_wb_raw ? wb_raw_cap : (int)sizeof g_dbg_wb_raw;
        memcpy(wb_raw, g_dbg_wb_raw, (size_t)n);
    }
    return g_dbg_wb_raw_ok;
}

/* Classify a CargoDescription Id string ("BushGrowing2", "BushMature3", etc).
 * Return 0 when it is not a bush description. */
static int classify_bush(const char* id, int* tier_out, int* mature_out) {
    if (!id || id[0] != 'B') return 0;
    if (strncmp(id, "Bush", 4) != 0) return 0;
    int mature;
    const char* rest = id + 4;
    if (!strncmp(rest, "Growing", 7))      { mature = 0; rest += 7; }
    else if (!strncmp(rest, "Mature", 6))  { mature = 1; rest += 6; }
    else return 0;
    int tier = 0;
    if (rest[0] >= '1' && rest[0] <= '3') tier = rest[0] - '0';
    if (!tier) return 0;
    *tier_out = tier;
    *mature_out = mature;
    return 1;
}

/* Rebuild the bush cache. Called from the reader thread every ~500 ms. */
void rr_bush_refresh(uint64_t world) {
    if (!g_cs_ready) { InitializeCriticalSection(&g_cs); g_cs_ready = 1; }
    if (!PL(world)) {
        /* world handle isn't ready yet — signal in the HUD diag so we don't
         * confuse "world missing" with "dict empty". */
        g_dbg_cargo_n = -2;
        g_dbg_wb_n    = -2;
        return;
    }

    BUSH staged[BUSH_MAX];
    int total = 0;

    /* Helper: stage a bush if everything validates. */
    #define STAGE_BUSH(POS, KEY, TIER, MATURE) do { \
        int _dup = 0; \
        for (int _k = 0; _k < total; ++_k) if (staged[_k].id == (KEY)) { _dup = 1; break; } \
        if (!_dup) { \
            staged[total].pos    = (POS); \
            staged[total].id     = (KEY); \
            staged[total].tier   = (TIER); \
            staged[total].mature = (MATURE); \
            ++total; \
        } \
    } while (0)

    /* Pass 1: world _cargos — flat CargoModel entries (planted bushes in open
     * world, mature + growing). */
    {
        uint64_t dict = rr_u64(world + WEM_CARGOS);
        int n = 0, stride = 0; uint64_t entries = 0;
        if (PL(dict) && u_dict(dict, &n, &entries, &stride) && stride == 0x18 &&
            n >= 0 && n <= 4096) {
            g_dbg_cargo_n = n;
            int first_logged = 0;
            for (int i = 0; i < n && total < BUSH_MAX; ++i) {
                uint8_t row[0x18]; uint64_t obj; int32_t key;
                if (!rr_read(entries + (uint64_t)i * 0x18, row, sizeof row)) break;
                memcpy(&key, row + 8, 4);
                memcpy(&obj, row + 0x10, 8);

                /* Unconditional first-entry class probe — captures the real
                 * class name BEFORE any u_is filter rejects us. */
                if (i == 0 && PL(obj)) {
                    char cls[48] = {0};
                    if (u_class_name(u_klass(obj), cls, sizeof cls) && cls[0]) {
                        strncpy(g_dbg_first_cls, cls, sizeof g_dbg_first_cls - 1);
                        g_dbg_first_cls[sizeof g_dbg_first_cls - 1] = 0;
                    } else {
                        strncpy(g_dbg_first_cls, "?", sizeof g_dbg_first_cls - 1);
                    }
                }

                if (!u_is(obj, "CargoModel")) continue;

                uint64_t desc = rr_u64(obj + CM_DESC);
                if (!u_is(desc, "CargoDescription") &&
                    !u_is(desc, "CumulativeCargoDescription")) continue;

                char idbuf[48] = {0};
                if (!u_string(rr_u64(desc + CD_ID_STRING), idbuf, sizeof idbuf)) continue;

                /* Remember the first cargo id we see so the HUD can tell us
                 * what IL2CPP is actually naming these — the classifier may be
                 * looking for strings that no longer match. */
                if (!first_logged) {
                    strncpy(g_dbg_first_cargo_id, idbuf, sizeof(g_dbg_first_cargo_id) - 1);
                    g_dbg_first_cargo_id[sizeof(g_dbg_first_cargo_id) - 1] = 0;
                    first_logged = 1;
                }
                /* Always remember the last id we classified (match or not) so
                 * if the classifier never fires at least we see examples. */
                strncpy(g_dbg_last_id, idbuf, sizeof(g_dbg_last_id) - 1);
                g_dbg_last_id[sizeof(g_dbg_last_id) - 1] = 0;

                int tier = 0, mature = 0;
                if (!classify_bush(idbuf, &tier, &mature)) continue;
                g_dbg_any_bush_id = 1;

                RR_V3 p = {0,0,0};
                uint64_t ip = rr_u64(obj + CM_INTERACT_POS);
                if (!PL(ip)) continue;
                if (!u_is(ip, "PositionModel") && !u_is(ip, "InteractPositionModel")) continue;
                if (!rr_read(ip + POSMODEL_X, &p, sizeof p)) continue;
                if (!isfinite(p.x) || !isfinite(p.y) || !isfinite(p.z)) continue;
                if (fabsf(p.x) > 500000 || fabsf(p.y) > 500000 || fabsf(p.z) > 500000) continue;

                STAGE_BUSH(p, key, tier, mature);
            }
        }
    }

    /* Pass 2: _cargoOpenWorkbenchSlots — growing tables. Each entry is a
     * CargoOpenWorkbenchSlotModel whose _data holds the live cargo. */
    {
        uint64_t dict = rr_u64(world + WEM_WB_SLOTS);
        /* Dump the first 0x30 bytes at the dict ptr so we can see if the dict
         * layout shifted — buckets/entries/count live in the first 0x28. */
        if (PL(dict)) {
            g_dbg_wb_raw_ok = rr_read(dict, g_dbg_wb_raw, sizeof g_dbg_wb_raw) ? 1 : 0;
        } else {
            g_dbg_wb_raw_ok = 0;
        }
        int n = 0, stride = 0; uint64_t entries = 0;
        if (PL(dict) && u_dict(dict, &n, &entries, &stride) && stride == 0x18 &&
            n >= 0 && n <= 4096) {
            g_dbg_wb_n = n;
            for (int i = 0; i < n && total < BUSH_MAX; ++i) {
                uint8_t row[0x18]; uint64_t slot; int32_t key;
                if (!rr_read(entries + (uint64_t)i * 0x18, row, sizeof row)) break;
                memcpy(&key, row + 8, 4);
                memcpy(&slot, row + 0x10, 8);
                if (!u_is(slot, "CargoOpenWorkbenchSlotModel")) continue;

                uint64_t data = rr_u64(slot + WBS_DATA);
                if (!u_is(data, "CargoOpenWorkbenchSlotPublicData")) continue;

                /* <Cargo> is a ReplicatedPrimitive<CargoDescription>. Strip the
                 * wrapper. Some RPs hold the ref inline at +0x18, others store
                 * the CargoDescription* directly as the backing field; try both. */
                uint64_t cargo_wrap = rr_u64(data + WBSPD_CARGO);
                if (!PL(cargo_wrap)) continue;
                uint64_t desc = 0;
                /* Direct CargoDescription? */
                if (u_is(cargo_wrap, "CargoDescription") ||
                    u_is(cargo_wrap, "CumulativeCargoDescription")) {
                    desc = cargo_wrap;
                } else {
                    /* Wrapper — unwrap +0x18. */
                    uint64_t v = rr_u64(cargo_wrap + PRIM_VALUE);
                    if (u_is(v, "CargoDescription") || u_is(v, "CumulativeCargoDescription"))
                        desc = v;
                }
                if (!PL(desc)) continue;

                char idbuf[48] = {0};
                if (!u_string(rr_u64(desc + CD_ID_STRING), idbuf, sizeof idbuf)) continue;

                int tier = 0, mature = 0;
                if (!classify_bush(idbuf, &tier, &mature)) continue;

                RR_V3 p = {0,0,0};
                uint64_t ip = rr_u64(slot + WBS_POS);
                if (!PL(ip)) continue;
                if (!u_is(ip, "PositionModel") && !u_is(ip, "InteractPositionModel")) continue;
                if (!rr_read(ip + POSMODEL_X, &p, sizeof p)) continue;
                if (!isfinite(p.x) || !isfinite(p.y) || !isfinite(p.z)) continue;
                if (fabsf(p.x) > 500000 || fabsf(p.y) > 500000 || fabsf(p.z) > 500000) continue;

                STAGE_BUSH(p, key, tier, mature);
            }
        }
    }

    /* Pass 3: _buildingCargos — building-attached static/random cargo placements. */
    {
        uint64_t dict = rr_u64(world + WEM_BCARGOS);
        int n = 0, stride = 0; uint64_t entries = 0;
        if (PL(dict) && u_dict(dict, &n, &entries, &stride) && stride == 0x18 &&
            n >= 0 && n <= 4096) {
            for (int i = 0; i < n && total < BUSH_MAX; ++i) {
                uint8_t row[0x18]; uint64_t obj; int32_t key;
                if (!rr_read(entries + (uint64_t)i * 0x18, row, sizeof row)) break;
                memcpy(&key, row + 8, 4);
                memcpy(&obj, row + 0x10, 8);
                if (!PL(obj)) continue;

                int is_static = u_is(obj, "BuildingStaticCargoModel");
                int is_random = !is_static && u_is(obj, "BuildingRandomCargoModel");
                if (!is_static && !is_random) continue;

                uint64_t ldesc = rr_u64(obj + BBC_DESC);
                if (!PL(ldesc)) continue;

                uint64_t cdesc = 0;
                if (is_static) {
                    uint64_t taken_wrap = rr_u64(obj + BBC_FIRST);
                    if (PL(taken_wrap)) {
                        uint8_t taken = 0;
                        if (rr_read(taken_wrap + PRIM_VALUE, &taken, 1) && taken)
                            continue;
                    }
                    uint64_t fn = rr_u64(ldesc + LSCD_CARGO_FN);
                    uint64_t tg = PL(fn) ? rr_u64(fn + DELEGATE_TARGET) : 0;
                    cdesc = (PL(tg) && tg != ldesc) ? rr_u64(tg + 0x10u) : 0;
                    if (!PL(cdesc) && PL(fn) &&
                        (u_is(fn, "CargoDescription") || u_is(fn, "CumulativeCargoDescription")))
                        cdesc = fn;
                } else {
                    uint64_t dref = rr_u64(obj + BBC_FIRST);
                    if (!PL(dref)) continue;
                    cdesc = rr_u64(dref + PRIM_VALUE);
                }
                if (!PL(cdesc)) continue;

                char idbuf[48] = {0};
                if (!u_string(rr_u64(cdesc + CD_ID_STRING), idbuf, sizeof idbuf)) continue;

                int tier = 0, mature = 0;
                if (!classify_bush(idbuf, &tier, &mature)) continue;

                RR_V3 p = {0,0,0};
                if (!rr_read(ldesc + LBCD_POS, &p, sizeof p)) continue;
                if (!isfinite(p.x) || !isfinite(p.y) || !isfinite(p.z)) continue;
                if (fabsf(p.x) > 500000 || fabsf(p.y) > 500000 || fabsf(p.z) > 500000) continue;

                STAGE_BUSH(p, key ^ 0x40000000, tier, mature);
            }
        }
    }

    #undef STAGE_BUSH
    EnterCriticalSection(&g_cs);
    memcpy(g_bushes, staged, sizeof(BUSH) * (size_t)total);
    g_nbush = total;
    LeaveCriticalSection(&g_cs);
}

/* Snapshot into caller-owned buffer. Returns entry count. */
int rr_bush_snapshot(RR_V3* pos, int* tier, int* mature, int max) {
    if (!g_cs_ready) return 0;
    EnterCriticalSection(&g_cs);
    int n = g_nbush < max ? g_nbush : max;
    for (int i = 0; i < n; ++i) {
        pos[i]    = g_bushes[i].pos;
        tier[i]   = g_bushes[i].tier;
        mature[i] = g_bushes[i].mature;
    }
    LeaveCriticalSection(&g_cs);
    return n;
}

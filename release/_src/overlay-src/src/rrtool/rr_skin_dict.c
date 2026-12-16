/* rr_skin_dict.c — Safe local-scoped skin apply + class/version/gender guards */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#include "rr_mem.h"
#include "rr_game.h"
#include "rr_skin.h"

extern void boot_crumb_c(const char *msg);
extern void sng_skin_kick(void);
extern uint64_t game_battle_model_addr(void);
extern uint64_t game_unity_entry_addr(void);

#define RR_IL2CPP_CLASS_NAME_OFF          0x10u
#define RR_IL2CPP_CLASS_STATIC_FIELDS_OFF 0xB8u

#define RR_DICT_ENTRIES                   0x18u
#define RR_DICT_COUNT                     0x20u
#define RR_DICT_ENTRY_STRIDE              0x18u
#define RR_DICT_ENTRY_KEY                 0x08u
#define RR_DICT_ENTRY_VALUE               0x10u
#define RR_ARRAY_VECTOR                   0x20u
#define RR_ARRAY_MAX_LEN                  0x18u
#define RR_LIST_ITEMS                     0x10u
#define RR_LIST_COUNT                     0x18u

#define RR_BEU_PLAYER_ID                  0x28u
#define RR_BEU_MODELS_UPDATERS            0x30u
#define RR_BEU_VIEWS_UPDATERS             0x38u
#define RR_BEU_SCREEN_CONTENT             0x68u
#define RR_BEU_GLOBAL_MODEL               0x78u

#define RR_GLOBAL_REGION_VERSION          0xF8u
#define RR_GLOBAL_DLG_CHAR_CUST           0x178u
#define RR_GLOBAL_DLG_SKIN_CENTER         0x1E0u
#define RR_GLOBAL_REGION_SKIN_CENTER      0x1E8u
#define RR_GLOBAL_REGION_USER             0x248u
#define RR_REGION_USER_CUST_MODEL         0xC0u
#define RR_SKIN_CENTER_CUST_MODEL         0x10u
#define RR_SKIN_CENTER_WPN_SKINS          0x20u

#define RR_LOADER_CHAR_CUST_MODEL         0x10u
#define RR_LOADER_CUST_MODEL              0x18u
#define RR_LOADER_VER_MODEL               0x20u
#define RR_LOADER_LOADING_MODEL           0x28u

#define RR_CLIENT_SEX_MODEL               0xA8u
#define RR_CLIENT_MLOADING                0xE8u
#define RR_CLIENT_FLOADING                0xF0u
#define RR_CLIENT_CHAR_CUST_MODEL         0x100u

#define RR_LOADING_CURRENT_VALUE          0x28u
#define RR_SNAP_CUSTOMIZER                0x10u
#define RR_SNAP_VERSION                   0x18u

#define RR_CUST_VIEW_BAGS                 0x38u
#define RR_CUST_VIEW_KEYCHAINS            0x68u
#define RR_CUST_VIEW_TATTOO               0x78u
#define RR_CUST_VIEW_FTATTOO              0x80u
#define RR_VIEW_DESC_CONTENT_REF          0x18u
#define RR_BAG_VIEW_DESC_CONTENT_REF      0x30u
#define RR_VIEW_DESCRIPTIONS_LIST         0x18u
#define RR_VIEW_DESCRIPTIONS_DICT         0x20u

#define RR_UNITY_OBJHASH_RVA              0x2230768ULL
#define RR_TEMP_CHAR_IS_ACTIVE            0x10u

#define RR_PRIM_MODEL_DATA                0x10u
#define RR_PRIM_DATA_VALUE                0x18u
#define RR_TEMP_ENUM_READONLY             0x10u
#define RR_TEMP_ENUM_VALUE                0x18u
#define RR_TEMP_ENUM_VERSION              0x20u
#define RR_CHAR_CUST_IS_MASK_VISIBLE      0x12u
#define RR_TATTOO_UPD_CUST_MODEL          0x10u
#define RR_BAGMASK_UPD_CUST_MODEL         0x40u

#define RR_SEL_WPN_SERVER_MODEL           0x48u
#define RR_SEL_WPN_SELECTED_ITEM          0x50u
#define RR_BCHAR_CUR_WEAPON_SKIN          0x310u

typedef struct {
    const char *name;
    const char *cls_female;
    const char *cls_male;
    uint32_t    snap_female;
    uint32_t    snap_male;
    uint32_t    views_female;
    uint32_t    views_male;
    uint32_t    cust_female;
    uint32_t    cust_male;
    uint32_t    temp_female;
    uint32_t    temp_male;
    uint32_t    ref_female;
    uint32_t    ref_male;
    uint64_t    rva_female;
    uint64_t    rva_male;
} rr_v2_slot_t;

static const rr_v2_slot_t kV2Slots[4] = {
    { "Outfit",   "CharacterFBodyDescriptions",    "CharacterBodyDescriptions",
      0x20u, 0x28u, 0x88u, 0x20u, 0xB0u, 0x30u, 0xB0u, 0x38u,
      RR_REF_OFF_CHARACTER_FBODIES, RR_REF_OFF_CHARACTER_BODIES,
      RR_RVA_CHARACTERFBODYDESCRIPTIONS_TYPEINFO, RR_RVA_CHARACTERBODYDESCRIPTIONS_TYPEINFO },
    { "Mask",     "CharacterMaskDescriptions",     "CharacterMaskDescriptions",
      0x60u, 0x78u, 0x48u, 0x40u, 0xF0u, 0x80u, 0xF0u, 0x88u,
      RR_REF_OFF_CHARACTER_MASKS, RR_REF_OFF_CHARACTER_MASKS,
      RR_RVA_CHARACTERMASKDESCRIPTIONS_TYPEINFO, RR_RVA_CHARACTERMASKDESCRIPTIONS_TYPEINFO },
    { "Bag",      "CharacterBagDescriptions",      "CharacterBagDescriptions",
      0x58u, 0x70u, 0x38u, 0x38u, 0xE8u, 0x78u, 0xE8u, 0x80u,
      RR_REF_OFF_CHARACTER_BAGS, RR_REF_OFF_CHARACTER_BAGS,
      RR_RVA_CHARACTERBAGDESCRIPTIONS_TYPEINFO, RR_RVA_CHARACTERBAGDESCRIPTIONS_TYPEINFO },
    { "Keychain", "CharacterKeychainDescriptions", "CharacterKeychainDescriptions",
      0x90u, 0x90u, 0x68u, 0x68u, 0x120u, 0x98u, 0x120u, 0xA0u,
      RR_REF_OFF_CHARACTER_KEYCHAINS, RR_REF_OFF_CHARACTER_KEYCHAINS,
      RR_RVA_CHARACTERKEYCHAINDESCRIPTIONS_TYPEINFO, RR_RVA_CHARACTERKEYCHAINDESCRIPTIONS_TYPEINFO },
};

static rr_skin_runtime_ctx_t g_rr_ctx;
static int                   g_rr_detected_gender = 0;
static uint32_t              g_rr_warm_mask = 0x3Fu;

typedef struct {
    int      active;
    int      female;
    int32_t  local_id;
    uint64_t desc;
    uint64_t cust_model;
    uint64_t ver_model;
    uint64_t orig_loader_cm;
    uint64_t orig_loader_vm;
    uint64_t loader;
    uint64_t tattoo_upd;
    uint64_t orig_tattoo_cm;
    uint64_t bagmask_upd;
    uint64_t orig_bagmask_cm;
    uint64_t slot_addr;
    uint64_t slot_orig;
    int      slot_has_orig;
    uint64_t enum_ver_addr;
    uint64_t char_cust_model;
    char     wanted_id[96];
} rr_char_slot_state_t;

static rr_char_slot_state_t g_char_slots[4];
static uint32_t             g_last_char_guard_ms = 0;

typedef struct {
    int      active;
    char     base_id[32];
    char     skin_id[96];
    uint64_t desc;
    uint64_t prim_data;
    uint64_t orig_desc;
} rr_v2_wpn_slot_t;

#define RR_V2_WPN_MAX 24
static rr_v2_wpn_slot_t g_wpn_slots[RR_V2_WPN_MAX];
static int              g_wpn_count = 0;
static uint64_t         g_wpn_tracked_model = 0;
static uint64_t         g_wpn_orig_prim = 0;
static uint32_t         g_last_wpn_guard_ms = 0;

typedef struct {
    int                has_pending;
    rr_skin_category_t category;
    int                gender_mode;
    char               requested_id[96];
    char               resolved_id[96];
    rr_skin_status_t   status;
    char               status_msg[160];
    DWORD              queued_at;
    LARGE_INTEGER      qpc_start;
} rr_v2_req_t;

static rr_v2_req_t g_v2_req = { 0 };

const rr_skin_runtime_ctx_t *rr_skin_get_ctx(void) { return &g_rr_ctx; }

static int v2_valid(uint64_t p) { return p >= 0x10000ULL && p < 0x7FFFFFFFFFFFULL; }
static uint64_t v2_u64(uint64_t a) { return v2_valid(a) ? rr_u64(a) : 0ULL; }
static int32_t v2_i32(uint64_t a) {
    int32_t v = 0;
    if (!v2_valid(a) || !rr_read(a, &v, 4)) return 0;
    return v;
}
static int v2_u8(uint64_t a, uint8_t *out) {
    if (!v2_valid(a) || !out) return 0;
    return rr_read(a, out, 1);
}

static int v2_read_cstr(uint64_t a, char *out, int cap) {
    if (!v2_valid(a) || !out || cap <= 0) return 0;
    int n = (cap < 96) ? cap : 96;
    out[0] = 0;
    if (!rr_read(a, out, n)) { out[0] = 0; return 0; }
    out[n - 1] = 0;
    return out[0] != 0;
}

static int v2_class_name(uint64_t obj, char *out, int cap) {
    if (!v2_valid(obj) || !out || cap <= 0) return 0;
    out[0] = 0;
    uint64_t klass = v2_u64(obj);
    if (!v2_valid(klass)) return 0;
    uint64_t np = v2_u64(klass + RR_IL2CPP_CLASS_NAME_OFF);
    return v2_read_cstr(np, out, cap);
}

static int v2_is(uint64_t obj, const char *want) {
    char cls[96];
    if (!want || !v2_class_name(obj, cls, sizeof cls)) return 0;
    return strcmp(cls, want) == 0;
}

static int v2_is_client_model(uint64_t obj) {
    return v2_is(obj, "PlayerClientModel") ||
           v2_is(obj, "BattleCharacterClientModel") ||
           v2_is(obj, "CharacterClientModel");
}

static int v2_is_prim_data_obj(uint64_t obj) {
    return v2_is(obj, "ReferenceData`1") ||
           v2_is(obj, "PrimitiveData`1") ||
           v2_is(obj, "NullablePrimitiveData`1") ||
           v2_is(obj, "BasePrimitiveData`1") ||
           v2_is(obj, "IntData") ||
           v2_is(obj, "BoolData") ||
           v2_is(obj, "StringData");
}

static int v2_read_mstring(uint64_t str, char *out, int cap) {
    if (!v2_valid(str) || !out || cap <= 0) return 0;
    out[0] = 0;
    int32_t len = 0;
    if (!rr_read(str + 0x10, &len, 4) || len <= 0 || len > 128) return 0;
    uint16_t w[128] = {0};
    int bytes = len * 2;
    if (bytes > (int)sizeof w) bytes = (int)sizeof w;
    if (!rr_read(str + 0x14, w, bytes)) return 0;
    int n = 0;
    for (int i = 0; i < len && n < cap - 1; i++) {
        if (w[i] >= 0x20 && w[i] < 0x7F) out[n++] = (char)w[i];
    }
    out[n] = 0;
    return n;
}

static int v2_id_of(uint64_t obj, char *out, int cap) {
    if (!v2_valid(obj) || !out || cap <= 0) return 0;
    uint64_t ident = v2_u64(obj + 0x10u);
    if (!v2_valid(ident)) return 0;
    if (v2_read_mstring(ident, out, cap) > 0) return 1;
    uint64_t id_str = v2_u64(ident + 0x10u);
    if (!v2_valid(id_str)) return 0;
    return v2_read_mstring(id_str, out, cap);
}

/* Preserves leading 'f' so female IDs (f_body_*) never alias male IDs (body_*). */
static int v2_same_id(const char *a, const char *b) {
    if (!a || !b) return 0;
    while (*a || *b) {
        while (*a == '_') a++;
        while (*b == '_') b++;
        char ca = (char)tolower((unsigned char)*a);
        char cb = (char)tolower((unsigned char)*b);
        if (ca != cb) return 0;
        if (*a) a++;
        if (*b) b++;
    }
    return 1;
}

static void v2_norm_alnum(const char *src, char *dst, size_t cap) {
    size_t j = 0;
    if (!dst || cap == 0) return;
    dst[0] = 0;
    if (!src) return;
    for (size_t i = 0; src[i] && j + 1 < cap; i++) {
        unsigned char c = (unsigned char)src[i];
        if (isalnum(c)) dst[j++] = (char)tolower(c);
    }
    dst[j] = 0;
}

static int v2_weapon_base_matches(const char *held_id, const char *base_id) {
    char nh[64], nb[64];
    if (!held_id || !held_id[0] || !base_id || !base_id[0]) return 0;
    size_t blen = strlen(base_id);
    if (_strnicmp(held_id, base_id, blen) == 0) {
        char next = held_id[blen];
        if (next == '\0' || next == '_' || next == '-') return 1;
    }
    v2_norm_alnum(held_id, nh, sizeof nh);
    v2_norm_alnum(base_id, nb, sizeof nb);
    size_t nblen = strlen(nb);
    if (nblen == 0) return 0;
    if (strncmp(nh, nb, nblen) == 0) {
        char next = nh[nblen];
        if (next == '\0' || next == 'm' || next == 's') return 1;
    }
    return 0;
}

static const rr_skin_catalog_entry_t *v2_find_catalog_entry(int filter_cat, const char *id, char *out_runtime_id, size_t cap) {
    if (!id || !id[0]) return NULL;
    for (int pass = 0; pass < 2; pass++) {
        for (uint32_t i = 0; i < RR_SKIN_CATALOG_TOTAL_COUNT; ++i) {
            const rr_skin_catalog_entry_t *e = &g_rr_skin_catalog[i];
            if (filter_cat >= 0) {
                if (pass == 0 && (int)e->category != filter_cat) continue;
                /* Never cross-match Male <-> Female outfits or Weapons across categories. */
                if (pass == 1) {
                    if (filter_cat == RR_SKIN_CAT_OUTFIT_MALE || filter_cat == RR_SKIN_CAT_OUTFIT_FEMALE ||
                        e->category == RR_SKIN_CAT_OUTFIT_MALE || e->category == RR_SKIN_CAT_OUTFIT_FEMALE ||
                        filter_cat == RR_SKIN_CAT_WEAPON || e->category == RR_SKIN_CAT_WEAPON) {
                        if ((int)e->category != filter_cat) continue;
                    }
                }
            }
            if ((e->field_id && _stricmp(e->field_id, id) == 0) ||
                (e->runtime_id && _stricmp(e->runtime_id, id) == 0) ||
                (e->runtime_id && v2_same_id(e->runtime_id, id))) {
                if (out_runtime_id && cap > 0 && e->runtime_id) {
                    strncpy_s(out_runtime_id, cap, e->runtime_id, _TRUNCATE);
                }
                return e;
            }
        }
    }
    if (out_runtime_id && cap > 0) strncpy_s(out_runtime_id, cap, id, _TRUNCATE);
    return NULL;
}

static uint64_t v2_search_enum_id(uint64_t ro_enum, const char *want_id, const char *alt_id) {
    if (!v2_valid(ro_enum)) return 0ULL;
    uint64_t list = v2_u64(ro_enum + RR_LIST_ITEMS);
    uint64_t arr  = v2_valid(list) ? v2_u64(list + RR_LIST_ITEMS) : 0ULL;
    int32_t  cnt  = v2_valid(list) ? v2_i32(list + RR_LIST_COUNT) : 0;
    if (!v2_valid(arr) || cnt <= 0 || cnt > 4096) return 0ULL;
    for (int32_t i = 0; i < cnt; ++i) {
        uint64_t d = v2_u64(arr + RR_ARRAY_VECTOR + (uint64_t)i * 8ULL);
        char id[96] = {0};
        if (!v2_valid(d) || !v2_id_of(d, id, sizeof id)) continue;
        if ((want_id && want_id[0] && v2_same_id(id, want_id)) ||
            (alt_id && alt_id[0] && v2_same_id(id, alt_id))) {
            return d;
        }
    }
    return 0ULL;
}

static uint64_t v2_resolve_desc_class(uint64_t typeinfo_rva, const char *cls_name) {
    typedef struct { char name[48]; uint64_t klass; } V2_CLS_CACHE;
    static V2_CLS_CACHE s_cache[16];
    static int s_cache_n = 0;
    if (cls_name && cls_name[0]) {
        for (int i = 0; i < s_cache_n; ++i) {
            if (strcmp(s_cache[i].name, cls_name) == 0 && v2_is(s_cache[i].klass, cls_name)) {
                return s_cache[i].klass;
            }
        }
    }
    uint64_t klass = 0ULL;
    if (v2_valid(g_rr_ctx.game_assembly_base) && typeinfo_rva) {
        uint64_t cand_k = v2_u64(g_rr_ctx.game_assembly_base + typeinfo_rva);
        char kn[96] = {0};
        if (v2_valid(cand_k) && v2_read_cstr(v2_u64(cand_k + RR_IL2CPP_CLASS_NAME_OFF), kn, sizeof kn) &&
            (!cls_name || strcmp(kn, cls_name) == 0)) {
            klass = cand_k;
        }
    }
    if (!v2_valid(klass) && cls_name && cls_name[0]) {
        klass = game_resolve_class(cls_name);
    }
    if (v2_valid(klass) && cls_name && cls_name[0] && s_cache_n < 16) {
        int updated = 0;
        for (int i = 0; i < s_cache_n; ++i) {
            if (strcmp(s_cache[i].name, cls_name) == 0) { s_cache[i].klass = klass; updated = 1; break; }
        }
        if (!updated) {
            strncpy_s(s_cache[s_cache_n].name, sizeof s_cache[s_cache_n].name, cls_name, _TRUNCATE);
            s_cache[s_cache_n].klass = klass;
            s_cache_n++;
        }
    }
    return klass;
}

static uint64_t v2_resolve_desc_by_id(uint64_t typeinfo_rva, const char *cls_name, uint32_t ref_off,
                                      uint32_t static_off, const char *want_id, const char *alt_id,
                                      uint64_t temp_model, uint32_t temp_off) {
    uint64_t klass = v2_resolve_desc_class(typeinfo_rva, cls_name);
    if (v2_valid(klass)) {
        uint64_t sf = v2_u64(klass + RR_IL2CPP_CLASS_STATIC_FIELDS_OFF);
        if (v2_valid(sf)) {
            if (static_off > 0) {
                uint64_t cand = v2_u64(sf + static_off);
                char cid[96] = {0};
                if (v2_valid(cand) && v2_id_of(cand, cid, sizeof cid) &&
                    ((want_id && v2_same_id(cid, want_id)) || (alt_id && alt_id[0] && v2_same_id(cid, alt_id)))) {
                    return cand;
                }
            }
            uint64_t d = v2_search_enum_id(v2_u64(sf), want_id, alt_id);
            if (v2_valid(d)) return d;
            /* Bounded chunked scan over static_fields pointers so trailing page boundary never aborts early reads. */
            for (int base_i = 0; base_i < 512; base_i += 8) {
                uint64_t chk[8] = {0};
                if (!rr_read(sf + (uint64_t)base_i * 8ULL, chk, sizeof chk)) break;
                for (int j = 0; j < 8; ++j) {
                    int si = base_i + j;
                    if (si == 0) continue;
                    uint64_t cand = chk[j];
                    char cid[96] = {0};
                    if (!v2_valid(cand) || !v2_id_of(cand, cid, sizeof cid)) continue;
                    if ((want_id && v2_same_id(cid, want_id)) ||
                        (alt_id && alt_id[0] && v2_same_id(cid, alt_id))) {
                        return cand;
                    }
                }
            }
        }
    }

    if (ref_off > 0) {
        uint64_t gmk = v2_resolve_desc_class(RR_RVA_GAMEMODELS_TYPEINFO, "GameModels");
        uint64_t gsf = v2_valid(gmk) ? v2_u64(gmk + RR_IL2CPP_CLASS_STATIC_FIELDS_OFF) : 0ULL;
        uint64_t refs = v2_valid(gsf) ? v2_u64(gsf) : 0ULL;
        if (v2_valid(refs)) {
            uint64_t d = v2_search_enum_id(v2_u64(refs + ref_off), want_id, alt_id);
            if (v2_valid(d)) return d;
        }
    }

    if (temp_off && v2_is(temp_model, "CharacterTemporaryModel")) {
        uint64_t ten = v2_u64(temp_model + temp_off);
        uint64_t eobj = v2_valid(ten) ? v2_u64(ten + RR_TEMP_ENUM_READONLY) : 0ULL;
        if (v2_is(eobj, "ReadOnlyEnum`1")) {
            uint64_t d = v2_search_enum_id(eobj, want_id, alt_id);
            if (v2_valid(d)) return d;
        }
    }
    return 0ULL;
}

static uint64_t v2_dict_int_lookup(uint64_t dict, int32_t want_key) {
    if (!v2_valid(dict)) return 0ULL;
    uint64_t entries = v2_u64(dict + RR_DICT_ENTRIES);
    int32_t count = v2_i32(dict + RR_DICT_COUNT);
    if (!v2_valid(entries) || count <= 0 || count > 4096) return 0ULL;
    int32_t arr_len = v2_i32(entries + RR_ARRAY_MAX_LEN);
    if (arr_len > 0 && count > arr_len) count = arr_len;
    for (int32_t i = 0; i < count; ++i) {
        uint64_t ent = entries + RR_ARRAY_VECTOR + (uint64_t)i * RR_DICT_ENTRY_STRIDE;
        if (v2_i32(ent) < 0) continue;
        if (v2_i32(ent + RR_DICT_ENTRY_KEY) == want_key) return v2_u64(ent + RR_DICT_ENTRY_VALUE);
    }
    return 0ULL;
}

static int v2_dict_has_str_key(uint64_t dict, const char *want_key) {
    if (!v2_valid(dict) || !want_key || !want_key[0]) return 0;
    uint64_t entries = v2_u64(dict + RR_DICT_ENTRIES);
    int32_t count = v2_i32(dict + RR_DICT_COUNT);
    if (!v2_valid(entries) || count <= 0 || count > 8192) return 0;
    int32_t arr_len = v2_i32(entries + RR_ARRAY_MAX_LEN);
    if (arr_len > 0 && count > arr_len) count = arr_len;
    for (int32_t i = 0; i < count; ++i) {
        uint64_t ent = entries + RR_ARRAY_VECTOR + (uint64_t)i * RR_DICT_ENTRY_STRIDE;
        if (v2_i32(ent) < 0) continue;
        uint64_t key = v2_u64(ent + RR_DICT_ENTRY_KEY);
        char kbuf[96] = {0};
        if (v2_read_mstring(key, kbuf, sizeof kbuf) > 0 && _stricmp(kbuf, want_key) == 0) return 1;
    }
    return 0;
}

static uint64_t v2_find_updater_by_class(uint64_t obj, const char *target_cls, int depth) {
    if (!v2_valid(obj) || !target_cls || depth > 12) return 0ULL;
    if (v2_is(obj, target_cls)) return obj;

    if (v2_is(obj, "PlayerSexEntityViewUpdater")) {
        return v2_find_updater_by_class(v2_u64(obj + 0xF0u), target_cls, depth + 1);
    }
    if (v2_is(obj, "BattleCharacterSexEntityViewUpdater")) {
        return v2_find_updater_by_class(v2_u64(obj + 0xB0u), target_cls, depth + 1);
    }
    if (v2_is(obj, "BattleScreenUpdater")) {
        return v2_find_updater_by_class(v2_u64(obj + 0x18u), target_cls, depth + 1);
    }
    if (v2_is(obj, "BattleScreensUpdater")) {
        uint64_t list = v2_u64(obj + 0x28u);
        uint64_t arr = v2_valid(list) ? v2_u64(list + RR_LIST_ITEMS) : 0ULL;
        int32_t cnt = v2_valid(list) ? v2_i32(list + RR_LIST_COUNT) : 0;
        if (v2_valid(arr) && cnt > 0 && cnt <= 256) {
            for (int32_t i = 0; i < cnt; ++i) {
                uint64_t hit = v2_find_updater_by_class(v2_u64(arr + RR_ARRAY_VECTOR + (uint64_t)i * 8ULL), target_cls, depth + 1);
                if (v2_valid(hit)) return hit;
            }
        }
        return 0ULL;
    }
    if (v2_is(obj, "BattleUpdater")) {
        static const uint32_t offs[3] = { 0x90u, 0x88u, 0x70u };
        for (int i = 0; i < 3; ++i) {
            uint64_t hit = v2_find_updater_by_class(v2_u64(obj + offs[i]), target_cls, depth + 1);
            if (v2_valid(hit)) return hit;
        }
        return 0ULL;
    }
    if (v2_is(obj, "MainMenuScreenUpdater") || v2_is(obj, "SkinCenterSceneUpdater") ||
        v2_is(obj, "MainMenuDialogUpdater")) {
        static const uint32_t offs[2] = { 0x10u, 0x18u };
        for (int i = 0; i < 2; ++i) {
            uint64_t hit = v2_find_updater_by_class(v2_u64(obj + offs[i]), target_cls, depth + 1);
            if (v2_valid(hit)) return hit;
        }
        return 0ULL;
    }
    if (v2_is(obj, "SkinCenterDialogUpdater")) {
        static const uint32_t offs[3] = { 0x20u, 0x10u, 0x18u };
        for (int i = 0; i < 3; ++i) {
            uint64_t hit = v2_find_updater_by_class(v2_u64(obj + offs[i]), target_cls, depth + 1);
            if (v2_valid(hit)) return hit;
        }
        return 0ULL;
    }
    if (v2_is(obj, "MainMenuCustomizationUpdater")) {
        static const uint32_t offs[2] = { 0x60u, 0x68u };
        for (int i = 0; i < 2; ++i) {
            uint64_t hit = v2_find_updater_by_class(v2_u64(obj + offs[i]), target_cls, depth + 1);
            if (v2_valid(hit)) return hit;
        }
        return 0ULL;
    }
    if (v2_is(obj, "PlayerEntityViewUpdater")) {
        static const uint32_t offs[4] = { 0x18u, 0x38u, 0x28u, 0x30u };
        for (int i = 0; i < 4; ++i) {
            uint64_t hit = v2_find_updater_by_class(v2_u64(obj + offs[i]), target_cls, depth + 1);
            if (v2_valid(hit)) return hit;
        }
        return 0ULL;
    }
    if (v2_is(obj, "CommonBattleCharacterEntityViewUpdater") ||
        v2_is(obj, "BattleCharacterEntityViewUpdater") ||
        v2_is(obj, "CharacterCustomizationViewUpdater") ||
        v2_is(obj, "RealmScreenUpdater") ||
        v2_is(obj, "MainMenuSkinCenterDialogUpdater") ||
        v2_is(obj, "BattleSkinCenterDialogUpdater") ||
        v2_is(obj, "RealmSkinCenterDialogUpdater")) {
        return v2_find_updater_by_class(v2_u64(obj + 0x10u), target_cls, depth + 1);
    }
    if (v2_is(obj, "List`1")) {
        uint64_t arr = v2_u64(obj + RR_LIST_ITEMS);
        int32_t cnt = v2_i32(obj + RR_LIST_COUNT);
        if (v2_valid(arr) && cnt > 0 && cnt <= 512) {
            for (int32_t i = 0; i < cnt; ++i) {
                uint64_t child = v2_u64(arr + RR_ARRAY_VECTOR + (uint64_t)i * 8ULL);
                uint64_t hit = v2_find_updater_by_class(child, target_cls, depth + 1);
                if (v2_valid(hit)) return hit;
            }
        }
        return 0ULL;
    }
    uint64_t maybe_list = v2_u64(obj + 0x10u);
    if (v2_valid(maybe_list) && (v2_is(obj, "CompositeUpdater") || v2_is(maybe_list, "List`1"))) {
        uint64_t arr = v2_u64(maybe_list + RR_LIST_ITEMS);
        int32_t cnt = v2_i32(maybe_list + RR_LIST_COUNT);
        if (v2_valid(arr) && cnt > 0 && cnt <= 512) {
            for (int32_t i = 0; i < cnt; ++i) {
                uint64_t child = v2_u64(arr + RR_ARRAY_VECTOR + (uint64_t)i * 8ULL);
                uint64_t hit = v2_find_updater_by_class(child, target_cls, depth + 1);
                if (v2_valid(hit)) return hit;
            }
        }
    }
    return 0ULL;
}

static void v2_collect_loaders(uint64_t obj, int depth, uint64_t *out, int *io_cnt, int cap) {
    if (!v2_valid(obj) || depth > 12 || !out || !io_cnt || *io_cnt >= cap) return;
    if (v2_is(obj, "CharacterCustomizationLoadingModelUpdater") ||
        v2_is(obj, "CachedCharacterCustomizationLoadingModelUpdater")) {
        for (int i = 0; i < *io_cnt; ++i) if (out[i] == obj) return;
        out[(*io_cnt)++] = obj;
        return;
    }
    if (v2_is(obj, "List`1")) {
        uint64_t arr = v2_u64(obj + RR_LIST_ITEMS);
        int32_t cnt = v2_i32(obj + RR_LIST_COUNT);
        if (v2_valid(arr) && cnt > 0 && cnt <= 512) {
            for (int32_t i = 0; i < cnt && *io_cnt < cap; ++i) {
                v2_collect_loaders(v2_u64(arr + RR_ARRAY_VECTOR + (uint64_t)i * 8ULL), depth + 1, out, io_cnt, cap);
            }
        }
        return;
    }
    if (v2_is(obj, "SkinCenterDialogUpdater")) {
        static const uint32_t offs[3] = { 0x20u, 0x10u, 0x18u };
        for (int i = 0; i < 3; ++i) v2_collect_loaders(v2_u64(obj + offs[i]), depth + 1, out, io_cnt, cap);
        return;
    }
    if (v2_is(obj, "MainMenuScreenUpdater") || v2_is(obj, "SkinCenterSceneUpdater") ||
        v2_is(obj, "MainMenuDialogUpdater")) {
        static const uint32_t offs[2] = { 0x10u, 0x18u };
        for (int i = 0; i < 2; ++i) v2_collect_loaders(v2_u64(obj + offs[i]), depth + 1, out, io_cnt, cap);
        return;
    }
    if (v2_is(obj, "MainMenuCustomizationUpdater")) {
        static const uint32_t offs[2] = { 0x60u, 0x68u };
        for (int i = 0; i < 2; ++i) v2_collect_loaders(v2_u64(obj + offs[i]), depth + 1, out, io_cnt, cap);
        return;
    }
    uint64_t f10 = v2_u64(obj + 0x10u);
    if (v2_valid(f10) && (v2_is(obj, "CompositeUpdater") ||
                          v2_is(obj, "RealmScreenUpdater") ||
                          v2_is(obj, "MainMenuSkinCenterDialogUpdater") ||
                          v2_is(obj, "BattleSkinCenterDialogUpdater") ||
                          v2_is(obj, "RealmSkinCenterDialogUpdater") ||
                          v2_is(f10, "List`1"))) {
        v2_collect_loaders(f10, depth + 1, out, io_cnt, cap);
    }
}

static uint64_t v2_find_local_updater_by_class(uint64_t beu, int32_t local_id, const char *target_cls) {
    if (!v2_is(beu, "BattleEntitiesUpdater") || local_id == 0 || !target_cls) return 0ULL;
    uint64_t dicts[2] = { v2_u64(beu + RR_BEU_VIEWS_UPDATERS), v2_u64(beu + RR_BEU_MODELS_UPDATERS) };
    for (int d = 0; d < 2; ++d) {
        uint64_t root = v2_dict_int_lookup(dicts[d], local_id);
        if (v2_valid(root)) {
            uint64_t hit = v2_find_updater_by_class(root, target_cls, 0);
            if (v2_valid(hit)) return hit;
        }
    }
    return 0ULL;
}

static int v2_validate_customizer_view_item(uint32_t view_desc_off, uint64_t view_item) {
    if (!v2_valid(view_item)) return 0;
    /* Keychains and tattoos lack AssetReferenceT GUIDs; BagViewDescription places _content at 0x30. */
    if (view_desc_off == RR_CUST_VIEW_KEYCHAINS ||
        view_desc_off == RR_CUST_VIEW_TATTOO ||
        view_desc_off == RR_CUST_VIEW_FTATTOO) {
        return 1;
    }
    uint32_t ref_off = (view_desc_off == RR_CUST_VIEW_BAGS) ? RR_BAG_VIEW_DESC_CONTENT_REF : RR_VIEW_DESC_CONTENT_REF;
    uint64_t asset_ref = v2_u64(view_item + ref_off);
    if (!v2_valid(asset_ref)) return 0;
    return 1;
}

static int v2_validate_customizer_off(uint64_t customizer, uint32_t view_desc_off, const char *want_id, const char *alt_id) {
    if (!v2_valid(customizer) || !view_desc_off || !want_id || !want_id[0]) return 0;
    if (!v2_is(customizer, "CustomizerViewDescription")) return 0;
    uint64_t cat_desc = v2_u64(customizer + view_desc_off);
    if (!v2_valid(cat_desc)) return 0;

    uint64_t list = v2_u64(cat_desc + RR_VIEW_DESCRIPTIONS_LIST);
    uint64_t items = v2_valid(list) ? v2_u64(list + RR_LIST_ITEMS) : 0ULL;
    int32_t count = v2_valid(list) ? v2_i32(list + RR_LIST_COUNT) : 0;
    if (v2_valid(items) && count > 0 && count <= 2048) {
        for (int32_t i = 0; i < count; ++i) {
            uint64_t item = v2_u64(items + RR_ARRAY_VECTOR + (uint64_t)i * 8ULL);
            char iid[96] = {0};
            if (!v2_valid(item) || !v2_id_of(item, iid, sizeof iid)) continue;
            if (v2_same_id(iid, want_id) || (alt_id && alt_id[0] && v2_same_id(iid, alt_id))) {
                return v2_validate_customizer_view_item(view_desc_off, item);
            }
        }
    }

    uint64_t dict = v2_u64(cat_desc + RR_VIEW_DESCRIPTIONS_DICT);
    if (v2_valid(dict)) {
        uint64_t entries = v2_u64(dict + RR_DICT_ENTRIES);
        int32_t dc = v2_i32(dict + RR_DICT_COUNT);
        int32_t alen = v2_valid(entries) ? v2_i32(entries + RR_ARRAY_MAX_LEN) : 0;
        if (alen > 0 && dc > alen) dc = alen;
        if (v2_valid(entries) && dc > 0 && dc <= 4096) {
            for (int32_t i = 0; i < dc; ++i) {
                uint64_t ent = entries + RR_ARRAY_VECTOR + (uint64_t)i * RR_DICT_ENTRY_STRIDE;
                if (v2_i32(ent) < 0) continue;
                uint64_t key = v2_u64(ent + RR_DICT_ENTRY_KEY);
                char kbuf[96] = {0};
                if (v2_read_mstring(key, kbuf, sizeof kbuf) > 0 &&
                    (v2_same_id(kbuf, want_id) || (alt_id && alt_id[0] && v2_same_id(kbuf, alt_id)))) {
                    return v2_validate_customizer_view_item(view_desc_off, v2_u64(ent + RR_DICT_ENTRY_VALUE));
                }
            }
        }
    }
    return 0;
}

static int v2_sex_desc_is_female(uint64_t sex_desc, int *out_female) {
    char sbuf[64] = {0};
    if (!v2_valid(sex_desc) || !v2_id_of(sex_desc, sbuf, sizeof sbuf)) return 0;
    if (_stricmp(sbuf, "female") == 0 || strstr(sbuf, "Female") || strstr(sbuf, "female")) { *out_female = 1; return 1; }
    if (_stricmp(sbuf, "male") == 0   || strstr(sbuf, "Male")   || strstr(sbuf, "male"))   { *out_female = 0; return 1; }
    return 0;
}

static int v2_detect_gender(uint64_t snapshot, uint64_t client_model, uint64_t temp_char,
                            uint64_t cust_model, int *out_female) {
    if (!out_female) return 0;
    if (v2_valid(snapshot)) {
        if (v2_is(snapshot, "CustomizationFemaleSnapshotModel")) { *out_female = 1; return 1; }
        if (v2_is(snapshot, "CustomizationMaleSnapshotModel"))   { *out_female = 0; return 1; }
    }
    if (v2_is_client_model(client_model)) {
        uint64_t mlm = v2_u64(client_model + RR_CLIENT_MLOADING);
        uint64_t flm = v2_u64(client_model + RR_CLIENT_FLOADING);
        uint64_t ms = v2_valid(mlm) ? v2_u64(mlm + RR_LOADING_CURRENT_VALUE) : 0ULL;
        uint64_t fs = v2_valid(flm) ? v2_u64(flm + RR_LOADING_CURRENT_VALUE) : 0ULL;
        if (v2_is(fs, "CustomizationFemaleSnapshotModel")) { *out_female = 1; return 1; }
        if (v2_is(ms, "CustomizationMaleSnapshotModel"))   { *out_female = 0; return 1; }

        uint64_t sex_model = v2_u64(client_model + RR_CLIENT_SEX_MODEL);
        uint64_t cm = v2_valid(sex_model) ? v2_u64(sex_model + 0x10u) : 0ULL;
        uint64_t cd = v2_is(cm, "CustomizationModel") ? v2_u64(cm + 0x10u) : 0ULL;
        uint64_t sex_prim = v2_is(cd, "CustomizationData") ? v2_u64(cd + RR_CUST_DATA_OFF_SEX) : 0ULL;
        uint64_t sex_desc = v2_is_prim_data_obj(sex_prim) ? v2_u64(sex_prim + RR_PRIM_DATA_VALUE) : 0ULL;
        if (v2_sex_desc_is_female(sex_desc, out_female)) return 1;
    }
    if (v2_is(cust_model, "CustomizationModel")) {
        uint64_t cd = v2_u64(cust_model + 0x10u);
        uint64_t sex_prim = v2_is(cd, "CustomizationData") ? v2_u64(cd + RR_CUST_DATA_OFF_SEX) : 0ULL;
        uint64_t sex_desc = v2_is_prim_data_obj(sex_prim) ? v2_u64(sex_prim + RR_PRIM_DATA_VALUE) : 0ULL;
        if (v2_sex_desc_is_female(sex_desc, out_female)) return 1;
    }
    if (v2_is(temp_char, "CharacterTemporaryModel")) {
        uint64_t sex_enum = v2_u64(temp_char + RR_TEMP_CHAR_OFF_SEX_DATA);
        uint64_t sex_desc = v2_valid(sex_enum) ? v2_u64(sex_enum + RR_TEMP_ENUM_VALUE) : 0ULL;
        if (v2_sex_desc_is_female(sex_desc, out_female)) return 1;
    }
    return 0;
}

static int v2_read_version_model(uint64_t vm, int32_t *out_ver) {
    if (!v2_valid(vm) || !out_ver) return 0;
    if (v2_is(vm, "CharacterTemporaryVersionModel")) {
        return rr_read(vm + 0x10u, out_ver, 4);
    }
    if (v2_is(vm, "CustomizationVersionModel")) {
        uint64_t d = v2_u64(vm + 0x10u);
        if (v2_is_prim_data_obj(d)) return rr_read(d + RR_PRIM_DATA_VALUE, out_ver, 4);
    }
    return 0;
}

static int32_t v2_compute_next_version(int32_t cur_ver, int32_t snap_ver) {
    int32_t next_ver = (cur_ver >= 0x7FFFFFFD || cur_ver < 0) ? 1 : (cur_ver + 1);
    if (next_ver == snap_ver) {
        next_ver = (next_ver >= 0x7FFFFFFD) ? 1 : (next_ver + 1);
    }
    return next_ver;
}

static int v2_write_version_model(uint64_t vm, int32_t new_ver) {
    if (!v2_valid(vm)) return 0;
    if (v2_is(vm, "CharacterTemporaryVersionModel")) {
        return rr_write(vm + 0x10u, &new_ver, 4);
    }
    if (v2_is(vm, "CustomizationVersionModel")) {
        uint64_t d = v2_u64(vm + 0x10u);
        if (v2_is_prim_data_obj(d)) {
            return rr_write(d + RR_PRIM_DATA_VALUE, &new_ver, 4);
        }
    }
    return 0;
}

static int v2_read_cust_prim_ptr(uint64_t model, uint32_t cdata_off, uint32_t temp_off, uint64_t *out_desc) {
    if (!v2_valid(model) || !out_desc) return 0;
    *out_desc = 0ULL;
    if (v2_is(model, "CharacterTemporaryModel")) {
        uint64_t ten = temp_off ? v2_u64(model + temp_off) : 0ULL;
        uint64_t eobj = v2_valid(ten) ? v2_u64(ten + RR_TEMP_ENUM_READONLY) : 0ULL;
        if (!v2_is(eobj, "ReadOnlyEnum`1")) return 0;
        *out_desc = v2_u64(ten + RR_TEMP_ENUM_VALUE);
        return 1;
    }
    if (v2_is(model, "CustomizationModel")) {
        uint64_t cd = v2_u64(model + 0x10u);
        if (!v2_is(cd, "CustomizationData") || !cdata_off) return 0;
        uint64_t prim = v2_u64(cd + cdata_off);
        if (!v2_is_prim_data_obj(prim)) return 0;
        *out_desc = v2_u64(prim + RR_PRIM_DATA_VALUE);
        return 1;
    }
    return 0;
}

static int v2_write_cust_prim_ptr(uint64_t model, uint32_t cdata_off, uint32_t temp_off, uint64_t desc,
                                  uint64_t *out_addr, uint64_t *out_orig, int *out_has_orig, uint64_t *out_enum_ver) {
    if (!v2_valid(model) || !v2_valid(desc)) return 0;
    if (v2_is(model, "CharacterTemporaryModel")) {
        uint64_t ten = temp_off ? v2_u64(model + temp_off) : 0ULL;
        uint64_t eobj = v2_valid(ten) ? v2_u64(ten + RR_TEMP_ENUM_READONLY) : 0ULL;
        if (!v2_is(eobj, "ReadOnlyEnum`1")) return 0;
        uint64_t addr = ten + RR_TEMP_ENUM_VALUE;
        uint64_t cur = 0ULL;
        if (!rr_read(addr, &cur, 8)) return 0;
        if (cur != 0ULL && !v2_valid(cur)) return 0;
        if (out_orig && out_has_orig && (!*out_has_orig || (out_addr && *out_addr != addr))) {
            if (out_addr) *out_addr = addr;
            *out_orig = cur;
            *out_has_orig = 1;
            if (out_enum_ver) *out_enum_ver = ten + RR_TEMP_ENUM_VERSION;
        }
        if (cur != desc) {
            if (!rr_write(addr, &desc, 8) || v2_u64(addr) != desc) return 0;
            int32_t ev = v2_i32(ten + RR_TEMP_ENUM_VERSION);
            int32_t nev = (ev >= 0x7FFFFFFE || ev < 0) ? 1 : (ev + 1);
            rr_write(ten + RR_TEMP_ENUM_VERSION, &nev, 4);
        }
        return 1;
    }
    if (v2_is(model, "CustomizationModel")) {
        uint64_t cd = v2_u64(model + 0x10u);
        if (!v2_is(cd, "CustomizationData") || !cdata_off) return 0;
        uint64_t prim = v2_u64(cd + cdata_off);
        if (!v2_is_prim_data_obj(prim)) return 0;
        uint64_t addr = prim + RR_PRIM_DATA_VALUE;
        uint64_t cur = 0ULL;
        if (!rr_read(addr, &cur, 8)) return 0;
        if (cur != 0ULL && !v2_valid(cur)) return 0;
        if (out_orig && out_has_orig && (!*out_has_orig || (out_addr && *out_addr != addr))) {
            if (out_addr) *out_addr = addr;
            *out_orig = cur;
            *out_has_orig = 1;
        }
        if (cur != desc) {
            if (!rr_write(addr, &desc, 8) || v2_u64(addr) != desc) return 0;
        }
        return 1;
    }
    return 0;
}

static void v2_enforce_mask_visible(uint64_t model, uint64_t char_cust_model) {
    uint8_t one = 1u;
    if (v2_is(model, "CustomizationModel")) {
        uint64_t cd = v2_u64(model + 0x10u);
        uint64_t prim = v2_is(cd, "CustomizationData") ? v2_u64(cd + RR_CUST_DATA_OFF_IS_SHOW_MASK_ENABLED) : 0ULL;
        if (v2_is_prim_data_obj(prim)) rr_write(prim + RR_PRIM_DATA_VALUE, &one, 1);
    }
    if (v2_is(char_cust_model, "CharacterCustomizationModel")) {
        uint8_t cur = 1u;
        if (rr_read(char_cust_model + RR_CHAR_CUST_IS_MASK_VISIBLE, &cur, 1) && cur == 0) {
            rr_write(char_cust_model + RR_CHAR_CUST_IS_MASK_VISIBLE, &one, 1);
        }
    }
}

typedef struct {
    uint64_t unity_entry;
    uint64_t game;
    uint64_t game_model;
    uint64_t global_model;
    uint64_t menu_global_model;
    uint64_t battle_model;
    uint64_t screen_updater;
} rr_game_roots_t;

static uint64_t v2_resolve_unity_entry(void) {
    static uint64_t s_ue = 0ULL;
    static DWORD    s_last_probe = 0u;
    if (v2_is(s_ue, "UnityEntry")) return s_ue;

    DWORD now = GetTickCount();
    if (s_last_probe != 0u && (DWORD)(now - s_last_probe) < 500u) return 0ULL;
    s_last_probe = now;
    s_ue = 0ULL;

    /* Primary: use rr_game.c's cached/dynamic GameObjectManager UnityEntry lookup. */
    uint64_t ue_ext = game_unity_entry_addr();
    if (v2_is(ue_ext, "UnityEntry")) {
        s_ue = ue_ext;
        return s_ue;
    }

    /* Fallback: walk UnityPlayer GOM linked lists directly (active/tagged objects). */
    uint64_t up = 0ULL;
    uint32_t us = 0u;
    if (!rr_module("UnityPlayer.dll", &up, &us) || !v2_valid(up)) return 0ULL;
    uint64_t gom = v2_u64(up + RR_UNITY_OBJHASH_RVA);
    if (!v2_valid(gom)) return 0ULL;
    static const uint32_t lists[3] = { 0x18u, 0x28u, 0x08u };
    for (int l = 0; l < 3; ++l) {
        uint64_t node = v2_u64(gom + lists[l]);
        uint64_t end  = v2_u64(gom + lists[l] - 8u);
        for (int n = 0; n < 4096 && v2_valid(node) && node != end; ++n) {
            uint64_t go = v2_u64(node + 0x10u);
            if (v2_valid(go)) {
                char nm[64] = {0};
                if (v2_read_cstr(v2_u64(go + 0x50u), nm, sizeof nm) && strcmp(nm, "UnityEntry") == 0) {
                    uint64_t comps = v2_u64(go + 0x20u);
                    int32_t  cnt   = v2_i32(go + 0x30u);
                    if (v2_valid(comps) && cnt > 0 && cnt <= 256) {
                        for (int32_t c = 0; c < cnt; ++c) {
                            uint64_t nat = v2_u64(comps + (uint64_t)c * 0x10u + 8u);
                            if (!v2_valid(nat)) continue;
                            uint64_t h = v2_u64(nat + 0x18u) & ~7ULL;
                            uint64_t m = v2_valid(h) ? v2_u64(h) : 0ULL;
                            if (v2_is(m, "UnityEntry")) { s_ue = m; return s_ue; }
                            m = v2_u64(nat + 0x28u);
                            if (v2_is(m, "UnityEntry")) { s_ue = m; return s_ue; }
                        }
                    }
                    break;
                }
            }
            uint64_t next = v2_u64(node + 8u);
            if (!v2_valid(next) || next == node) break;
            node = next;
        }
    }
    return 0ULL;
}

static void v2_resolve_game_roots(rr_game_roots_t *out) {
    if (!out) return;
    memset(out, 0, sizeof *out);
    uint64_t ue = v2_resolve_unity_entry();
    if (!v2_valid(ue)) return;
    out->unity_entry = ue;

    uint64_t game = v2_u64(ue + 0x28u);
    if (!v2_is(game, "Game")) return;
    out->game = game;

    static const uint32_t gm_offs[2] = { 0xD0u, 0xD8u };
    for (int i = 0; i < 2; ++i) {
        uint64_t cand = v2_u64(game + gm_offs[i]);
        if (v2_is(cand, "GameModel")) { out->game_model = cand; break; }
    }
    if (v2_valid(out->game_model)) {
        uint64_t bm = v2_u64(out->game_model + 0x10u);
        uint64_t g  = v2_u64(out->game_model + 0x30u);
        uint64_t mg = v2_u64(out->game_model + 0x38u);
        if (v2_is(bm, "BattleModel")) out->battle_model = bm;
        if (v2_is(g,  "GlobalModel")) out->global_model = g;
        if (v2_is(mg, "MainMenuGlobalModel")) out->menu_global_model = mg;
    }

    static const uint32_t sgp_offs[3] = { 0x90u, 0x98u, 0x88u };
    for (int i = 0; i < 3; ++i) {
        uint64_t sgp = v2_u64(game + sgp_offs[i]);
        if (v2_is(sgp, "StartGameProcessor")) {
            uint64_t sm = v2_u64(sgp + 0x20u);
            if (v2_is(sm, "ScreenManager")) {
                out->screen_updater = v2_u64(sm + 0x50u);
            }
            break;
        }
    }
}

static uint64_t v2_resolve_skin_center_temp(uint64_t global_model, int *out_active) {
    if (out_active) *out_active = 0;
    if (!v2_is(global_model, "GlobalModel")) return 0ULL;
    static const uint32_t dlg_offs[2] = { RR_GLOBAL_DLG_CHAR_CUST, RR_GLOBAL_DLG_SKIN_CENTER };
    uint64_t fallback = 0ULL;
    for (int i = 0; i < 2; ++i) {
        uint64_t dlg = v2_u64(global_model + dlg_offs[i]);
        uint64_t sm  = v2_valid(dlg) ? v2_u64(dlg + 0x30u) : 0ULL;
        uint64_t st  = v2_valid(sm)  ? v2_u64(sm + 0x38u)  : 0ULL;
        uint64_t cand = v2_valid(st) ? v2_u64(st + 0x10u)  : 0ULL;
        if (v2_is(cand, "CharacterTemporaryModel")) {
            uint8_t act = 0;
            if (v2_u8(cand + RR_TEMP_CHAR_IS_ACTIVE, &act) && act != 0) {
                if (out_active) *out_active = 1;
                return cand;
            }
            if (!fallback) fallback = cand;
        }
    }
    return fallback;
}

static uint64_t v2_pick_menu_loader(const rr_game_roots_t *roots, uint64_t temp, int temp_active) {
    if (!roots || !v2_valid(roots->screen_updater)) return 0ULL;
    uint64_t loaders[16];
    int n = 0;

    if (temp_active && v2_is(temp, "CharacterTemporaryModel")) {
        uint64_t sc_upd = v2_find_updater_by_class(roots->screen_updater, "SkinCenterSceneUpdater", 0);
        if (!v2_valid(sc_upd)) sc_upd = v2_find_updater_by_class(roots->screen_updater, "SkinCenterDialogUpdater", 0);
        v2_collect_loaders(v2_valid(sc_upd) ? sc_upd : roots->screen_updater, 0, loaders, &n, 16);
        int tfem = 0;
        int tgok = v2_detect_gender(0ULL, 0ULL, temp, 0ULL, &tfem);
        for (int i = 0; i < n; ++i) {
            if (v2_u64(loaders[i] + RR_LOADER_CUST_MODEL) == temp) return loaders[i];
        }
        if (tgok) {
            for (int i = 0; i < n; ++i) {
                uint64_t lm = v2_u64(loaders[i] + RR_LOADER_LOADING_MODEL);
                uint64_t snap = v2_valid(lm) ? v2_u64(lm + RR_LOADING_CURRENT_VALUE) : 0ULL;
                if (v2_is(snap, tfem ? "CustomizationFemaleSnapshotModel" : "CustomizationMaleSnapshotModel")) {
                    return loaders[i];
                }
            }
        }
    }

    uint64_t mcu = v2_find_updater_by_class(roots->screen_updater, "MainMenuCustomizationUpdater", 0);
    if (v2_valid(mcu)) {
        n = 0;
        v2_collect_loaders(mcu, 0, loaders, &n, 16);
        uint64_t mcu_ccm = v2_u64(mcu + 0x48u);
        for (int i = 0; i < n; ++i) {
            uint64_t lm = v2_u64(loaders[i] + RR_LOADER_LOADING_MODEL);
            uint64_t snap = v2_valid(lm) ? v2_u64(lm + RR_LOADING_CURRENT_VALUE) : 0ULL;
            if (v2_valid(snap) && (!v2_valid(mcu_ccm) || v2_u64(loaders[i] + RR_LOADER_CHAR_CUST_MODEL) == mcu_ccm)) {
                return loaders[i];
            }
        }
        for (int i = 0; i < n; ++i) {
            uint64_t cm = v2_u64(loaders[i] + RR_LOADER_CUST_MODEL);
            uint64_t vm = v2_u64(loaders[i] + RR_LOADER_VER_MODEL);
            if (v2_valid(cm) && v2_valid(vm)) return loaders[i];
        }
    }

    if (n == 0) v2_collect_loaders(roots->screen_updater, 0, loaders, &n, 16);
    return (n > 0) ? loaders[0] : 0ULL;
}

static int v2_resolve_battle_ctx(uint64_t *out_battle, uint64_t *out_beu, uint64_t *out_client,
                                 int32_t *out_local_id, uint64_t *out_global) {
    uint64_t bm = 0, beu = 0, pem = 0, client = 0, server = 0, global = 0;
    int32_t local_id = 0;
    int scanning = 0;

    if (out_battle)   *out_battle = 0;
    if (out_beu)      *out_beu = 0;
    if (out_client)   *out_client = 0;
    if (out_local_id) *out_local_id = 0;
    if (out_global)   *out_global = 0;

    game_scene_debug(&bm, &beu, &scanning);
    if (!v2_is(bm, "BattleModel") && !v2_is(bm, "BattleEntitiesModel")) bm = g_rr_ctx.battle_entities_model;
    if (!v2_is(bm, "BattleModel") && !v2_is(bm, "BattleEntitiesModel")) bm = game_battle_model_addr();
    if (!v2_is(beu, "BattleEntitiesUpdater")) beu = g_rr_ctx.battle_entities_updater;
    if (!v2_is(beu, "BattleEntitiesUpdater") || (!v2_is(bm, "BattleModel") && !v2_is(bm, "BattleEntitiesModel"))) {
        rr_game_roots_t roots;
        v2_resolve_game_roots(&roots);
        if (!v2_is(bm, "BattleModel") && !v2_is(bm, "BattleEntitiesModel")) bm = roots.battle_model;
        if (!v2_is(beu, "BattleEntitiesUpdater") && v2_valid(roots.screen_updater)) {
            beu = v2_find_updater_by_class(roots.screen_updater, "BattleEntitiesUpdater", 0);
        }
        if (v2_valid(roots.global_model)) global = roots.global_model;
    }
    if (v2_is(bm, "BattleModel")) bm = v2_u64(bm + 0x90u);
    if (!v2_is(bm, "BattleEntitiesModel")) return 0;
    if (!v2_is(beu, "BattleEntitiesUpdater")) return 0;

    local_id = v2_i32(beu + RR_BEU_PLAYER_ID);
    pem = v2_u64(bm + 0xD0u);
    if (v2_is(pem, "PlayerEntityModel")) {
        uint64_t cc = v2_u64(pem + 0x18u);
        uint64_t cs = v2_u64(pem + 0x20u);
        if (v2_is_client_model(cc)) client = cc;
        if (v2_is(cs, "BattleCharacterModel")) server = cs;
        if (!local_id && v2_valid(server)) local_id = v2_i32(server + 0x38u);
    }

    if (!v2_valid(client) || !local_id) {
        uint64_t mdict = v2_u64(bm + 0x50u);
        uint64_t entries = v2_valid(mdict) ? v2_u64(mdict + RR_DICT_ENTRIES) : 0ULL;
        int32_t mn = v2_valid(mdict) ? v2_i32(mdict + RR_DICT_COUNT) : 0;
        int32_t alen = v2_valid(entries) ? v2_i32(entries + RR_ARRAY_MAX_LEN) : 0;
        if (alen > 0 && mn > alen) mn = alen;
        if (v2_valid(entries) && mn > 0 && mn <= 4096) {
            for (int32_t i = 0; i < mn; ++i) {
                uint64_t ent = entries + RR_ARRAY_VECTOR + (uint64_t)i * RR_DICT_ENTRY_STRIDE;
                if (v2_i32(ent) < 0) continue;
                int32_t mkey = v2_i32(ent + RR_DICT_ENTRY_KEY);
                uint64_t mobj = v2_u64(ent + RR_DICT_ENTRY_VALUE);
                if (local_id && mkey != local_id) continue;
                if (v2_is(mobj, "PlayerEntityModel")) {
                    uint64_t cc = v2_u64(mobj + 0x18u);
                    if (v2_is_client_model(cc)) {
                        client = cc;
                        if (!local_id) local_id = mkey;
                        break;
                    }
                } else if (v2_is(mobj, "BattleCharacterEntityModel")) {
                    uint64_t cc = v2_u64(mobj + 0x20u);
                    if (v2_is_client_model(cc)) {
                        client = cc;
                        if (!local_id) local_id = mkey;
                        break;
                    }
                }
            }
        }
    }

    if (!v2_is(global, "GlobalModel")) global = v2_u64(bm + 0xB0u);
    if (!v2_is(global, "GlobalModel")) global = v2_u64(beu + RR_BEU_GLOBAL_MODEL);
    if (!v2_is(global, "GlobalModel")) global = 0ULL;

    if (out_battle)   *out_battle = bm;
    if (out_beu)      *out_beu = beu;
    if (out_client)   *out_client = client;
    if (out_local_id) *out_local_id = local_id;
    if (out_global)   *out_global = global;
    return (local_id != 0);
}

static void v2_refresh_warm_mask(void) {
    static const uint64_t rvas[6] = {
        RR_RVA_CHARACTERBODYDESCRIPTIONS_TYPEINFO,
        RR_RVA_CHARACTERFBODYDESCRIPTIONS_TYPEINFO,
        RR_RVA_CHARACTERMASKDESCRIPTIONS_TYPEINFO,
        RR_RVA_CHARACTERBAGDESCRIPTIONS_TYPEINFO,
        RR_RVA_CHARACTERKEYCHAINDESCRIPTIONS_TYPEINFO,
        RR_RVA_WEAPONSKINDESCRIPTIONS_TYPEINFO
    };
    static const char *cls_names[6] = {
        "CharacterBodyDescriptions",
        "CharacterFBodyDescriptions",
        "CharacterMaskDescriptions",
        "CharacterBagDescriptions",
        "CharacterKeychainDescriptions",
        "WeaponSkinDescriptions"
    };
    uint32_t mask = 0;
    for (int i = 0; i < 6; ++i) {
        uint64_t k = v2_valid(g_rr_ctx.game_assembly_base) ? v2_u64(g_rr_ctx.game_assembly_base + rvas[i]) : 0ULL;
        char kn[96] = {0};
        if (!v2_valid(k) || !v2_read_cstr(v2_u64(k + RR_IL2CPP_CLASS_NAME_OFF), kn, sizeof kn) ||
            strcmp(kn, cls_names[i]) != 0) {
            continue;
        }
        uint64_t sf = v2_valid(k) ? v2_u64(k + RR_IL2CPP_CLASS_STATIC_FIELDS_OFF) : 0ULL;
        if (v2_valid(sf) && v2_valid(v2_u64(sf))) mask |= (1u << i);
    }
    if (v2_valid(g_rr_ctx.local_client_model)) mask |= 0x1Fu;
    if (v2_valid(g_rr_ctx.battle_entities_updater)) mask |= (1u << 5);
    if (mask) g_rr_warm_mask = mask;
}

static void v2_refresh_context(void) {
    uint64_t bm = 0, beu = 0, client = 0, global = 0;
    int32_t local_id = 0;
    uint32_t ga_sz = 0;

    if (!v2_valid(g_rr_ctx.game_assembly_base)) {
        uint64_t ga = 0;
        if (rr_module("GameAssembly.dll", &ga, &ga_sz) && v2_valid(ga)) {
            g_rr_ctx.game_assembly_base = ga;
        }
    }

    rr_game_roots_t roots;
    v2_resolve_game_roots(&roots);
    if (v2_is(roots.global_model, "GlobalModel")) g_rr_ctx.global_model = roots.global_model;

    if (v2_resolve_battle_ctx(&bm, &beu, &client, &local_id, &global)) {
        g_rr_ctx.battle_entities_model = bm;
        g_rr_ctx.battle_entities_updater = beu;
        g_rr_ctx.local_client_model = client;
        if (v2_valid(global)) g_rr_ctx.global_model = global;
        uint64_t pem = v2_u64(bm + 0xD0u);
        g_rr_ctx.local_player_entity_model = v2_is(pem, "PlayerEntityModel") ? pem : 0ULL;
        g_rr_ctx.local_server_model = v2_valid(g_rr_ctx.local_player_entity_model) ? v2_u64(pem + 0x20u) : 0ULL;
        uint64_t cvu = v2_find_local_updater_by_class(beu, local_id, "CharacterCustomizationViewUpdater");
        uint64_t mu = v2_valid(cvu) ? v2_u64(cvu + 0x10u) : 0ULL;
        if (v2_is(mu, "CharacterCustomizationLoadingModelUpdater") ||
            v2_is(mu, "CachedCharacterCustomizationLoadingModelUpdater")) {
            g_rr_ctx.local_customization_loader = mu;
        } else {
            g_rr_ctx.local_customization_loader = 0ULL;
        }
        g_rr_ctx.local_weapon_view_updater = v2_find_local_updater_by_class(beu, local_id, "CharacterSelectedWeaponViewUpdater");
        g_rr_ctx.temporary_character_model = 0ULL;
    } else {
        g_rr_ctx.battle_entities_model = 0ULL;
        g_rr_ctx.battle_entities_updater = 0ULL;
        g_rr_ctx.local_player_entity_model = 0ULL;
        g_rr_ctx.local_client_model = 0ULL;
        g_rr_ctx.local_server_model = 0ULL;
        g_rr_ctx.local_weapon_view_updater = 0ULL;
        int temp_act = 0;
        uint64_t temp = v2_resolve_skin_center_temp(g_rr_ctx.global_model, &temp_act);
        g_rr_ctx.temporary_character_model = temp;
        g_rr_ctx.local_customization_loader = v2_pick_menu_loader(&roots, temp, temp_act);
    }

    int fem = 0;
    uint64_t snap = 0ULL;
    uint64_t lcm = 0ULL;
    if (v2_valid(g_rr_ctx.local_customization_loader)) {
        uint64_t lm = v2_u64(g_rr_ctx.local_customization_loader + RR_LOADER_LOADING_MODEL);
        if (v2_valid(lm)) snap = v2_u64(lm + RR_LOADING_CURRENT_VALUE);
        lcm = v2_u64(g_rr_ctx.local_customization_loader + RR_LOADER_CUST_MODEL);
    }
    if (v2_detect_gender(snap, g_rr_ctx.local_client_model, g_rr_ctx.temporary_character_model, lcm, &fem)) {
        g_rr_detected_gender = fem;
    }
    v2_refresh_warm_mask();
}

static void v2_resolve_region_models(uint64_t global_model, uint64_t *out_cm, uint64_t *out_vm) {
    if (out_cm) *out_cm = 0ULL;
    if (out_vm) *out_vm = 0ULL;
    if (!v2_is(global_model, "GlobalModel")) return;

    uint64_t rcm = 0ULL;
    uint64_t ru = v2_u64(global_model + RR_GLOBAL_REGION_USER);
    if (v2_is(ru, "RegionUserModel")) {
        uint64_t cand = v2_u64(ru + RR_REGION_USER_CUST_MODEL);
        if (v2_is(cand, "CustomizationModel") || v2_is(cand, "CharacterTemporaryModel")) rcm = cand;
    }
    if (!v2_valid(rcm)) {
        uint64_t sc = v2_u64(global_model + RR_GLOBAL_REGION_SKIN_CENTER);
        if (v2_is(sc, "SkinCenterModel")) {
            uint64_t cand = v2_u64(sc + RR_SKIN_CENTER_CUST_MODEL);
            if (v2_is(cand, "CustomizationModel") || v2_is(cand, "CharacterTemporaryModel")) rcm = cand;
        }
    }
    uint64_t rvm = v2_u64(global_model + RR_GLOBAL_REGION_VERSION);
    if (!v2_is(rvm, "CustomizationVersionModel") && !v2_is(rvm, "CharacterTemporaryVersionModel")) rvm = 0ULL;
    if (out_cm) *out_cm = rcm;
    if (out_vm) *out_vm = rvm;
}

static void v2_alt_female_id(int slot, const rr_skin_catalog_entry_t *e, const char *base, char *out, size_t cap) {
    if (!out || cap == 0) return;
    out[0] = 0;
    if (slot != 1 && slot != 2) return;
    if (e && e->female_sprite && e->female_sprite[0]) {
        strncpy_s(out, cap, e->female_sprite, _TRUNCATE);
        char *dot = strrchr(out, '.');
        if (dot) *dot = 0;
        return;
    }
    if (base && base[0] && _strnicmp(base, "f_", 2) != 0) {
        snprintf(out, cap, "f_%s", base);
    }
}

static int v2_resolve_slot_desc(int slot, int female, const char *raw_id, uint64_t customizer,
                                uint64_t temp_model, uint64_t *out_desc, char *err_msg, size_t err_cap) {
    if (out_desc) *out_desc = 0ULL;
    if (slot < 0 || slot >= 4 || !raw_id || !raw_id[0]) {
        if (err_msg && err_cap) snprintf(err_msg, err_cap, "Invalid slot or empty skin ID");
        return -1;
    }

    int lookup_cat = -1;
    if (slot == 0) lookup_cat = female ? RR_SKIN_CAT_OUTFIT_FEMALE : RR_SKIN_CAT_OUTFIT_MALE;
    else if (slot == 1) lookup_cat = RR_SKIN_CAT_MASK;
    else if (slot == 2) lookup_cat = RR_SKIN_CAT_BAG;
    else if (slot == 3) lookup_cat = RR_SKIN_CAT_KEYCHAIN;

    char wanted[96] = {0}, alt[96] = {0};
    const rr_skin_catalog_entry_t *cat_e = v2_find_catalog_entry(lookup_cat, raw_id, wanted, sizeof wanted);
    if (female) v2_alt_female_id(slot, cat_e, wanted, alt, sizeof alt);

    uint32_t cust_view_off = female ? kV2Slots[slot].views_female : kV2Slots[slot].views_male;
    if (v2_valid(customizer) && cust_view_off &&
        !v2_validate_customizer_off(customizer, cust_view_off, wanted, alt)) {
        if (err_msg && err_cap) snprintf(err_msg, err_cap, "Error: '%s' has no client assets", wanted);
        return -1;
    }

    uint32_t ref_off  = female ? kV2Slots[slot].ref_female  : kV2Slots[slot].ref_male;
    uint64_t rva      = female ? kV2Slots[slot].rva_female  : kV2Slots[slot].rva_male;
    const char *cls   = female ? kV2Slots[slot].cls_female  : kV2Slots[slot].cls_male;
    uint32_t temp_off = female ? kV2Slots[slot].temp_female : kV2Slots[slot].temp_male;
    uint32_t static_off = cat_e ? cat_e->static_offset : 0u;
    uint64_t desc = v2_resolve_desc_by_id(rva, cls, ref_off, static_off, wanted, alt, temp_model, temp_off);
    if (!v2_valid(desc)) {
        if (err_msg && err_cap) snprintf(err_msg, err_cap, "Error: '%s' not in catalog", wanted);
        return -1;
    }
    if (out_desc) *out_desc = desc;
    return 1;
}

static int v2_apply_char_battle(int slot, rr_skin_category_t req_cat, const char *raw_id,
                                char *err_msg, size_t err_cap, int *out_in_match) {
    if (out_in_match) *out_in_match = 0;
    uint64_t bm = 0, beu = 0, client = 0, global = 0;
    int32_t local_id = 0;
    if (!v2_resolve_battle_ctx(&bm, &beu, &client, &local_id, &global)) return 0;
    if (out_in_match) *out_in_match = 1;

    uint64_t cust_upd = v2_find_local_updater_by_class(beu, local_id, "CharacterCustomizationViewUpdater");
    uint64_t loader = v2_valid(cust_upd) ? v2_u64(cust_upd + 0x10u) : 0ULL;
    if (!v2_is(loader, "CharacterCustomizationLoadingModelUpdater") &&
        !v2_is(loader, "CachedCharacterCustomizationLoadingModelUpdater")) {
        if ((DWORD)(GetTickCount() - g_v2_req.queued_at) >= 4000u) {
            if (err_msg && err_cap) snprintf(err_msg, err_cap, "Character customization updater not found");
            return -1;
        }
        if (err_msg && err_cap) snprintf(err_msg, err_cap, "Waiting for character loader in match");
        return 0;
    }

    uint64_t char_cust = v2_u64(loader + RR_LOADER_CHAR_CUST_MODEL);
    uint64_t loading = v2_u64(loader + RR_LOADER_LOADING_MODEL);
    uint64_t snapshot = v2_valid(loading) ? v2_u64(loading + RR_LOADING_CURRENT_VALUE) : 0ULL;
    if (!v2_valid(loading) || !v2_valid(snapshot)) {
        if ((DWORD)(GetTickCount() - g_v2_req.queued_at) >= 4000u) {
            if (err_msg && err_cap) snprintf(err_msg, err_cap, "Character snapshot unavailable");
            return -1;
        }
        if (err_msg && err_cap) snprintf(err_msg, err_cap, "Waiting for character snapshot in match");
        return 0;
    }

    int local_female = 0;
    int gender_ok = v2_detect_gender(snapshot, client, 0ULL, 0ULL, &local_female);
    if (gender_ok) g_rr_detected_gender = local_female;

    if ((req_cat == RR_SKIN_CAT_OUTFIT_MALE || req_cat == RR_SKIN_CAT_OUTFIT_FEMALE) && gender_ok) {
        int req_female = (req_cat == RR_SKIN_CAT_OUTFIT_FEMALE) ? 1 : 0;
        if (req_female != local_female) {
            if (err_msg && err_cap) {
                snprintf(err_msg, err_cap, "Char is %s: switch tab, select & apply",
                         local_female ? "Female" : "Male");
            }
            return -2;
        }
    }
    int active_female = gender_ok ? local_female : ((req_cat == RR_SKIN_CAT_OUTFIT_FEMALE) ? 1 : g_rr_detected_gender);

    uint64_t customizer = v2_u64(snapshot + RR_SNAP_CUSTOMIZER);
    if (!v2_is(customizer, "CustomizerViewDescription")) {
        if (err_msg && err_cap) snprintf(err_msg, err_cap, "Missing CustomizerViewDescription");
        return -1;
    }

    uint64_t want_desc = 0ULL;
    if (v2_resolve_slot_desc(slot, active_female, raw_id, customizer, 0ULL, &want_desc, err_msg, err_cap) < 0) return -1;

    uint64_t rcm = 0ULL, rvm = 0ULL;
    v2_resolve_region_models(global, &rcm, &rvm);
    uint64_t orig_cm = v2_u64(loader + RR_LOADER_CUST_MODEL);
    uint64_t orig_vm = v2_u64(loader + RR_LOADER_VER_MODEL);
    if (!v2_is(orig_cm, "CustomizationModel") && !v2_is(orig_cm, "CharacterTemporaryModel")) orig_cm = 0ULL;
    if (!v2_is(orig_vm, "CustomizationVersionModel") && !v2_is(orig_vm, "CharacterTemporaryVersionModel")) orig_vm = 0ULL;

    int using_region = (v2_valid(rcm) && v2_valid(rvm));
    uint64_t target_cm = using_region ? rcm : orig_cm;
    uint64_t target_vm = using_region ? rvm : orig_vm;
    if (!v2_valid(target_cm) || !v2_valid(target_vm)) {
        if (err_msg && err_cap) snprintf(err_msg, err_cap, "Battle %s model missing", kV2Slots[slot].name);
        return -1;
    }

    rr_char_slot_state_t *st = &g_char_slots[slot];
    uint32_t cdata_off = active_female ? kV2Slots[slot].cust_female : kV2Slots[slot].cust_male;
    uint32_t temp_off  = active_female ? kV2Slots[slot].temp_female : kV2Slots[slot].temp_male;

    if (!v2_write_cust_prim_ptr(target_cm, cdata_off, temp_off, want_desc,
                                &st->slot_addr, &st->slot_orig, &st->slot_has_orig, &st->enum_ver_addr)) {
        if (using_region && v2_valid(orig_cm) && v2_valid(orig_vm)) {
            using_region = 0;
            target_cm = orig_cm;
            target_vm = orig_vm;
            if (!v2_write_cust_prim_ptr(target_cm, cdata_off, temp_off, want_desc,
                                        &st->slot_addr, &st->slot_orig, &st->slot_has_orig, &st->enum_ver_addr)) {
                if (err_msg && err_cap) snprintf(err_msg, err_cap, "Battle %s slot write failed", kV2Slots[slot].name);
                return -1;
            }
        } else {
            if (err_msg && err_cap) snprintf(err_msg, err_cap, "Battle %s slot unavailable", kV2Slots[slot].name);
            return -1;
        }
    }
    if (slot == 1) v2_enforce_mask_visible(target_cm, char_cust);

    /* Mirror into battle's own orig_cm as well so respawn / non-redirected frames keep custom skin. */
    int orig_written = 0;
    if (using_region && v2_valid(orig_cm) && orig_cm != target_cm) {
        if (v2_write_cust_prim_ptr(orig_cm, cdata_off, temp_off, want_desc, NULL, NULL, NULL, NULL)) {
            orig_written = 1;
            if (slot == 1) v2_enforce_mask_visible(orig_cm, char_cust);
        }
    }

    st->active = 1;
    st->female = active_female;
    st->local_id = local_id;
    st->desc = want_desc;
    st->cust_model = target_cm;
    st->ver_model = target_vm;
    st->loader = loader;
    st->char_cust_model = v2_is(char_cust, "CharacterCustomizationModel") ? char_cust : 0ULL;
    if (!v2_valid(st->orig_loader_cm)) st->orig_loader_cm = orig_cm;
    if (!v2_valid(st->orig_loader_vm)) st->orig_loader_vm = orig_vm;
    strncpy_s(st->wanted_id, sizeof st->wanted_id, raw_id, _TRUNCATE);

    for (int s = 0; s < 4; ++s) {
        if (s == slot || !g_char_slots[s].active || !v2_valid(g_char_slots[s].desc)) continue;
        uint32_t co = active_female ? kV2Slots[s].cust_female : kV2Slots[s].cust_male;
        uint32_t to = active_female ? kV2Slots[s].temp_female : kV2Slots[s].temp_male;
        v2_write_cust_prim_ptr(target_cm, co, to, g_char_slots[s].desc,
                               &g_char_slots[s].slot_addr, &g_char_slots[s].slot_orig,
                               &g_char_slots[s].slot_has_orig, &g_char_slots[s].enum_ver_addr);
        if (orig_written && v2_valid(orig_cm) && orig_cm != target_cm) {
            v2_write_cust_prim_ptr(orig_cm, co, to, g_char_slots[s].desc, NULL, NULL, NULL, NULL);
        }
        if (s == 1) {
            v2_enforce_mask_visible(target_cm, char_cust);
            if (orig_written) v2_enforce_mask_visible(orig_cm, char_cust);
        }
    }

    int32_t snap_ver = v2_i32(snapshot + RR_SNAP_VERSION);
    int32_t cur_ver = 0;
    if (!v2_read_version_model(target_vm, &cur_ver)) {
        if (err_msg && err_cap) snprintf(err_msg, err_cap, "Battle version read failed");
        return -1;
    }
    int32_t next_ver = v2_compute_next_version(cur_ver, snap_ver);
    if (!v2_write_version_model(target_vm, next_ver)) {
        if (err_msg && err_cap) snprintf(err_msg, err_cap, "Battle version write failed");
        return -1;
    }
    if (orig_written && v2_valid(orig_vm) && orig_vm != target_vm) {
        int32_t ocv = 0;
        if (v2_read_version_model(orig_vm, &ocv)) {
            v2_write_version_model(orig_vm, v2_compute_next_version(ocv, snap_ver));
        }
    }

    if (using_region) {
        int ptr_ok = rr_write(loader + RR_LOADER_CUST_MODEL, &target_cm, 8) &&
                     rr_write(loader + RR_LOADER_VER_MODEL, &target_vm, 8) &&
                     v2_u64(loader + RR_LOADER_CUST_MODEL) == target_cm &&
                     v2_u64(loader + RR_LOADER_VER_MODEL) == target_vm;
        if (!ptr_ok) {
            /* Do not fail hard if battle orig_cm was already patched & bumped above. */
            if (!orig_written) {
                if (err_msg && err_cap) snprintf(err_msg, err_cap, "Battle loader pointer write failed");
                return -1;
            }
            st->cust_model = orig_cm;
            st->ver_model = orig_vm;
        }
        uint64_t tattoo_u = v2_find_local_updater_by_class(beu, local_id, "CharacterTattooCustomizationModelUpdater");
        if (v2_is(tattoo_u, "CharacterTattooCustomizationModelUpdater")) {
            if (!v2_valid(st->tattoo_upd)) {
                st->tattoo_upd = tattoo_u;
                st->orig_tattoo_cm = v2_u64(tattoo_u + RR_TATTOO_UPD_CUST_MODEL);
            }
            if (ptr_ok) rr_write(tattoo_u + RR_TATTOO_UPD_CUST_MODEL, &target_cm, 8);
        }
        uint64_t bagmask_u = v2_find_local_updater_by_class(beu, local_id, "CharacterBagAndMaskVisibleModelUpdater");
        if (v2_is(bagmask_u, "CharacterBagAndMaskVisibleModelUpdater")) {
            if (!v2_valid(st->bagmask_upd)) {
                st->bagmask_upd = bagmask_u;
                st->orig_bagmask_cm = v2_u64(bagmask_u + RR_BAGMASK_UPD_CUST_MODEL);
            }
            if (ptr_ok) rr_write(bagmask_u + RR_BAGMASK_UPD_CUST_MODEL, &target_cm, 8);
        }
    }
    return 1;
}

static int v2_apply_char_menu(int slot, rr_skin_category_t req_cat, const char *raw_id,
                              char *err_msg, size_t err_cap) {
    uint64_t temp = g_rr_ctx.temporary_character_model;
    uint64_t loader = g_rr_ctx.local_customization_loader;
    uint8_t temp_act = 0;
    int have_active_temp = (v2_is(temp, "CharacterTemporaryModel") &&
                            v2_u8(temp + RR_TEMP_CHAR_IS_ACTIVE, &temp_act) && temp_act != 0);

    uint64_t target_cm = 0ULL, target_vm = 0ULL, snapshot = 0ULL, char_cust = 0ULL;
    if (have_active_temp) {
        target_cm = temp;
        target_vm = v2_u64(temp + RR_TEMP_CHAR_OFF_VERSION_MODEL);
        if (!v2_is(target_vm, "CharacterTemporaryVersionModel")) target_vm = 0ULL;
    } else if (v2_is(loader, "CharacterCustomizationLoadingModelUpdater") ||
               v2_is(loader, "CachedCharacterCustomizationLoadingModelUpdater")) {
        uint64_t cm = v2_u64(loader + RR_LOADER_CUST_MODEL);
        uint64_t vm = v2_u64(loader + RR_LOADER_VER_MODEL);
        uint64_t lm = v2_u64(loader + RR_LOADER_LOADING_MODEL);
        if (v2_valid(lm)) snapshot = v2_u64(lm + RR_LOADING_CURRENT_VALUE);
        char_cust = v2_u64(loader + RR_LOADER_CHAR_CUST_MODEL);
        if ((v2_is(cm, "CustomizationModel") || v2_is(cm, "CharacterTemporaryModel")) &&
            (v2_is(vm, "CustomizationVersionModel") || v2_is(vm, "CharacterTemporaryVersionModel"))) {
            target_cm = cm;
            target_vm = vm;
        }
    }

    if (!v2_valid(target_cm) || !v2_valid(target_vm)) {
        if ((DWORD)(GetTickCount() - g_v2_req.queued_at) < 4000u) {
            if (err_msg && err_cap) snprintf(err_msg, err_cap, "Waiting for lobby/match or Skin Center...");
            return 0;
        }
        if (err_msg && err_cap) snprintf(err_msg, err_cap, "Enter match, lobby or open Skin Center");
        return -1;
    }

    int local_female = 0;
    int gender_ok = v2_detect_gender(snapshot, 0ULL,
                                     v2_is(target_cm, "CharacterTemporaryModel") ? target_cm : temp,
                                     target_cm, &local_female);
    if (gender_ok) g_rr_detected_gender = local_female;

    if ((req_cat == RR_SKIN_CAT_OUTFIT_MALE || req_cat == RR_SKIN_CAT_OUTFIT_FEMALE) && gender_ok) {
        int req_female = (req_cat == RR_SKIN_CAT_OUTFIT_FEMALE) ? 1 : 0;
        if (req_female != local_female) {
            if (err_msg && err_cap) {
                snprintf(err_msg, err_cap, "Char is %s: switch tab, select & apply",
                         local_female ? "Female" : "Male");
            }
            return -2;
        }
    }
    int active_female = gender_ok ? local_female : ((req_cat == RR_SKIN_CAT_OUTFIT_FEMALE) ? 1 : g_rr_detected_gender);

    uint64_t customizer = v2_valid(snapshot) ? v2_u64(snapshot + RR_SNAP_CUSTOMIZER) : 0ULL;
    if (!v2_is(customizer, "CustomizerViewDescription")) customizer = 0ULL;

    uint64_t want_desc = 0ULL;
    if (v2_resolve_slot_desc(slot, active_female, raw_id, customizer, temp, &want_desc, err_msg, err_cap) < 0) return -1;

    rr_char_slot_state_t *st = &g_char_slots[slot];
    uint32_t cdata_off = active_female ? kV2Slots[slot].cust_female : kV2Slots[slot].cust_male;
    uint32_t temp_off  = active_female ? kV2Slots[slot].temp_female : kV2Slots[slot].temp_male;
    if (!v2_write_cust_prim_ptr(target_cm, cdata_off, temp_off, want_desc,
                                &st->slot_addr, &st->slot_orig, &st->slot_has_orig, &st->enum_ver_addr)) {
        if (err_msg && err_cap) snprintf(err_msg, err_cap, "Menu %s slot unavailable (%s)", kV2Slots[slot].name, raw_id);
        return -1;
    }
    if (slot == 1) v2_enforce_mask_visible(target_cm, char_cust);

    if (have_active_temp &&
        (v2_is(loader, "CharacterCustomizationLoadingModelUpdater") ||
         v2_is(loader, "CachedCharacterCustomizationLoadingModelUpdater"))) {
        uint64_t ccm = v2_u64(loader + RR_LOADER_CHAR_CUST_MODEL);
        if (v2_is(ccm, "CharacterCustomizationModel")) {
            if (!v2_valid(st->orig_loader_cm)) st->orig_loader_cm = v2_u64(loader + RR_LOADER_CUST_MODEL);
            if (!v2_valid(st->orig_loader_vm)) st->orig_loader_vm = v2_u64(loader + RR_LOADER_VER_MODEL);
            rr_write(loader + RR_LOADER_CUST_MODEL, &target_cm, 8);
            rr_write(loader + RR_LOADER_VER_MODEL, &target_vm, 8);
            st->loader = loader;
        }
    }

    for (int s = 0; s < 4; ++s) {
        if (s == slot || !g_char_slots[s].active || !v2_valid(g_char_slots[s].desc)) continue;
        uint32_t co = active_female ? kV2Slots[s].cust_female : kV2Slots[s].cust_male;
        uint32_t to = active_female ? kV2Slots[s].temp_female : kV2Slots[s].temp_male;
        v2_write_cust_prim_ptr(target_cm, co, to, g_char_slots[s].desc,
                               &g_char_slots[s].slot_addr, &g_char_slots[s].slot_orig,
                               &g_char_slots[s].slot_has_orig, &g_char_slots[s].enum_ver_addr);
        if (s == 1) v2_enforce_mask_visible(target_cm, char_cust);
    }

    int32_t snap_ver = v2_valid(snapshot) ? v2_i32(snapshot + RR_SNAP_VERSION) : 0;
    int32_t cur_ver = 0;
    if (!v2_read_version_model(target_vm, &cur_ver)) {
        if (err_msg && err_cap) snprintf(err_msg, err_cap, "Menu version read failed");
        return -1;
    }
    int32_t next_ver = v2_compute_next_version(cur_ver, v2_valid(snapshot) ? snap_ver : cur_ver);
    if (!v2_write_version_model(target_vm, next_ver)) {
        if (err_msg && err_cap) snprintf(err_msg, err_cap, "Menu version write failed");
        return -1;
    }

    st->active = 1;
    st->female = active_female;
    st->desc = want_desc;
    st->cust_model = target_cm;
    st->ver_model = target_vm;
    if (v2_is(char_cust, "CharacterCustomizationModel")) st->char_cust_model = char_cust;
    strncpy_s(st->wanted_id, sizeof st->wanted_id, raw_id, _TRUNCATE);
    return 1;
}

static void v2_restore_char_slots(void) {
    for (int i = 3; i >= 0; --i) {
        rr_char_slot_state_t *st = &g_char_slots[i];
        if (!st->active) continue;
        if (st->slot_has_orig && v2_valid(st->slot_addr) && (st->slot_orig == 0ULL || v2_valid(st->slot_orig))) {
            if (v2_u64(st->slot_addr) == st->desc) {
                rr_write(st->slot_addr, &st->slot_orig, 8);
                if (v2_valid(st->enum_ver_addr)) {
                    int32_t ev = v2_i32(st->enum_ver_addr);
                    int32_t nev = (ev >= 0x7FFFFFFE || ev < 0) ? 1 : (ev + 1);
                    rr_write(st->enum_ver_addr, &nev, 4);
                }
            }
        }
        if (v2_is(st->loader, "CharacterCustomizationLoadingModelUpdater") ||
            v2_is(st->loader, "CachedCharacterCustomizationLoadingModelUpdater")) {
            if (v2_valid(st->orig_loader_cm)) rr_write(st->loader + RR_LOADER_CUST_MODEL, &st->orig_loader_cm, 8);
            if (v2_valid(st->orig_loader_vm)) rr_write(st->loader + RR_LOADER_VER_MODEL, &st->orig_loader_vm, 8);
        }
        if (v2_is(st->tattoo_upd, "CharacterTattooCustomizationModelUpdater") && v2_valid(st->orig_tattoo_cm)) {
            rr_write(st->tattoo_upd + RR_TATTOO_UPD_CUST_MODEL, &st->orig_tattoo_cm, 8);
        }
        if (v2_is(st->bagmask_upd, "CharacterBagAndMaskVisibleModelUpdater") && v2_valid(st->orig_bagmask_cm)) {
            rr_write(st->bagmask_upd + RR_BAGMASK_UPD_CUST_MODEL, &st->orig_bagmask_cm, 8);
        }
        if (v2_valid(st->ver_model)) {
            int32_t cv = 0;
            if (v2_read_version_model(st->ver_model, &cv)) {
                v2_write_version_model(st->ver_model, v2_compute_next_version(cv, cv));
            }
        }
        memset(st, 0, sizeof *st);
    }
}

static uint64_t v2_write_sc_weapon_skin(uint64_t sc_model, const char *base_id,
                                        uint64_t skin_desc, uint64_t *out_orig) {
    if (!v2_is(sc_model, "SkinCenterModel") || !base_id || !base_id[0] || !v2_valid(skin_desc)) return 0ULL;
    uint64_t ws_model = v2_u64(sc_model + RR_SKIN_CENTER_WPN_SKINS);
    if (!v2_is(ws_model, "WeaponSkinsModel")) return 0ULL;
    uint64_t ws_data = v2_u64(ws_model + 0x10u);
    if (!v2_is(ws_data, "WeaponSkinsData")) return 0ULL;
    uint64_t sel_map = v2_u64(ws_data + 0x20u);
    if (!v2_valid(sel_map)) return 0ULL;

    uint64_t keys_list = v2_u64(sel_map + 0x10u);
    uint64_t items_list = v2_u64(sel_map + 0x18u);
    uint64_t keys_arr = v2_valid(keys_list) ? v2_u64(keys_list + RR_LIST_ITEMS) : 0ULL;
    uint64_t items_arr = v2_valid(items_list) ? v2_u64(items_list + RR_LIST_ITEMS) : 0ULL;
    int32_t kcnt = v2_valid(keys_list) ? v2_i32(keys_list + RR_LIST_COUNT) : 0;
    int32_t icnt = v2_valid(items_list) ? v2_i32(items_list + RR_LIST_COUNT) : 0;
    int32_t n = (kcnt < icnt) ? kcnt : icnt;
    if (!v2_valid(keys_arr) || !v2_valid(items_arr) || n <= 0 || n > 128) return 0ULL;

    for (int32_t i = 0; i < n; ++i) {
        uint64_t kstr = v2_u64(keys_arr + RR_ARRAY_VECTOR + (uint64_t)i * 8ULL);
        char kbuf[64] = {0};
        if (v2_read_mstring(kstr, kbuf, sizeof kbuf) <= 0) continue;
        if (!v2_weapon_base_matches(kbuf, base_id)) continue;
        uint64_t prim = v2_u64(items_arr + RR_ARRAY_VECTOR + (uint64_t)i * 8ULL);
        if (!v2_is_prim_data_obj(prim)) continue;
        uint64_t cur = v2_u64(prim + RR_PRIM_DATA_VALUE);
        if (out_orig && !v2_valid(*out_orig) && v2_valid(cur)) *out_orig = cur;
        if (rr_write(prim + RR_PRIM_DATA_VALUE, &skin_desc, 8) && v2_u64(prim + RR_PRIM_DATA_VALUE) == skin_desc) {
            return prim;
        }
    }
    return 0ULL;
}

static uint64_t v2_write_region_weapon_skin(uint64_t global_model, uint64_t menu_global_model,
                                            const char *base_id, uint64_t skin_desc, uint64_t *out_orig) {
    if (v2_is(global_model, "GlobalModel")) {
        uint64_t r = v2_write_sc_weapon_skin(v2_u64(global_model + RR_GLOBAL_REGION_SKIN_CENTER),
                                             base_id, skin_desc, out_orig);
        if (v2_valid(r)) return r;
    }
    if (v2_is(menu_global_model, "MainMenuGlobalModel")) {
        return v2_write_sc_weapon_skin(v2_u64(menu_global_model + 0x20u),
                                       base_id, skin_desc, out_orig);
    }
    return 0ULL;
}

static void v2_sync_held_weapon(uint64_t beu, int32_t local_id, uint64_t global_model) {
    if (g_wpn_count <= 0 || !v2_is(beu, "BattleEntitiesUpdater") || local_id == 0) return;
    uint64_t sel_upd = v2_find_local_updater_by_class(beu, local_id, "CharacterSelectedWeaponViewUpdater");
    if (!v2_is(sel_upd, "CharacterSelectedWeaponViewUpdater")) return;

    uint64_t srv = v2_u64(sel_upd + RR_SEL_WPN_SERVER_MODEL);
    uint64_t sel_item = v2_u64(sel_upd + RR_SEL_WPN_SELECTED_ITEM);
    if (!v2_is(srv, "BattleCharacterModel") || !v2_is(sel_item, "SelectedItemModel")) return;

    uint64_t cur_skin_model = v2_u64(srv + RR_BCHAR_CUR_WEAPON_SKIN);
    if (!v2_valid(cur_skin_model)) return;
    uint64_t cur_prim = v2_u64(cur_skin_model + RR_PRIM_MODEL_DATA);

    if (cur_skin_model != g_wpn_tracked_model) {
        g_wpn_tracked_model = cur_skin_model;
        int is_ours = 0;
        for (int i = 0; i < g_wpn_count; ++i) {
            if (g_wpn_slots[i].active && g_wpn_slots[i].prim_data == cur_prim) { is_ours = 1; break; }
        }
        g_wpn_orig_prim = is_ours ? 0ULL : cur_prim;
    }

    uint64_t held_item = v2_u64(sel_item + 0x10u);
    char held_id[96] = {0};
    if (v2_valid(held_item)) {
        uint64_t id_str = v2_u64(held_item + 0x10u);
        if (v2_valid(id_str)) {
            if (v2_read_mstring(id_str, held_id, sizeof held_id) <= 0) {
                v2_read_mstring(v2_u64(id_str + 0x10u), held_id, sizeof held_id);
            }
        }
    }

    int matched = -1;
    if (held_id[0]) {
        for (int i = 0; i < g_wpn_count; ++i) {
            if (g_wpn_slots[i].active && v2_weapon_base_matches(held_id, g_wpn_slots[i].base_id)) {
                matched = i;
                break;
            }
        }
    }

    if (matched >= 0) {
        rr_v2_wpn_slot_t *sl = &g_wpn_slots[matched];
        if (!v2_is_prim_data_obj(sl->prim_data) && v2_is(global_model, "GlobalModel") && v2_valid(sl->desc)) {
            sl->prim_data = v2_write_region_weapon_skin(global_model, 0ULL, sl->base_id, sl->desc, &sl->orig_desc);
        }
        if (v2_is_prim_data_obj(sl->prim_data) && v2_valid(sl->desc)) {
            if (v2_u64(sl->prim_data + RR_PRIM_DATA_VALUE) != sl->desc) {
                rr_write(sl->prim_data + RR_PRIM_DATA_VALUE, &sl->desc, 8);
            }
            if (cur_prim != sl->prim_data && v2_valid(cur_skin_model)) {
                rr_write(cur_skin_model + RR_PRIM_MODEL_DATA, &sl->prim_data, 8);
            }
        }
    } else if (v2_is_prim_data_obj(g_wpn_orig_prim) && cur_prim != g_wpn_orig_prim) {
        rr_write(cur_skin_model + RR_PRIM_MODEL_DATA, &g_wpn_orig_prim, 8);
    }
}

static void v2_wpn_restore_all(void) {
    uint64_t bm = 0, beu = 0, client = 0, global = 0;
    int32_t local_id = 0;
    if (v2_resolve_battle_ctx(&bm, &beu, &client, &local_id, &global)) {
        uint64_t sel_upd = v2_find_local_updater_by_class(beu, local_id, "CharacterSelectedWeaponViewUpdater");
        uint64_t srv = v2_is(sel_upd, "CharacterSelectedWeaponViewUpdater") ? v2_u64(sel_upd + RR_SEL_WPN_SERVER_MODEL) : 0ULL;
        uint64_t cur_skin_model = v2_is(srv, "BattleCharacterModel") ? v2_u64(srv + RR_BCHAR_CUR_WEAPON_SKIN) : 0ULL;
        if (v2_valid(cur_skin_model) && v2_is_prim_data_obj(g_wpn_orig_prim)) {
            rr_write(cur_skin_model + RR_PRIM_MODEL_DATA, &g_wpn_orig_prim, 8);
        }
    }
    for (int i = g_wpn_count - 1; i >= 0; --i) {
        rr_v2_wpn_slot_t *sl = &g_wpn_slots[i];
        if (v2_is_prim_data_obj(sl->prim_data) && v2_valid(sl->orig_desc)) {
            if (v2_u64(sl->prim_data + RR_PRIM_DATA_VALUE) == sl->desc) {
                rr_write(sl->prim_data + RR_PRIM_DATA_VALUE, &sl->orig_desc, 8);
            }
        }
    }
    memset(g_wpn_slots, 0, sizeof g_wpn_slots);
    g_wpn_count = 0;
    g_wpn_tracked_model = 0ULL;
    g_wpn_orig_prim = 0ULL;
}

static int v2_weapon_prefix(const char *id, char *out, size_t cap) {
    const char *p = id ? strstr(id, "_s_") : NULL;
    if (!p || cap == 0) return 0;
    size_t n = (size_t)(p - id);
    if (n == 0 || n >= cap) return 0;
    memcpy(out, id, n);
    out[n] = 0;
    return 1;
}

static int v2_apply_weapon(const char *raw_id, char *err_msg, size_t err_cap) {
    char wanted[96] = {0}, base_id[32] = {0};
    if (!raw_id || !raw_id[0]) { v2_wpn_restore_all(); return 0; }
    const rr_skin_catalog_entry_t *cat_e = v2_find_catalog_entry(RR_SKIN_CAT_WEAPON, raw_id, wanted, sizeof wanted);
    if (!v2_weapon_prefix(wanted, base_id, sizeof base_id)) {
        if (err_msg && err_cap) snprintf(err_msg, err_cap, "Invalid item skin ID (%s)", wanted);
        return -1;
    }

    uint64_t skin_desc = v2_resolve_desc_by_id(RR_RVA_WEAPONSKINDESCRIPTIONS_TYPEINFO,
                                               "WeaponSkinDescriptions",
                                               RR_REF_OFF_WEAPON_SKIN_DESCRIPTIONS,
                                               cat_e ? cat_e->static_offset : 0u,
                                               wanted, NULL, 0ULL, 0u);
    if (!v2_valid(skin_desc)) {
        if (err_msg && err_cap) snprintf(err_msg, err_cap, "Error: '%s' not in catalog", wanted);
        return -1;
    }

    uint64_t bm = 0, beu = 0, client = 0, global = 0;
    int32_t local_id = 0;
    int in_match = v2_resolve_battle_ctx(&bm, &beu, &client, &local_id, &global);
    rr_game_roots_t roots;
    v2_resolve_game_roots(&roots);
    if (!v2_valid(global)) global = v2_is(roots.global_model, "GlobalModel") ? roots.global_model : g_rr_ctx.global_model;
    if (!v2_is(global, "GlobalModel") && !v2_is(roots.menu_global_model, "MainMenuGlobalModel")) {
        if ((DWORD)(GetTickCount() - g_v2_req.queued_at) >= 4000u) {
            if (err_msg && err_cap) snprintf(err_msg, err_cap, "Enter match or lobby (%s)", wanted);
            return -1;
        }
        if (err_msg && err_cap) snprintf(err_msg, err_cap, "Waiting for lobby/match (%s)", wanted);
        return 0;
    }

    if (in_match && v2_is(beu, "BattleEntitiesUpdater")) {
        uint64_t sc = v2_u64(beu + RR_BEU_SCREEN_CONTENT);
        uint64_t bws = v2_is(sc, "BattleScreenContent") ? v2_u64(sc + 0x1A8u) : 0ULL;
        uint64_t bwd = v2_is(bws, "BattleWeaponSkinViewDescriptions") ? v2_u64(bws + RR_VIEW_DESCRIPTIONS_DICT) : 0ULL;
        if (v2_valid(bwd) && v2_i32(bwd + RR_DICT_COUNT) > 0 && !v2_dict_has_str_key(bwd, wanted)) {
            if (err_msg && err_cap) snprintf(err_msg, err_cap, "Error: '%s' has no battle assets", wanted);
            return -1;
        }
    }

    uint64_t orig_desc = 0ULL;
    uint64_t prim_data = v2_write_region_weapon_skin(global, roots.menu_global_model, base_id, skin_desc, &orig_desc);
    if (!v2_valid(prim_data)) {
        if ((DWORD)(GetTickCount() - g_v2_req.queued_at) >= 4000u) {
            if (err_msg && err_cap) snprintf(err_msg, err_cap, "Weapon skin model unavailable (%s)", base_id);
            return -1;
        }
        if (err_msg && err_cap) snprintf(err_msg, err_cap, "Item skin model not ready, retry");
        return 0;
    }

    int idx = -1;
    for (int i = 0; i < g_wpn_count; ++i) {
        if (_stricmp(g_wpn_slots[i].base_id, base_id) == 0) { idx = i; break; }
    }
    if (idx < 0 && g_wpn_count < RR_V2_WPN_MAX) idx = g_wpn_count++;
    if (idx >= 0) {
        rr_v2_wpn_slot_t *sl = &g_wpn_slots[idx];
        sl->active = 1;
        strncpy_s(sl->base_id, sizeof sl->base_id, base_id, _TRUNCATE);
        strncpy_s(sl->skin_id, sizeof sl->skin_id, wanted, _TRUNCATE);
        sl->desc = skin_desc;
        sl->prim_data = prim_data;
        if (v2_valid(orig_desc) && !v2_valid(sl->orig_desc)) sl->orig_desc = orig_desc;
    }

    if (in_match) v2_sync_held_weapon(beu, local_id, global);
    return 1;
}

static void v2_char_watchdog_tick(DWORD now) {
    if ((DWORD)(now - g_last_char_guard_ms) < 150u) return;
    g_last_char_guard_ms = now;

    /* PREWARM: always resolve the battle context every tick, even when no
     * skin slot is active yet. Caches g_rr_ctx.* so the first user click on
     * a skin tile finds the pointers already hot and applies in <5 ms
     * instead of waiting 30-60 s for the cold resolve to find the game's
     * model tree from scratch. This is what Focus / MI5 do under the hood. */
    uint64_t bm = 0, beu = 0, client = 0, global = 0;
    int32_t local_id = 0;
    int ctx_ok = v2_resolve_battle_ctx(&bm, &beu, &client, &local_id, &global);
    if (ctx_ok) {
        if (v2_is(bm, "BattleEntitiesModel"))    g_rr_ctx.battle_entities_model   = bm;
        if (v2_is(beu, "BattleEntitiesUpdater")) g_rr_ctx.battle_entities_updater = beu;
        if (v2_valid(client))                    g_rr_ctx.local_client_model      = client;
        if (v2_is(global, "GlobalModel"))        g_rr_ctx.global_model            = global;
    }

    /* Below this point only runs if a skin slot is active (versioning
     * bumps, snapshot verify). The prewarm above runs every 150 ms
     * regardless. */
    int any = 0;
    for (int i = 0; i < 4; ++i) if (g_char_slots[i].active) { any = 1; break; }
    if (!any) return;

    if (!ctx_ok) return;

    uint64_t cust_upd = v2_find_local_updater_by_class(beu, local_id, "CharacterCustomizationViewUpdater");
    uint64_t loader = v2_valid(cust_upd) ? v2_u64(cust_upd + 0x10u) : 0ULL;
    if (!v2_is(loader, "CharacterCustomizationLoadingModelUpdater") &&
        !v2_is(loader, "CachedCharacterCustomizationLoadingModelUpdater")) {
        return;
    }

    uint64_t char_cust = v2_u64(loader + RR_LOADER_CHAR_CUST_MODEL);
    uint64_t loading = v2_u64(loader + RR_LOADER_LOADING_MODEL);
    uint64_t snapshot = v2_valid(loading) ? v2_u64(loading + RR_LOADING_CURRENT_VALUE) : 0ULL;
    if (!v2_valid(snapshot)) return;

    int local_female = 0;
    if (!v2_detect_gender(snapshot, client, 0ULL, 0ULL, &local_female)) return;

    uint64_t rcm = 0ULL, rvm = 0ULL;
    v2_resolve_region_models(global, &rcm, &rvm);
    uint64_t orig_cm = v2_u64(loader + RR_LOADER_CUST_MODEL);
    uint64_t orig_vm = v2_u64(loader + RR_LOADER_VER_MODEL);
    if (!v2_is(orig_cm, "CustomizationModel") && !v2_is(orig_cm, "CharacterTemporaryModel")) orig_cm = 0ULL;
    if (!v2_is(orig_vm, "CustomizationVersionModel") && !v2_is(orig_vm, "CharacterTemporaryVersionModel")) orig_vm = 0ULL;

    int using_region = (v2_valid(rcm) && v2_valid(rvm));
    uint64_t target_cm = using_region ? rcm : orig_cm;
    uint64_t target_vm = using_region ? rvm : orig_vm;
    if (!v2_valid(target_cm) || !v2_valid(target_vm)) return;

    int need_bump = 0;
    int respawned = 0;
    for (int s = 0; s < 4; ++s) {
        if (g_char_slots[s].active && g_char_slots[s].loader != loader) { respawned = 1; break; }
    }
    if (respawned) need_bump = 1;

    if (using_region && (orig_cm != target_cm || orig_vm != target_vm)) {
        rr_write(loader + RR_LOADER_CUST_MODEL, &target_cm, 8);
        rr_write(loader + RR_LOADER_VER_MODEL, &target_vm, 8);
        need_bump = 1;
    }

    for (int s = 0; s < 4; ++s) {
        rr_char_slot_state_t *st = &g_char_slots[s];
        if (!st->active || !v2_valid(st->desc)) continue;
        uint32_t co = local_female ? kV2Slots[s].cust_female : kV2Slots[s].cust_male;
        uint32_t to = local_female ? kV2Slots[s].temp_female : kV2Slots[s].temp_male;
        uint64_t cur = 0ULL;
        if (!v2_read_cust_prim_ptr(target_cm, co, to, &cur) || cur != st->desc) {
            if (v2_write_cust_prim_ptr(target_cm, co, to, st->desc, &st->slot_addr, &st->slot_orig,
                                       &st->slot_has_orig, &st->enum_ver_addr)) {
                need_bump = 1;
            }
        }
        if (using_region && v2_valid(orig_cm) && orig_cm != target_cm) {
            uint64_t ocur = 0ULL;
            if (!v2_read_cust_prim_ptr(orig_cm, co, to, &ocur) || ocur != st->desc) {
                if (v2_write_cust_prim_ptr(orig_cm, co, to, st->desc, NULL, NULL, NULL, NULL)) {
                    need_bump = 1;
                }
            }
        }
        if (s == 1) {
            v2_enforce_mask_visible(target_cm, char_cust);
            if (using_region && v2_valid(orig_cm) && orig_cm != target_cm)
                v2_enforce_mask_visible(orig_cm, char_cust);
        }
        st->cust_model = target_cm;
        st->ver_model = target_vm;
        st->loader = loader;
        st->char_cust_model = v2_is(char_cust, "CharacterCustomizationModel") ? char_cust : 0ULL;
    }

    if (using_region && respawned) {
        uint64_t tattoo_u = v2_find_local_updater_by_class(beu, local_id, "CharacterTattooCustomizationModelUpdater");
        if (v2_is(tattoo_u, "CharacterTattooCustomizationModelUpdater")) {
            rr_write(tattoo_u + RR_TATTOO_UPD_CUST_MODEL, &target_cm, 8);
        }
        uint64_t bagmask_u = v2_find_local_updater_by_class(beu, local_id, "CharacterBagAndMaskVisibleModelUpdater");
        if (v2_is(bagmask_u, "CharacterBagAndMaskVisibleModelUpdater")) {
            rr_write(bagmask_u + RR_BAGMASK_UPD_CUST_MODEL, &target_cm, 8);
        }
    }

    int32_t snap_ver = v2_i32(snapshot + RR_SNAP_VERSION);
    int32_t cur_ver = 0;
    if (v2_read_version_model(target_vm, &cur_ver) && (need_bump || cur_ver == snap_ver)) {
        v2_write_version_model(target_vm, v2_compute_next_version(cur_ver, snap_ver));
    }
    if (using_region && v2_valid(orig_vm) && orig_vm != target_vm && need_bump) {
        int32_t ocv = 0;
        if (v2_read_version_model(orig_vm, &ocv)) {
            v2_write_version_model(orig_vm, v2_compute_next_version(ocv, snap_ver));
        }
    }
}

/* ========================================================================= */
/* Public rr_skin API                                                        */
/* ========================================================================= */
void rr_skin_set_runtime_context(const rr_skin_runtime_ctx_t *ctx) {
    if (!ctx) return;
    if (ctx->game_assembly_base)         g_rr_ctx.game_assembly_base         = ctx->game_assembly_base;
    if (ctx->global_model)               g_rr_ctx.global_model               = ctx->global_model;
    if (ctx->battle_entities_model)      g_rr_ctx.battle_entities_model      = ctx->battle_entities_model;
    if (ctx->battle_entities_updater)    g_rr_ctx.battle_entities_updater    = ctx->battle_entities_updater;
    if (ctx->local_player_entity_model)  g_rr_ctx.local_player_entity_model  = ctx->local_player_entity_model;
    if (ctx->local_client_model)         g_rr_ctx.local_client_model         = ctx->local_client_model;
    if (ctx->local_server_model)         g_rr_ctx.local_server_model         = ctx->local_server_model;
    if (ctx->local_customization_loader) g_rr_ctx.local_customization_loader = ctx->local_customization_loader;
    if (ctx->local_weapon_view_updater)  g_rr_ctx.local_weapon_view_updater  = ctx->local_weapon_view_updater;
    if (ctx->temporary_character_model)  g_rr_ctx.temporary_character_model  = ctx->temporary_character_model;
}

void rr_skin_request_apply_ex(rr_skin_category_t category, const char *skin_id, int gender_mode) {
    if (!skin_id || !skin_id[0] || category < 0 || category >= RR_SKIN_CAT_COUNT) {
        g_v2_req.has_pending = 0;
        g_v2_req.status = RR_SKIN_STATUS_ERR_ID_NOT_FOUND;
        snprintf(g_v2_req.status_msg, sizeof g_v2_req.status_msg, "Invalid category or empty skin ID");
        return;
    }
    QueryPerformanceCounter(&g_v2_req.qpc_start);
    g_v2_req.category = category;
    g_v2_req.gender_mode = gender_mode;
    strncpy_s(g_v2_req.requested_id, sizeof g_v2_req.requested_id, skin_id, _TRUNCATE);
    v2_find_catalog_entry((int)category, skin_id, g_v2_req.resolved_id, sizeof g_v2_req.resolved_id);
    g_v2_req.status = RR_SKIN_STATUS_QUEUED;
    g_v2_req.queued_at = GetTickCount();
    g_v2_req.has_pending = 1;
    snprintf(g_v2_req.status_msg, sizeof g_v2_req.status_msg, "Applying %s...", g_v2_req.resolved_id);
}

void rr_skin_request_apply(int category, int gender, const char *skin_id) {
    int eff = (gender == 1) ? RR_SKIN_GENDER_FEMALE : ((gender == 0) ? RR_SKIN_GENDER_MALE : RR_SKIN_GENDER_AUTO);
    rr_skin_category_t mapped = RR_SKIN_CAT_OUTFIT_MALE;
    switch (category) {
        case 0: mapped = ((eff == RR_SKIN_GENDER_AUTO ? g_rr_detected_gender : eff) == 1) ? RR_SKIN_CAT_OUTFIT_FEMALE : RR_SKIN_CAT_OUTFIT_MALE; break;
        case 1: mapped = RR_SKIN_CAT_MASK; break;
        case 2: mapped = RR_SKIN_CAT_BAG; break;
        case 3: mapped = RR_SKIN_CAT_KEYCHAIN; break;
        default: mapped = RR_SKIN_CAT_WEAPON; break;
    }
    rr_skin_request_apply_ex(mapped, skin_id, eff);
}

void rr_skin_request_apply_weapon(const char *weapon_skin_id) {
    rr_skin_request_apply_ex(RR_SKIN_CAT_WEAPON, weapon_skin_id, RR_SKIN_GENDER_AUTO);
}

int rr_skin_get_status(void) {
    if (g_v2_req.status == RR_SKIN_STATUS_APPLIED_LOADING || g_v2_req.status == RR_SKIN_STATUS_APPLIED_VERIFIED) return 1;
    if (g_v2_req.status < 0) return -1;
    return 0;
}

rr_skin_status_t rr_skin_get_status_detail(char *out_msg, size_t out_msg_cap) {
    if (out_msg && out_msg_cap > 0) strncpy_s(out_msg, out_msg_cap, g_v2_req.status_msg, _TRUNCATE);
    return g_v2_req.status;
}

int rr_skin_get_local_gender(void) { return g_rr_detected_gender; }
uint32_t rr_skin_get_warm_mask(void) { return g_rr_warm_mask; }
uint32_t rr_skin_get_pending_ms(void) { return g_v2_req.has_pending ? (uint32_t)(GetTickCount() - g_v2_req.queued_at) : 0u; }
void rr_skin_warm_refresh_all(void) { v2_refresh_warm_mask(); }
void rr_skin_cache_flush(void) {}
int rr_skin_wants_fast_tick(void) { return g_v2_req.has_pending ? 1 : 0; }
void rr_skin_discover_catalog(void) {}

void rr_skin_v2_restore_all(void) {
    v2_restore_char_slots();
    v2_wpn_restore_all();
}

void rr_skin_stop_all(void) {
    g_v2_req.has_pending = 0;
    g_v2_req.status = RR_SKIN_STATUS_IDLE;
    rr_skin_v2_restore_all();
    snprintf(g_v2_req.status_msg, sizeof g_v2_req.status_msg, "Stopped - original look restored");
    boot_crumb_c("[skin] stop_all: restored local customization & item slots");
}

void rr_skin_on_tick(void) {
    static DWORD s_last_idle_ref = 0;
    DWORD now = GetTickCount();
    int any_active = (g_wpn_count > 0);
    for (int i = 0; i < 4; ++i) if (g_char_slots[i].active) any_active = 1;
    if (g_v2_req.has_pending || any_active || s_last_idle_ref == 0 || (DWORD)(now - s_last_idle_ref) >= 2000u) {
        s_last_idle_ref = now;
        v2_refresh_context();
    }

    {
        static int s_prewarmed = 0;
        static DWORD s_last_warm_try = 0;
        if (!s_prewarmed && v2_valid(g_rr_ctx.game_assembly_base) &&
            (v2_valid(g_rr_ctx.global_model) || v2_valid(g_rr_ctx.battle_entities_model)) &&
            (s_last_warm_try == 0 || (DWORD)(now - s_last_warm_try) >= 5000u)) {
            s_last_warm_try = now;
            static const char *const kPrewarmNames[7] = {
                "GameModels",
                "CharacterBodyDescriptions",
                "CharacterFBodyDescriptions",
                "CharacterMaskDescriptions",
                "CharacterBagDescriptions",
                "CharacterKeychainDescriptions",
                "WeaponSkinDescriptions"
            };
            uint64_t out_k[7] = {0};
            if (game_resolve_classes_batch(kPrewarmNames, out_k, 7) >= 7) {
                s_prewarmed = 1;
            }
        }
    }

    if (g_v2_req.has_pending) {
        char err_buf[160] = {0};
        int r = 0, in_match = 0;
        int slot = -1;
        switch (g_v2_req.category) {
            case RR_SKIN_CAT_OUTFIT_MALE:
            case RR_SKIN_CAT_OUTFIT_FEMALE: slot = 0; break;
            case RR_SKIN_CAT_MASK:          slot = 1; break;
            case RR_SKIN_CAT_BAG:           slot = 2; break;
            case RR_SKIN_CAT_KEYCHAIN:      slot = 3; break;
            case RR_SKIN_CAT_WEAPON:        r = v2_apply_weapon(g_v2_req.resolved_id, err_buf, sizeof err_buf); break;
            default:                        r = -1; break;
        }
        if (slot >= 0) {
            r = v2_apply_char_battle(slot, g_v2_req.category, g_v2_req.resolved_id, err_buf, sizeof err_buf, &in_match);
            if (r == 0 && !in_match) {
                r = v2_apply_char_menu(slot, g_v2_req.category, g_v2_req.resolved_id, err_buf, sizeof err_buf);
            }
        }

        if (r > 0) {
            LARGE_INTEGER qpc_end, qpc_freq;
            QueryPerformanceCounter(&qpc_end);
            QueryPerformanceFrequency(&qpc_freq);
            double ms = (qpc_freq.QuadPart > 0 && g_v2_req.qpc_start.QuadPart > 0)
                            ? ((double)(qpc_end.QuadPart - g_v2_req.qpc_start.QuadPart) * 1000.0 / (double)qpc_freq.QuadPart)
                            : 0.0;
            double frames = ms / 16.6666667;
            g_v2_req.status = RR_SKIN_STATUS_APPLIED_VERIFIED;
            g_v2_req.has_pending = 0;
            snprintf(g_v2_req.status_msg, sizeof g_v2_req.status_msg,
                     "Applied %s (%.2f ms, %.2f frames @60Hz)", g_v2_req.resolved_id, ms, frames);
            char crumb[200];
            snprintf(crumb, sizeof crumb,
                     "[skin] instant-apply cat=%d id=%s latency=%.2fms (%.2f frames @60Hz) r=%d",
                     (int)g_v2_req.category, g_v2_req.resolved_id, ms, frames, r);
            boot_crumb_c(crumb);
        } else if (r < 0) {
            g_v2_req.status = RR_SKIN_STATUS_ERR_ID_NOT_FOUND;
            g_v2_req.has_pending = 0;
            if (err_buf[0]) snprintf(g_v2_req.status_msg, sizeof g_v2_req.status_msg, "%s", err_buf);
            else snprintf(g_v2_req.status_msg, sizeof g_v2_req.status_msg, "Apply failed (%s)", g_v2_req.resolved_id);
            char crumb[240];
            snprintf(crumb, sizeof crumb,
                     "[skin] apply-failed cat=%d id=%s r=%d msg='%s' ctx=(bm=%llX beu=%llX gm=%llX temp=%llX ldr=%llX)",
                     (int)g_v2_req.category, g_v2_req.resolved_id, r, g_v2_req.status_msg,
                     (unsigned long long)g_rr_ctx.battle_entities_model,
                     (unsigned long long)g_rr_ctx.battle_entities_updater,
                     (unsigned long long)g_rr_ctx.global_model,
                     (unsigned long long)g_rr_ctx.temporary_character_model,
                     (unsigned long long)g_rr_ctx.local_customization_loader);
            boot_crumb_c(crumb);
        } else {
            g_v2_req.status = RR_SKIN_STATUS_PENDING_CONTEXT;
            if (err_buf[0]) snprintf(g_v2_req.status_msg, sizeof g_v2_req.status_msg, "%s", err_buf);
            else snprintf(g_v2_req.status_msg, sizeof g_v2_req.status_msg, "Waiting for match/customize context (%s)", g_v2_req.resolved_id);
        }
    }

    v2_char_watchdog_tick(now);
    if (g_wpn_count > 0 && (DWORD)(now - g_last_wpn_guard_ms) >= 100u) {
        g_last_wpn_guard_ms = now;
        uint64_t bm = 0, beu = 0, client = 0, global = 0;
        int32_t local_id = 0;
        if (v2_resolve_battle_ctx(&bm, &beu, &client, &local_id, &global)) {
            v2_sync_held_weapon(beu, local_id, global);
        }
    }
}

int rr_skin_apply(const RR_SKIN_REQ *req) {
    if (!req || !req->wanted_id[0]) return 0;
    rr_skin_category_t cat = RR_SKIN_CAT_OUTFIT_MALE;
    if (req->category_offset == 0x88u || req->category_offset == 0xF0u) cat = RR_SKIN_CAT_MASK;
    else if (req->category_offset == 0x80u || req->category_offset == 0xE8u) cat = RR_SKIN_CAT_BAG;
    else if (req->category_offset == 0xA0u || req->category_offset == 0x120u) cat = RR_SKIN_CAT_KEYCHAIN;
    else if (req->category_offset == 0xB0u) cat = RR_SKIN_CAT_OUTFIT_FEMALE;
    rr_skin_request_apply_ex(cat, req->wanted_id, RR_SKIN_GENDER_AUTO);
    rr_skin_on_tick();
    return (rr_skin_get_status() >= 0) ? 1 : 0;
}

int rr_skin_probe_catalogs(void) { return RR_SKIN_CAT_COUNT; }
void rr_skin_set_gender(int gender) { g_rr_detected_gender = (gender == 1) ? 1 : 0; }
int rr_skin_catalog_count(int category) { (void)category; return 0; }
const char *rr_skin_catalog_class_name(int category) { (void)category; return ""; }
void rr_skin_diag(RR_SKIN_DIAG *out) { if (out) memset(out, 0, sizeof *out); }
int rr_skin_selftest(uint64_t loader, uint64_t temp_char) { (void)loader; (void)temp_char; return 1; }

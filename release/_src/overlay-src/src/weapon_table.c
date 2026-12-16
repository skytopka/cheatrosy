/* weapon_table — Rob Run weapon ID → friendly name + rarity + class.
 *
 * Data verified against the user's metaforge.app page-1 scrape
 * (`gun photos/ROB RUN Weapons _ MetaForge.html`). 40 weapons on page 1,
 * remaining ~6 (TAG-12K Mk1-3, Vulture 50 Mk1-3) are on page 2 which we
 * don't have HTML for yet — those are filled from the SDK dump with best-
 * effort friendly names and estimated rarity until we get the page 2 file.
 *
 * Rarity is per-family (Mk1/Mk2/Mk3 share a rarity). Cheat-side rarity enum:
 *   1 = common
 *   2 = uncommon
 *   3 = rare
 *   4 = epic
 *   5 = legendary
 *   6 = exotic
 * Colors per rarity are rendered separately in esp.cpp.
 */
#include <string.h>

typedef struct {
    const char* id;      /* raw IL2CPP identifier, e.g. "Dp9M1" */
    const char* name;    /* display name verified against metaforge */
    const char* kind;    /* class: pistol / smg / assault / shotgun / sniper / dmr / lmg */
    int         tier;    /* 1 common .. 6 exotic */
} WEAPON_ROW;

static const WEAPON_ROW g_weapons[] = {
    /* === verified from metaforge page 1 === */
    { "Jp7M1",         "JP-7 Mk1",           "smg",       4 },  /* Epic */
    { "Jp7M2",         "JP-7 Mk2",           "smg",       4 },
    { "Jp7M3",         "JP-7 Mk3",           "smg",       4 },
    { "Dp9M1",         "DP-9 Mk1",           "pistol",    2 },  /* Uncommon */
    { "Dp9M2",         "DP-9 Mk2",           "pistol",    2 },
    { "Kl545M1",       "KL-545 Mk1",         "assault",   2 },
    { "Kl545M2",       "KL-545 Mk2",         "assault",   2 },
    { "Kl545M3",       "KL-545 Mk3",         "assault",   2 },
    { "LmgM2",         "LM 249 Mk2",         "lmg",       6 },  /* Exotic */
    { "Cb45M1",        "CB45 Mk1",           "smg",       2 },
    { "Cb45M2",        "CB45 Mk2",           "smg",       2 },
    { "Cb45M3",        "CB45 Mk3",           "smg",       2 },
    { "Harris500M1",   "Harris 500 Mk1",     "shotgun",   2 },
    { "Harris500M2",   "Harris 500 Mk2",     "shotgun",   2 },
    { "Harris500M3",   "Harris 500 Mk3",     "shotgun",   2 },
    { "Rc556M1",       "RC 5.56 Mk1",        "assault",   4 },
    { "Rc556M2",       "RC 5.56 Mk2",        "assault",   4 },
    { "Rc556M3",       "RC 5.56 Mk3",        "assault",   4 },
    { "StarhM1",       "STAR-H Mk1",         "assault",   4 },
    { "StarhM2",       "STAR-H Mk2",         "assault",   4 },
    { "StarhM3",       "STAR-H Mk3",         "assault",   4 },  /* assumed; not on page 1 html */
    { "SrReaperM1",    "SR Reaper Mk1",      "assault",   5 },  /* Legendary */
    { "SrReaperM2",    "SR Reaper Mk2",      "assault",   5 },
    { "SrReaperM3",    "SR Reaper Mk3",      "assault",   5 },
    { "Pdw90M1",       "PDW90 Mk1",          "smg",       4 },
    { "Pdw90M2",       "PDW90 Mk2",          "smg",       4 },
    { "Pdw90M3",       "PDW90 Mk3",          "smg",       4 },
    { "ApScalarM1",    "AP Scalar Mk1",      "smg",       5 },
    { "ApScalarM2",    "AP Scalar Mk2",      "smg",       5 },
    { "ApScalarM3",    "AP Scalar Mk3",      "smg",       5 },
    { "Ordr12M1",      "ORDR-12 Mk1",        "shotgun",   4 },
    { "Ordr12M2",      "ORDR-12 Mk2",        "shotgun",   4 },
    { "Ordr12M3",      "ORDR-12 Mk3",        "shotgun",   4 },
    { "Lbr44M1",       "LBR-44 Mk1",         "pistol",    4 },
    { "Lbr44M2",       "LBR-44 Mk2",         "pistol",    4 },
    { "Drm14M1",       "DRM-14 Mk1",         "assault",   5 },
    { "Drm14M2",       "DRM-14 Mk2",         "assault",   5 },
    { "Drm14M3",       "DRM-14 Mk3",         "assault",   5 },
    { "Mc10M1",        "MC-10 Mk1",          "smg",       2 },
    { "Mc10M2",        "MC-10 Mk2",          "smg",       2 },
    { "Mc10M3",        "MC-10 Mk3",          "smg",       2 },

    /* === page 2 — filled from SDK ids, rarity TBC ===
     * Display names follow the Mk pattern observed on page 1. Rarity is
     * estimated; verify once we have the page 2 HTML. */
    { "Tag12Km1",      "TAG-12K Mk1",        "shotgun",   4 },
    { "Tag12Km2",      "TAG-12K Mk2",        "shotgun",   4 },
    { "Tag12Km3",      "TAG-12K Mk3",        "shotgun",   4 },
    { "Vulture50M1",   "Vulture .50 Mk1",    "sniper",    5 },
    { "Vulture50M2",   "Vulture .50 Mk2",    "sniper",    5 },

    /* === medical / armor held items — appear in p.weapon while using === */
    { "armor_plate_1", "Armor Plate",        "armor",     3 },
    { "ArmorPlate1",   "Armor Plate",        "armor",     3 },
    { "afak_1",        "AFAK",               "med",       3 },
    { "Afak1",         "AFAK",               "med",       3 },
    { "injector_1",    "Injector",           "med",       2 },
    { "Injector1",     "Injector",           "med",       2 },
    { "injector_2",    "Injector Mk2",       "med",       3 },
    { "Injector2",     "Injector Mk2",       "med",       3 },
    { "painkiller_1",  "Painkiller",         "med",       1 },
    { "Painkiller1",   "Painkiller",         "med",       1 },
    { "painkiller_2",  "Painkiller Mk2",     "med",       2 },
    { "Painkiller2",   "Painkiller Mk2",     "med",       2 },
};

enum { WEAPON_COUNT = sizeof(g_weapons) / sizeof(g_weapons[0]) };

/* Normalize an id: lowercase, strip underscores/hyphens/spaces/dots. So
 * "Jp7M1", "jp7_m1", "JP-7 Mk1", "jp7.m1" all become "jp7m1". */
static void normalize(const char* src, char* dst, int dst_sz) {
    int o = 0;
    for (const char* p = src; *p && o < dst_sz - 1; ++p) {
        char c = *p;
        if (c == '_' || c == '-' || c == ' ' || c == '.') continue;
        /* Strip only the 'k' in "Mk" so "Mk1" == "M1". Keep real k's. */
        if ((c == 'k' || c == 'K') && o > 0 && (dst[o-1] == 'm')) continue;
        if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
        dst[o++] = c;
    }
    dst[o] = 0;
}

/* Normalized equality. */
static int ieq(const char* a, const char* b) {
    char na[32], nb[32];
    normalize(a, na, sizeof na);
    normalize(b, nb, sizeof nb);
    int i = 0;
    while (na[i] && nb[i]) { if (na[i] != nb[i]) return 0; ++i; }
    return na[i] == 0 && nb[i] == 0;
}

/* Substring presence: is `needle` (normalized) a substring of `haystack`
 * (normalized)? Used as a fallback when exact ieq fails. */
static int inorm_contains(const char* haystack, const char* needle) {
    char nh[32], nn[32];
    normalize(haystack, nh, sizeof nh);
    normalize(needle,   nn, sizeof nn);
    if (!nh[0] || !nn[0]) return 0;
    for (int i = 0; nh[i]; ++i) {
        int j = 0;
        while (nn[j] && nh[i + j] == nn[j]) ++j;
        if (!nn[j]) return 1;
        if (!nh[i]) break;
    }
    return 0;
}

static const WEAPON_ROW* weapon_find_row(const char* raw_id) {
    if (!raw_id || !raw_id[0]) return NULL;
    for (int i = 0; i < WEAPON_COUNT; ++i) {
        if (ieq(raw_id, g_weapons[i].id))
            return &g_weapons[i];
    }
    /* Fallback: substring match. Catches on-wire ids that wrap the table id
     * with a prefix like "Weapon_Kl545M2" or a suffix like "Kl545M2_Variant". */
    for (int i = 0; i < WEAPON_COUNT; ++i) {
        if (inorm_contains(raw_id, g_weapons[i].id))
            return &g_weapons[i];
    }
    return NULL;
}

static const char* special_icon_stem(const char* raw_id) {
    static const struct { const char* norm; const char* stem; } k_special[] = {
        { "armorplate1", "armor_plate_1" },
        { "afak1",       "afak_1" },
        { "injector1",   "injector_1" },
        { "injector2",   "injector_2" },
        { "painkiller1", "painkiller_1" },
        { "painkiller2", "painkiller_2" },
    };
    char norm[40];
    normalize(raw_id, norm, sizeof norm);
    for (int i = 0; i < (int)(sizeof(k_special) / sizeof(k_special[0])); ++i) {
        if (strcmp(norm, k_special[i].norm) == 0)
            return k_special[i].stem;
    }
    return NULL;
}

/* Icon basename lookup: raw id "Dp9M1" -> "dp9_m1". Handles camelCase tier
 * suffixes ([Mm][1-3]), already-snake_case ids ("dp9_m1", "armor_plate_1"),
 * PascalCase consumable ids ("ArmorPlate1", "Injector1"), and prefixed wire
 * strings ("Weapon_Kl545M2"). */
int weapon_icon_basename(const char* raw_id, char* out, int out_sz) {
    if (!raw_id || !raw_id[0] || !out || out_sz < 4) return 0;

    const WEAPON_ROW* row = weapon_find_row(raw_id);
    const char* src = row ? row->id : raw_id;

    const char* stem = special_icon_stem(src);
    if (!stem) stem = special_icon_stem(raw_id);
    if (stem) {
        int k = 0;
        while (stem[k] && k < out_sz - 1) {
            out[k] = stem[k];
            ++k;
        }
        out[k] = 0;
        return k > 0;
    }

    int len = 0;
    while (src[len]) ++len;
    if (len < 3 || out_sz < len + 2) { out[0] = 0; return 0; }
    int tail_is_tier = (src[len-2] == 'M' || src[len-2] == 'm')
                    && (src[len-1] >= '1' && src[len-1] <= '3')
                    && src[len-3] != '_';
    int o = 0;
    for (int i = 0; i < len && o < out_sz - 1; ++i) {
        if (tail_is_tier && i == len - 2) {
            if (o + 2 >= out_sz) break;
            out[o++] = '_';
            out[o++] = 'm';
            continue;
        }
        char c = src[i];
        if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
        out[o++] = c;
    }
    out[o] = 0;
    return o > 0;
}

int weapon_lookup(const char* raw_id, const char** name_out, const char** kind_out, int* tier_out) {
    const WEAPON_ROW* row = weapon_find_row(raw_id);
    if (row) {
        if (name_out) *name_out = row->name;
        if (kind_out) *kind_out = row->kind;
        if (tier_out) *tier_out = row->tier;
        return 1;
    }
    /* Not in table. Return raw id as the display name, tier 1. */
    if (name_out) *name_out = (raw_id && raw_id[0]) ? raw_id : "";
    if (kind_out) *kind_out = "";
    if (tier_out) *tier_out = 1;
    return 0;
}

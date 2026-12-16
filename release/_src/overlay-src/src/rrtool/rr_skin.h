/*
 * rr_skin.h — Rob Run (Unity 6000.3.18f1 IL2CPP v39) Skin & Cosmetic Synchronization Engine
 * =========================================================================================
 * Standalone, zero-heap-scan deterministic skin changer supporting:
 *   1. Male & Female Outfits (CharacterBodyDescriptions / CharacterFBodyDescriptions)
 *   2. Male & Female Masks   (CharacterMaskDescriptions + visibility enforcement)
 *   3. Male & Female Bags    (CharacterBagDescriptions  + visibility enforcement)
 *   4. Keychains             (CharacterKeychainDescriptions)
 *   5. All 17 Weapons / 110 Weapon Skins (WeaponSkinDescriptions + immediate held-weapon view refresh)
 *
 * Root Causes Fixed vs. Legacy Attempts:
 *   - Uses verified Nov 20, 2026 CharacterTemporaryModel category offsets:
 *       Male:   Body=0x38, Bag=0x80, Mask=0x88, Keychain=0xA0
 *       Female: FBody=0xB0, FBag=0xE8, FMask=0xF0, FKeychain=0x120
 *   - Replaces non-existent "CustomizationLoader" lookup with deterministic traversal to
 *     CharacterCustomizationLoadingModelUpdater / CachedCharacterCustomizationLoadingModelUpdater
 *     via BattleEntitiesUpdater._entitiesViewsUpdaters[_playerEntityId] -> CompositeUpdater.
 *   - Supports dual application paths:
 *       Path A: CharacterTemporaryModel + CharacterCustomizationLoadingModelUpdater (Lobby/Customize & Match)
 *       Path B: Direct CustomizationModel (CustomizationData) + CustomizationVersionModel bump (In-Match)
 *   - Normalizes both C# property IDs ("Body2Type1Paint1", "Jp7S5", "VultureS0") and Unity Sprite _ids
 *     ("body_2_type_1_paint_1", "f_body_2_type_1_paint_1", "jp_7_s_5", "vulture_50_s_0") + O(1) static_fields
 *     offset lookup.
 *   - Verifies post-write application against SkinLoadingModel.CurrentValue snapshot and preserves pending
 *     requests when scene/context is still initializing.
 */

#ifndef RR_SKIN_H
#define RR_SKIN_H

#include <stdint.h>
#include "rr_skin_catalog.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ========================================================================= */
/* Status Codes                                                              */
/* ========================================================================= */
typedef enum rr_skin_status_e {
    RR_SKIN_STATUS_IDLE                  = 0,  /* No request queued */
    RR_SKIN_STATUS_QUEUED                = 1,  /* Request queued, waiting for next game tick */
    RR_SKIN_STATUS_PENDING_CONTEXT       = 2,  /* Waiting for player/menu models to finish loading */
    RR_SKIN_STATUS_APPLIED_LOADING       = 3,  /* Pointers & version bumped; Addressables loading mesh */
    RR_SKIN_STATUS_APPLIED_VERIFIED      = 4,  /* Verified on SkinLoadingModel.CurrentValue / weapon view */
    RR_SKIN_STATUS_ERR_ID_NOT_FOUND      = -1, /* Requested ID not found in catalog or live IL2CPP enum */
    RR_SKIN_STATUS_ERR_CATALOG_UNINIT    = -2, /* Description static class not yet initialized by IL2CPP */
    RR_SKIN_STATUS_ERR_WRITE_FAILED      = -3  /* Target model pointer readback verification failed */
} rr_skin_status_t;

/* Gender Override Mode */
typedef enum rr_skin_gender_mode_e {
    RR_SKIN_GENDER_AUTO   = -1, /* Auto-detect from local player's CharacterSexModel / CustomizationData */
    RR_SKIN_GENDER_MALE   = 0,  /* Force Male offsets (Body=0x38, Bag=0x80, Mask=0x88, Keychain=0xA0) */
    RR_SKIN_GENDER_FEMALE = 1   /* Force Female offsets (FBody=0xB0, FBag=0xE8, FMask=0xF0, FKeychain=0x120) */
} rr_skin_gender_mode_t;

/* ========================================================================= */
/* Runtime Context Snapshot (populated deterministically by rr_game / tick)  */
/* ========================================================================= */
typedef struct rr_skin_runtime_ctx_s {
    uint64_t game_assembly_base;         /* Base address of GameAssembly.dll */
    uint64_t global_model;               /* GlobalModel* */
    uint64_t battle_entities_model;      /* BattleEntitiesModel* (0 if in lobby) */
    uint64_t battle_entities_updater;    /* BattleEntitiesUpdater* (0 if in lobby) */
    uint64_t local_player_entity_model;  /* PlayerEntityModel* */
    uint64_t local_client_model;         /* CharacterClientModel* */
    uint64_t local_server_model;         /* BattleCharacterModel* */
    uint64_t local_customization_loader; /* CharacterCustomizationLoadingModelUpdater* */
    uint64_t local_weapon_view_updater;  /* CharacterSelectedWeaponViewUpdater* */
    uint64_t temporary_character_model;  /* CharacterTemporaryModel* */
} rr_skin_runtime_ctx_t;

/* ========================================================================= */
/* Public API                                                                */
/* ========================================================================= */

/*
 * Queue a character cosmetic or weapon skin change by category + ID string
 * (accepts either C# field_id like "Body2Type1Paint1"/"Jp7S5" or sprite/runtime_id
 * like "body_2_type_1_paint_1"/"f_body_2_type_1_paint_1"/"jp_7_s_5").
 */
void rr_skin_request_apply_ex(
    rr_skin_category_t category,
    const char        *skin_id,
    int                gender_mode /* rr_skin_gender_mode_t: -1=Auto, 0=Male, 1=Female */
);

/*
 * Legacy 3-argument wrapper compatible with existing neverlose_menu.cpp:
 *   category: 0 = Outfit, 1 = Mask, 2 = Bag, 3 = Keychain, 4 = Weapon
 *   gender:   0 = Male, 1 = Female (or -1 = Auto)
 *   skin_id:  field_id or sprite filename stem
 */
void rr_skin_request_apply(int category, int gender, const char *skin_id);

/*
 * Queue a weapon skin change directly by ID ("Jp7S5" or "jp_7_s_5") or static offset.
 */
void rr_skin_request_apply_weapon(const char *weapon_skin_id);

/*
 * Legacy status getter for neverlose_menu.cpp:
 *   Returns: 0 = idle/queued, 1 = applied (loading or verified), -1 = error
 */
int rr_skin_get_status(void);

/*
 * Detailed status getter and human-readable status message for UI display.
 */
rr_skin_status_t rr_skin_get_status_detail(char *out_msg, size_t out_msg_cap);

/*
 * Auto-detected local player gender: 0 = Male, 1 = Female.
 */
int rr_skin_get_local_gender(void);

/*
 * Bind or update the runtime pointer context. Any field left 0 will be
 * deterministically resolved from the available root pointers.
 */
void rr_skin_set_runtime_context(const rr_skin_runtime_ctx_t *ctx);

/*
 * Discover and dump all live IL2CPP description catalogs to
 * %LOCALAPPDATA%\RobRun\run\skin_catalog_dump.txt.
 */
void rr_skin_discover_catalog(void);

/*
 * Bitmask of categories whose IL2CPP description class is materialised right
 * now: bit N set means rr_skin_category_t value N can resolve without waiting
 * for the game to open a customization screen. Refreshed on a 1.5 s probe
 * cadence by rr_skin_on_tick().
 */
uint32_t rr_skin_get_warm_mask(void);

/*
 * Milliseconds since the current apply request was queued (0 when idle).
 * The UI uses it to show "Waiting 42 s / expect ~90 s" instead of a frozen
 * status line the user cannot interpret.
 */
uint32_t rr_skin_get_pending_ms(void);

/*
 * Force the whole warm mask to be re-probed now and flush the resolved
 * descriptor cache to disk. Safe to call from the UI thread.
 */
void rr_skin_warm_refresh_all(void);
void rr_skin_cache_flush(void);

/*
 * 1 while a request is queued or any skin is being held against the game's
 * per-frame revert. The skin worker uses it to pick a 60 ms guard cadence
 * instead of 500 ms -- at 2 Hz the revert wins and the skin flickers.
 */
int rr_skin_wants_fast_tick(void);

/*
 * Panic off. Releases every held slot and writes every remembered original
 * back, newest first. Wired to END in the overlay loop; safe to call at any
 * time from any thread.
 */
void rr_skin_stop_all(void);

/*
 * Execute per-frame skin changer synchronization. Call once per game tick.
 */
void rr_skin_on_tick(void);

/* ========================================================================= */
/* Legacy Overlay Compatibility API (for main.cpp / RR_SKIN_REQ callers)     */
/* ========================================================================= */
typedef struct {
    uint64_t gameassembly_base;
    uint64_t customization_loader;
    uint64_t temporary_character;
    uint32_t skin_typeinfo_rva;
    uint16_t category_offset;
    char     wanted_id[64];
    int32_t  pick_index;
} RR_SKIN_REQ;

typedef struct {
    uint64_t customization_loader;
    uint64_t temporary_character;
    uint64_t mask_klass;
    uint64_t outfit_klass;
    int      mask_count;
    int      outfit_count;
    char     mask_class_name[48];
    char     outfit_class_name[48];
    uint64_t loader_slot_tmp;
    uint64_t loader_slot_ver;
    uint64_t temp_mask_slot;
    uint64_t temp_outfit_slot;
    uint64_t mask_current_desc;
    uint64_t outfit_current_desc;
} RR_SKIN_DIAG;

int  rr_skin_apply(const RR_SKIN_REQ *req);
int  rr_skin_probe_catalogs(void);
void rr_skin_set_gender(int gender);
int  rr_skin_catalog_count(int category);
const char *rr_skin_catalog_class_name(int category);
void rr_skin_diag(RR_SKIN_DIAG *out);
int  rr_skin_selftest(uint64_t loader, uint64_t temp_char);

#ifdef __cplusplus
}
#endif

#endif /* RR_SKIN_H */

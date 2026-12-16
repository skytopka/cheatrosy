/*
 * rr_skin_catalog.h — Verified Dec 16, 2026 against the Dec 11, 2026 game build
 * (Unity 6000.3 IL2CPP v39). Rebuilt from GameAssembly.dll global-metadata.dat:
 *   GameAssembly.dll   8587b1e5d74321c855305d3ed38529b857e18c27912859c5d4ffc6bd349c8f7e
 *   global-metadata.dat ea19d64310eb32cf6bfe5ad39cf8796111f14000c992336a22f020eb7f6ecf95
 * TypeInfo RVAs were located through the Il2CppMetadataRegistration .data scan and
 * checked against the Dec 13 iGhaster dump; catalog static offsets were regenerated
 * from the current description classes' field-offset table.
 */
#ifndef RR_SKIN_CATALOG_H
#define RR_SKIN_CATALOG_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ========================================================================= */
/* 1. Dec 11, 2026 GameAssembly.dll TypeInfo RVAs (offline registration scan) */
/* ========================================================================= */
#define RR_RVA_GAMEMODELS_TYPEINFO                     0x081B9608ULL
#define RR_RVA_WEAPONSKINDESCRIPTIONS_TYPEINFO         0x082228D0ULL
#define RR_RVA_CHARACTERBODYDESCRIPTIONS_TYPEINFO      0x081AECE0ULL
#define RR_RVA_CHARACTERFBODYDESCRIPTIONS_TYPEINFO     0x081B6AC8ULL
#define RR_RVA_CHARACTERMASKDESCRIPTIONS_TYPEINFO      0x081BEDE0ULL
#define RR_RVA_CHARACTERBAGDESCRIPTIONS_TYPEINFO       0x081AE1C0ULL
#define RR_RVA_CHARACTERKEYCHAINDESCRIPTIONS_TYPEINFO  0x081BD310ULL
#define RR_RVA_CHARACTERBEARDDESCRIPTIONS_TYPEINFO     0x081AE4F0ULL
#define RR_RVA_CHARACTERHAIRDESCRIPTIONS_TYPEINFO      0x081B9580ULL
#define RR_RVA_CHARACTERFHAIRDESCRIPTIONS_TYPEINFO     0x081B6F90ULL
#define RR_RVA_CHARACTERHEADDESCRIPTIONS_TYPEINFO      0x081B9D68ULL
#define RR_RVA_CHARACTERFHEADDESCRIPTIONS_TYPEINFO     0x081B72C0ULL

/* ========================================================================= */
/* 2. GameModels.References Instance Field Offsets (ReadOnlyEnum<T>)         */
/* ========================================================================= */
#define RR_REF_OFF_CHARACTER_BAGS                      0x2E8U
#define RR_REF_OFF_CHARACTER_BEARDS                    0x2F0U
#define RR_REF_OFF_CHARACTER_BODIES                    0x2F8U
#define RR_REF_OFF_CHARACTER_FBODIES                   0x308U
#define RR_REF_OFF_CHARACTER_FHAIRS                    0x310U
#define RR_REF_OFF_CHARACTER_FHEADS                    0x318U
#define RR_REF_OFF_CHARACTER_HAIRS                     0x348U
#define RR_REF_OFF_CHARACTER_HEADS                     0x350U
#define RR_REF_OFF_CHARACTER_KEYCHAINS                 0x368U
#define RR_REF_OFF_CHARACTER_MASKS                     0x378U
#define RR_REF_OFF_EMOTIONS                            0x580U
#define RR_REF_OFF_TATTOOS                             0x9A0U
#define RR_REF_OFF_WEAPON_SKIN_DESCRIPTIONS            0xAE8U

/* ========================================================================= */
/* 3. CharacterTemporaryModel Field Offsets (dump.cs TypeDefIndex 12169)     */
/* ========================================================================= */
#define RR_TEMP_CHAR_OFF_IS_ACTIVE                     0x10U
#define RR_TEMP_CHAR_OFF_SKIN_CENTER_MODEL             0x18U
#define RR_TEMP_CHAR_OFF_VERSION_MODEL                 0x20U /* CharacterTemporaryVersionModel (+0x10 = int32 Version) */
#define RR_TEMP_CHAR_OFF_SEX_DATA                      0x28U
#define RR_TEMP_CHAR_OFF_BEARD_DATA                    0x30U
#define RR_TEMP_CHAR_OFF_BODY_DATA                     0x38U /* Male Outfit */
#define RR_TEMP_CHAR_OFF_HAIR_DATA                     0x40U /* Male Hair */
#define RR_TEMP_CHAR_OFF_HEAD_DATA                     0x48U /* Male Head */
#define RR_TEMP_CHAR_OFF_SKIN_COLOR_DATA               0x78U
#define RR_TEMP_CHAR_OFF_BAG_DATA                      0x80U /* Male Bag */
#define RR_TEMP_CHAR_OFF_MASK_DATA                     0x88U /* Male Mask */
#define RR_TEMP_CHAR_OFF_EYE_COLOR_DATA                0x90U
#define RR_TEMP_CHAR_OFF_MARK_DATA                     0x98U
#define RR_TEMP_CHAR_OFF_KEYCHAIN_DATA                 0xA0U /* Male Keychain */
#define RR_TEMP_CHAR_OFF_TATTOO_DATA                   0xA8U
#define RR_TEMP_CHAR_OFF_FBODY_DATA                    0xB0U /* Female Outfit */
#define RR_TEMP_CHAR_OFF_FHAIR_DATA                    0xB8U /* Female Hair */
#define RR_TEMP_CHAR_OFF_FHEAD_DATA                    0xC0U /* Female Head */
#define RR_TEMP_CHAR_OFF_FSKIN_COLOR_DATA              0xE0U
#define RR_TEMP_CHAR_OFF_FBAG_DATA                     0xE8U /* Female Bag */
#define RR_TEMP_CHAR_OFF_FMASK_DATA                    0xF0U /* Female Mask */
#define RR_TEMP_CHAR_OFF_FEYE_COLOR_DATA               0xF8U
#define RR_TEMP_CHAR_OFF_FMAKEUP_DATA                  0x100U
#define RR_TEMP_CHAR_OFF_FMARK_DATA                    0x118U
#define RR_TEMP_CHAR_OFF_FKEYCHAIN_DATA                0x120U /* Female Keychain */
#define RR_TEMP_CHAR_OFF_FTATTOO_DATA                  0x128U

/* ========================================================================= */
/* 4. CustomizationData Field Offsets (dump.cs TypeDefIndex 3168)            */
/* ========================================================================= */
#define RR_CUST_DATA_OFF_SEX                           0x20U
#define RR_CUST_DATA_OFF_BEARD                         0x28U
#define RR_CUST_DATA_OFF_BODY                          0x30U /* Male Outfit */
#define RR_CUST_DATA_OFF_HAIR                          0x38U
#define RR_CUST_DATA_OFF_HEAD                          0x40U
#define RR_CUST_DATA_OFF_BAG                           0x78U /* Male Bag */
#define RR_CUST_DATA_OFF_MASK                          0x80U /* Male Mask */
#define RR_CUST_DATA_OFF_MARK                          0x90U
#define RR_CUST_DATA_OFF_KEYCHAIN                      0x98U /* Male Keychain */
#define RR_CUST_DATA_OFF_TATTOO                        0xA0U
#define RR_CUST_DATA_OFF_FBODY                         0xB0U /* Female Outfit */
#define RR_CUST_DATA_OFF_FHAIR                         0xB8U
#define RR_CUST_DATA_OFF_FHEAD                         0xC0U
#define RR_CUST_DATA_OFF_FBAG                          0xE8U /* Female Bag */
#define RR_CUST_DATA_OFF_FMASK                         0xF0U /* Female Mask */
#define RR_CUST_DATA_OFF_FMAKEUP                       0x100U
#define RR_CUST_DATA_OFF_FMARK                         0x118U
#define RR_CUST_DATA_OFF_FKEYCHAIN                     0x120U /* Female Keychain */
#define RR_CUST_DATA_OFF_FTATTOO                       0x128U
#define RR_CUST_DATA_OFF_IS_SHOW_MASK_ENABLED          0x138U

/* ========================================================================= */
/* 5. CustomizationSnapshotModel Offsets (Post-Apply Verification)           */
/* ========================================================================= */
#define RR_SNAPSHOT_OFF_VERSION                        0x18U
#define RR_MALE_SNAP_OFF_BEARD                         0x20U
#define RR_MALE_SNAP_OFF_BODY                          0x28U
#define RR_MALE_SNAP_OFF_HAIR                          0x30U
#define RR_MALE_SNAP_OFF_HEAD                          0x38U
#define RR_MALE_SNAP_OFF_BAG                           0x70U
#define RR_MALE_SNAP_OFF_MASK                          0x78U
#define RR_MALE_SNAP_OFF_KEYCHAIN                      0x90U

#define RR_FEMALE_SNAP_OFF_FBODY                       0x20U
#define RR_FEMALE_SNAP_OFF_FHAIR                       0x28U
#define RR_FEMALE_SNAP_OFF_FHEAD                       0x30U
#define RR_FEMALE_SNAP_OFF_FBAG                        0x58U
#define RR_FEMALE_SNAP_OFF_FMASK                       0x60U
#define RR_FEMALE_SNAP_OFF_FMAKEUP                     0x70U
#define RR_FEMALE_SNAP_OFF_FMARK                       0x88U
#define RR_FEMALE_SNAP_OFF_FKEYCHAIN                   0x90U

/* ========================================================================= */
/* 6. Skin Categories & Static Catalog Entry Definition                      */
/* ========================================================================= */
typedef enum rr_skin_category_e {
    RR_SKIN_CAT_OUTFIT_MALE   = 0,
    RR_SKIN_CAT_OUTFIT_FEMALE = 1,
    RR_SKIN_CAT_MASK          = 2,
    RR_SKIN_CAT_BAG           = 3,
    RR_SKIN_CAT_KEYCHAIN      = 4,
    RR_SKIN_CAT_WEAPON        = 5,
    RR_SKIN_CAT_COUNT         = 6
} rr_skin_category_t;

typedef struct rr_skin_catalog_entry_s {
    rr_skin_category_t category;
    const char        *field_id;       /* C# static property name e.g. Body2Type1Paint1, Jp7S5 */
    const char        *runtime_id;     /* Unity _id / Sprite name e.g. body_2_type_1_paint_1, jp_7_s_5 */
    const char        *male_sprite;    /* Male PNG filename e.g. body_2_type_1_paint_1.png */
    const char        *female_sprite;  /* Female PNG filename e.g. f_body_2_type_1_paint_1.png */
    uint32_t           static_offset;  /* Offset inside <Class>Descriptions->static_fields */
    const char        *weapon_group;   /* Weapon display name e.g. JP-7, DP-9, or NULL */
    const char        *display_name;   /* Menu label e.g. Classic Sporty, Focus Paint */
    int                is_new;         /* 1 if marked NEW in Nov 20 update */
} rr_skin_catalog_entry_t;

#define RR_SKIN_CATALOG_TOTAL_COUNT 240U

static const rr_skin_catalog_entry_t g_rr_skin_catalog[RR_SKIN_CATALOG_TOTAL_COUNT] = {
    { RR_SKIN_CAT_WEAPON       , "Jp7S0"                   , "jp_7_s_0"                  , "jp_7_s_0.png"                , "jp_7_s_0.png"                  , 0x8U    , "JP-7"        , "Factory Paint"                 , 0 },
    { RR_SKIN_CAT_WEAPON       , "Jp7S1"                   , "jp_7_s_1"                  , "jp_7_s_1.png"                , "jp_7_s_1.png"                  , 0x10U   , "JP-7"        , "Run Paint"                     , 0 },
    { RR_SKIN_CAT_WEAPON       , "Jp7S2"                   , "jp_7_s_2"                  , "jp_7_s_2.png"                , "jp_7_s_2.png"                  , 0x18U   , "JP-7"        , "Desert Paint"                  , 0 },
    { RR_SKIN_CAT_WEAPON       , "Jp7S3"                   , "jp_7_s_3"                  , "jp_7_s_3.png"                , "jp_7_s_3.png"                  , 0x20U   , "JP-7"        , "Gasoline Paint"                , 0 },
    { RR_SKIN_CAT_WEAPON       , "Jp7S4"                   , "jp_7_s_4"                  , "jp_7_s_4.png"                , "jp_7_s_4.png"                  , 0x28U   , "JP-7"        , "Cutie Paint"                   , 0 },
    { RR_SKIN_CAT_WEAPON       , "Jp7S5"                   , "jp_7_s_5"                  , "jp_7_s_5.png"                , "jp_7_s_5.png"                  , 0x30U   , "JP-7"        , "Focus Paint"                   , 0 },
    { RR_SKIN_CAT_WEAPON       , "Dp9S0"                   , "dp_9_s_0"                  , "dp_9_s_0.png"                , "dp_9_s_0.png"                  , 0x38U   , "DP-9"        , "Factory Paint"                 , 0 },
    { RR_SKIN_CAT_WEAPON       , "Dp9S1"                   , "dp_9_s_1"                  , "dp_9_s_1.png"                , "dp_9_s_1.png"                  , 0x40U   , "DP-9"        , "Paint 1"                       , 0 },
    { RR_SKIN_CAT_WEAPON       , "Dp9S2"                   , "dp_9_s_2"                  , "dp_9_s_2.png"                , "dp_9_s_2.png"                  , 0x48U   , "DP-9"        , "Flame Paint"                   , 0 },
    { RR_SKIN_CAT_WEAPON       , "Dp9S3"                   , "dp_9_s_3"                  , "dp_9_s_3.png"                , "dp_9_s_3.png"                  , 0x50U   , "DP-9"        , "Paint 3"                       , 0 },
    { RR_SKIN_CAT_WEAPON       , "Dp9S4"                   , "dp_9_s_4"                  , "dp_9_s_4.png"                , "dp_9_s_4.png"                  , 0x58U   , "DP-9"        , "Paint 4"                       , 0 },
    { RR_SKIN_CAT_WEAPON       , "Dp9S5"                   , "dp_9_s_5"                  , "dp_9_s_5.png"                , "dp_9_s_5.png"                  , 0x60U   , "DP-9"        , "Prototype Paint"               , 0 },
    { RR_SKIN_CAT_WEAPON       , "Dp9S6"                   , "dp_9_s_6"                  , "dp_9_s_6.png"                , "dp_9_s_6.png"                  , 0x68U   , "DP-9"        , "Reckless Paint"                , 0 },
    { RR_SKIN_CAT_WEAPON       , "Dp9S7"                   , "dp_9_s_7"                  , "dp_9_s_7.png"                , "dp_9_s_7.png"                  , 0x70U   , "DP-9"        , "Strike Paint"                  , 0 },
    { RR_SKIN_CAT_WEAPON       , "Dp9S8"                   , "dp_9_s_8"                  , "dp_9_s_8.png"                , "dp_9_s_8.png"                  , 0x78U   , "DP-9"        , "Makarov Paint"                 , 0 },
    { RR_SKIN_CAT_WEAPON       , "Dp9S9"                   , "dp_9_s_9"                  , "dp_9_s_9.png"                , "dp_9_s_9.png"                  , 0x80U   , "DP-9"        , "DIY Paint"                     , 0 },
    { RR_SKIN_CAT_WEAPON       , "Dp9S10"                  , "dp_9_s_10"                 , "dp_9_s_10.png"               , "dp_9_s_10.png"                 , 0x88U   , "DP-9"        , "Ichigeki Paint"                , 1 },
    { RR_SKIN_CAT_WEAPON       , "Dp9S12"                  , "dp_9_s_12"                 , "dp_9_s_12.png"               , "dp_9_s_12.png"                 , 0x90U   , "DP-9"        , "Nya Paint"                     , 1 },
    { RR_SKIN_CAT_WEAPON       , "Kl545S0"                 , "kl_545_s_0"                , "kl_545_s_0.png"              , "kl_545_s_0.png"                , 0xA0U   , "KL-545"      , "Factory Paint"                 , 0 },
    { RR_SKIN_CAT_WEAPON       , "LmgS0"                   , "lmg_s_0"                   , "lmg_s_0.png"                 , "lmg_s_0.png"                   , 0xA8U   , "M249 LMG"    , "Factory Paint"                 , 0 },
    { RR_SKIN_CAT_WEAPON       , "Kl545S2"                 , "kl_545_s_2"                , "kl_545_s_2.png"              , "kl_545_s_2.png"                , 0xB0U   , "KL-545"      , "Experience Paint"              , 0 },
    { RR_SKIN_CAT_WEAPON       , "Kl545S3"                 , "kl_545_s_3"                , "kl_545_s_3.png"              , "kl_545_s_3.png"                , 0xB8U   , "KL-545"      , "Tropics Paint"                 , 0 },
    { RR_SKIN_CAT_WEAPON       , "Kl545S4"                 , "kl_545_s_4"                , "kl_545_s_4.png"              , "kl_545_s_4.png"                , 0xC0U   , "KL-545"      , "Overseer Paint"                , 0 },
    { RR_SKIN_CAT_WEAPON       , "Kl545S5"                 , "kl_545_s_5"                , "kl_545_s_5.png"              , "kl_545_s_5.png"                , 0xC8U   , "KL-545"      , "Paint 5"                       , 0 },
    { RR_SKIN_CAT_WEAPON       , "Kl545S6"                 , "kl_545_s_6"                , "kl_545_s_6.png"              , "kl_545_s_6.png"                , 0xD0U   , "KL-545"      , "Paint 6"                       , 0 },
    { RR_SKIN_CAT_WEAPON       , "Kl545S7"                 , "kl_545_s_7"                , "kl_545_s_7.png"              , "kl_545_s_7.png"                , 0xD8U   , "KL-545"      , "Paint 7"                       , 0 },
    { RR_SKIN_CAT_WEAPON       , "Kl545S8"                 , "kl_545_s_8"                , "kl_545_s_8.png"              , "kl_545_s_8.png"                , 0xE0U   , "KL-545"      , "Midas Paint"                   , 0 },
    { RR_SKIN_CAT_WEAPON       , "Kl545S9"                 , "kl_545_s_9"                , "kl_545_s_9.png"              , "kl_545_s_9.png"                , 0xE8U   , "KL-545"      , "Paint 9"                       , 0 },
    { RR_SKIN_CAT_WEAPON       , "Kl545S10"                , "kl_545_s_10"               , "kl_545_s_10.png"             , "kl_545_s_10.png"               , 0xF0U   , "KL-545"      , "Paint 10"                      , 0 },
    { RR_SKIN_CAT_WEAPON       , "Kl545S11"                , "kl_545_s_11"               , "kl_545_s_11.png"             , "kl_545_s_11.png"               , 0xF8U   , "KL-545"      , "Paint 11"                      , 0 },
    { RR_SKIN_CAT_WEAPON       , "Kl545S12"                , "kl_545_s_12"               , "kl_545_s_12.png"             , "kl_545_s_12.png"               , 0x100U   , "KL-545"      , "Chameleon Paint"               , 0 },
    { RR_SKIN_CAT_WEAPON       , "Kl545S13"                , "kl_545_s_13"               , "kl_545_s_13.png"             , "kl_545_s_13.png"               , 0x108U  , "KL-545"      , "Cuts Paint"                    , 0 },
    { RR_SKIN_CAT_WEAPON       , "Kl545S14"                , "kl_545_s_14"               , "kl_545_s_14.png"             , "kl_545_s_14.png"               , 0x110U  , "KL-545"      , "Business Paint"                , 1 },
    { RR_SKIN_CAT_WEAPON       , "Kl545S15"                , "kl_545_s_15"               , "kl_545_s_15.png"             , "kl_545_s_15.png"               , 0x118U  , "KL-545"      , "Limit Paint"                   , 1 },
    { RR_SKIN_CAT_WEAPON       , "Cb45S0"                  , "cb_45_s_0"                 , "cb_45_s_0.png"               , "cb_45_s_0.png"                 , 0x120U  , "CB45"        , "Factory Paint"                 , 0 },
    { RR_SKIN_CAT_WEAPON       , "Cb45S1"                  , "cb_45_s_1"                 , "cb_45_s_1.png"               , "cb_45_s_1.png"                 , 0x128U  , "CB45"        , "Symphony Paint"                , 0 },
    { RR_SKIN_CAT_WEAPON       , "Cb45S2"                  , "cb_45_s_2"                 , "cb_45_s_2.png"               , "cb_45_s_2.png"                 , 0x130U  , "CB45"        , "Paint 2"                       , 0 },
    { RR_SKIN_CAT_WEAPON       , "Cb45S3"                  , "cb_45_s_3"                 , "cb_45_s_3.png"               , "cb_45_s_3.png"                 , 0x138U  , "CB45"        , "Ambition Paint"                , 0 },
    { RR_SKIN_CAT_WEAPON       , "Cb45S4"                  , "cb_45_s_4"                 , "cb_45_s_4.png"               , "cb_45_s_4.png"                 , 0x140U  , "CB45"        , "Paint 4"                       , 0 },
    { RR_SKIN_CAT_WEAPON       , "Harris500S0"             , "harris_500_s_0"            , "harris_500_s_0.png"          , "harris_500_s_0.png"            , 0x148U  , "Harris 500"  , "Factory Paint"                 , 0 },
    { RR_SKIN_CAT_WEAPON       , "Harris500S1"             , "harris_500_s_1"            , "harris_500_s_1.png"          , "harris_500_s_1.png"            , 0x150U  , "Harris 500"  , "Judge Paint"                   , 0 },
    { RR_SKIN_CAT_WEAPON       , "Harris500S2"             , "harris_500_s_2"            , "harris_500_s_2.png"          , "harris_500_s_2.png"            , 0x158U  , "Harris 500"  , "Thunderstrike Paint"           , 0 },
    { RR_SKIN_CAT_WEAPON       , "Harris500S3"             , "harris_500_s_3"            , "harris_500_s_3.png"          , "harris_500_s_3.png"            , 0x160U  , "Harris 500"  , "Paint 3"                       , 0 },
    { RR_SKIN_CAT_WEAPON       , "Harris500S4"             , "harris_500_s_4"            , "harris_500_s_4.png"          , "harris_500_s_4.png"            , 0x168U  , "Harris 500"  , "Pharaoh Paint"                 , 0 },
    { RR_SKIN_CAT_WEAPON       , "Harris500S5"             , "harris_500_s_5"            , "harris_500_s_5.png"          , "harris_500_s_5.png"            , 0x170U  , "Harris 500"  , "Polaris Paint"                 , 0 },
    { RR_SKIN_CAT_WEAPON       , "Harris500S6"             , "harris_500_s_6"            , "harris_500_s_6.png"          , "harris_500_s_6.png"            , 0x178U  , "Harris 500"  , "Paws Paint"                    , 1 },
    { RR_SKIN_CAT_WEAPON       , "Rc556S0"                 , "rc_556_s_0"                , "rc_556_s_0.png"              , "rc_556_s_0.png"                , 0x180U  , "RC 5.56"     , "Factory Paint"                 , 0 },
    { RR_SKIN_CAT_WEAPON       , "Rc556S1"                 , "rc_556_s_1"                , "rc_556_s_1.png"              , "rc_556_s_1.png"                , 0x188U  , "RC 5.56"     , "Stars and Stripes Paint"       , 0 },
    { RR_SKIN_CAT_WEAPON       , "Rc556S2"                 , "rc_556_s_2"                , "rc_556_s_2.png"              , "rc_556_s_2.png"                , 0x190U  , "RC 5.56"     , "Shadow Paint"                  , 0 },
    { RR_SKIN_CAT_WEAPON       , "Rc556S3"                 , "rc_556_s_3"                , "rc_556_s_3.png"              , "rc_556_s_3.png"                , 0x198U  , "RC 5.56"     , "Paint 3"                       , 0 },
    { RR_SKIN_CAT_WEAPON       , "Rc556S4"                 , "rc_556_s_4"                , "rc_556_s_4.png"              , "rc_556_s_4.png"                , 0x1A0U  , "RC 5.56"     , "Paint 4"                       , 0 },
    { RR_SKIN_CAT_WEAPON       , "Rc556S5"                 , "rc_556_s_5"                , "rc_556_s_5.png"              , "rc_556_s_5.png"                , 0x1A8U  , "RC 5.56"     , "Arrow Paint"                   , 0 },
    { RR_SKIN_CAT_WEAPON       , "Rc556S7"                 , "rc_556_s_7"                , "rc_556_s_7.png"              , "rc_556_s_7.png"                , 0x1B0U  , "RC 5.56"     , "Paint 7"                       , 0 },
    { RR_SKIN_CAT_WEAPON       , "Rc556S6"                 , "rc_556_s_6"                , "rc_556_s_6.png"              , "rc_556_s_6.png"                , 0x1B8U  , "RC 5.56"     , "Paint 6"                       , 0 },
    { RR_SKIN_CAT_WEAPON       , "Rc556S8"                 , "rc_556_s_8"                , "rc_556_s_8.png"              , "rc_556_s_8.png"                , 0x1C0U  , "RC 5.56"     , "Acid Paint"                    , 0 },
    { RR_SKIN_CAT_WEAPON       , "StarhS0"                 , "starh_s_0"                 , "starh_s_0.png"               , "starh_s_0.png"                 , 0x1C8U  , "Star-H"      , "Factory Paint"                 , 0 },
    { RR_SKIN_CAT_WEAPON       , "SrReaperS0"              , "sr_reaper_s_0"             , "sr_reaper_s_0.png"           , "sr_reaper_s_0.png"             , 0x1D0U  , "SR Reaper"   , "Factory Paint"                 , 0 },
    { RR_SKIN_CAT_WEAPON       , "SrReaperS1"              , "sr_reaper_s_1"             , "sr_reaper_s_1.png"           , "sr_reaper_s_1.png"             , 0x1D8U  , "SR Reaper"   , "Paint 1"                       , 0 },
    { RR_SKIN_CAT_WEAPON       , "SrReaperS2"              , "sr_reaper_s_2"             , "sr_reaper_s_2.png"           , "sr_reaper_s_2.png"             , 0x1E0U  , "SR Reaper"   , "Paint 2"                       , 0 },
    { RR_SKIN_CAT_WEAPON       , "SrReaperS3"              , "sr_reaper_s_3"             , "sr_reaper_s_3.png"           , "sr_reaper_s_3.png"             , 0x1E8U  , "SR Reaper"   , "Paint 3"                       , 0 },
    { RR_SKIN_CAT_WEAPON       , "SrReaperS4"              , "sr_reaper_s_4"             , "sr_reaper_s_4.png"           , "sr_reaper_s_4.png"             , 0x1F0U  , "SR Reaper"   , "Endurance Paint"               , 0 },
    { RR_SKIN_CAT_WEAPON       , "SrReaperS5"              , "sr_reaper_s_5"             , "sr_reaper_s_5.png"           , "sr_reaper_s_5.png"             , 0x1F8U  , "SR Reaper"   , "Paint 5"                       , 0 },
    { RR_SKIN_CAT_WEAPON       , "SrReaperS6"              , "sr_reaper_s_6"             , "sr_reaper_s_6.png"           , "sr_reaper_s_6.png"             , 0x200U  , "SR Reaper"   , "Paint 6"                       , 0 },
    { RR_SKIN_CAT_WEAPON       , "SrReaperS7"              , "sr_reaper_s_7"             , "sr_reaper_s_7.png"           , "sr_reaper_s_7.png"             , 0x208U  , "SR Reaper"   , "Threshold Paint"               , 1 },
    { RR_SKIN_CAT_WEAPON       , "Pdw90S0"                 , "pdw_90_s_0"                , "pdw_90_s_0.png"              , "pdw_90_s_0.png"                , 0x218U  , "PDW90"       , "Factory Paint"                 , 0 },
    { RR_SKIN_CAT_WEAPON       , "Pdw90S1"                 , "pdw_90_s_1"                , "pdw_90_s_1.png"              , "pdw_90_s_1.png"                , 0x220U  , "PDW90"       , "Rhyme Paint"                   , 0 },
    { RR_SKIN_CAT_WEAPON       , "Pdw90S2"                 , "pdw_90_s_2"                , "pdw_90_s_2.png"              , "pdw_90_s_2.png"                , 0x228U  , "PDW90"       , "Stealth Paint"                 , 0 },
    { RR_SKIN_CAT_WEAPON       , "Pdw90S3"                 , "pdw_90_s_3"                , "pdw_90_s_3.png"              , "pdw_90_s_3.png"                , 0x230U  , "PDW90"       , "Paint 3"                       , 0 },
    { RR_SKIN_CAT_WEAPON       , "Pdw90S4"                 , "pdw_90_s_4"                , "pdw_90_s_4.png"              , "pdw_90_s_4.png"                , 0x238U  , "PDW90"       , "Paint 4"                       , 0 },
    { RR_SKIN_CAT_WEAPON       , "Pdw90S5"                 , "pdw_90_s_5"                , "pdw_90_s_5.png"              , "pdw_90_s_5.png"                , 0x240U  , "PDW90"       , "Mineral Paint"                 , 0 },
    { RR_SKIN_CAT_WEAPON       , "Pdw90S6"                 , "pdw_90_s_6"                , "pdw_90_s_6.png"              , "pdw_90_s_6.png"                , 0x248U  , "PDW90"       , "Paint 6"                       , 0 },
    { RR_SKIN_CAT_WEAPON       , "Pdw90S7"                 , "pdw_90_s_7"                , "pdw_90_s_7.png"              , "pdw_90_s_7.png"                , 0x250U  , "PDW90"       , "Mirage Paint"                  , 0 },
    { RR_SKIN_CAT_WEAPON       , "ApScalarS0"              , "ap_scalar_s_0"             , "ap_scalar_s_0.png"           , "ap_scalar_s_0.png"             , 0x258U  , "AP Scalar"   , "Factory Paint"                 , 0 },
    { RR_SKIN_CAT_WEAPON       , "ApScalarS1"              , "ap_scalar_s_1"             , "ap_scalar_s_1.png"           , "ap_scalar_s_1.png"             , 0x260U  , "AP Scalar"   , "Predator Paint"                , 0 },
    { RR_SKIN_CAT_WEAPON       , "ApScalarS2"              , "ap_scalar_s_2"             , "ap_scalar_s_2.png"           , "ap_scalar_s_2.png"             , 0x268U  , "AP Scalar"   , "Era Paint"                     , 0 },
    { RR_SKIN_CAT_WEAPON       , "ApScalarS3"              , "ap_scalar_s_3"             , "ap_scalar_s_3.png"           , "ap_scalar_s_3.png"             , 0x270U  , "AP Scalar"   , "Paint 3"                       , 0 },
    { RR_SKIN_CAT_WEAPON       , "Ordr12S0"                , "ordr_12_s_0"               , "ordr_12_s_0.png"             , "ordr_12_s_0.png"               , 0x278U  , "ORDR-12"     , "Factory Paint"                 , 0 },
    { RR_SKIN_CAT_WEAPON       , "Lbr44S0"                 , "lbr_44_s_0"                , "lbr_44_s_0.png"              , "lbr_44_s_0.png"                , 0x280U  , "LBR44"       , "Factory Paint"                 , 0 },
    { RR_SKIN_CAT_WEAPON       , "Lbr44S1"                 , "lbr_44_s_1"                , "lbr_44_s_1.png"              , "lbr_44_s_1.png"                , 0x288U  , "LBR44"       , "Atonement Paint"               , 0 },
    { RR_SKIN_CAT_WEAPON       , "Lbr44S2"                 , "lbr_44_s_2"                , "lbr_44_s_2.png"              , "lbr_44_s_2.png"                , 0x290U  , "LBR44"       , "Paint 2"                       , 0 },
    { RR_SKIN_CAT_WEAPON       , "Lbr44S3"                 , "lbr_44_s_3"                , "lbr_44_s_3.png"              , "lbr_44_s_3.png"                , 0x298U  , "LBR44"       , "Western Paint"                 , 0 },
    { RR_SKIN_CAT_WEAPON       , "Tag12Ks0"                , "tag_12k_s_0"               , "tag_12k_s_0.png"             , "tag_12k_s_0.png"               , 0x2A0U  , "TAG-12k"     , "Factory Paint"                 , 0 },
    { RR_SKIN_CAT_WEAPON       , "Tag12Ks1"                , "tag_12k_s_1"               , "tag_12k_s_1.png"             , "tag_12k_s_1.png"               , 0x2A8U  , "TAG-12k"     , "Toxic Paint"                   , 0 },
    { RR_SKIN_CAT_WEAPON       , "Tag12Ks2"                , "tag_12k_s_2"               , "tag_12k_s_2.png"             , "tag_12k_s_2.png"               , 0x2B0U  , "TAG-12k"     , "Pathogen Paint"                , 0 },
    { RR_SKIN_CAT_WEAPON       , "Tag12Ks3"                , "tag_12k_s_3"               , "tag_12k_s_3.png"             , "tag_12k_s_3.png"               , 0x2B8U  , "TAG-12k"     , "Paint 3"                       , 0 },
    { RR_SKIN_CAT_WEAPON       , "Tag12Ks4"                , "tag_12k_s_4"               , "tag_12k_s_4.png"             , "tag_12k_s_4.png"               , 0x2C0U  , "TAG-12k"     , "Paint 4"                       , 0 },
    { RR_SKIN_CAT_WEAPON       , "Tag12Ks5"                , "tag_12k_s_5"               , "tag_12k_s_5.png"             , "tag_12k_s_5.png"               , 0x2C8U  , "TAG-12k"     , "Quick Sand Paint"              , 0 },
    { RR_SKIN_CAT_WEAPON       , "Tag12Ks6"                , "tag_12k_s_6"               , "tag_12k_s_6.png"             , "tag_12k_s_6.png"               , 0x2D0U  , "TAG-12k"     , "Agent Paint"                   , 0 },
    { RR_SKIN_CAT_WEAPON       , "Tag12Ks7"                , "tag_12k_s_7"               , "tag_12k_s_7.png"             , "tag_12k_s_7.png"               , 0x2D8U  , "TAG-12k"     , "Paint 7"                       , 0 },
    { RR_SKIN_CAT_WEAPON       , "Tag12Ks8"                , "tag_12k_s_8"               , "tag_12k_s_8.png"             , "tag_12k_s_8.png"               , 0x2E0U  , "TAG-12k"     , "Paint 8"                       , 0 },
    { RR_SKIN_CAT_WEAPON       , "Drm14S0"                 , "drm_14_s_0"                , "drm_14_s_0.png"              , "drm_14_s_0.png"                , 0x2E8U  , "DRM-14"      , "Factory Paint"                 , 0 },
    { RR_SKIN_CAT_WEAPON       , "Drm14S1"                 , "drm_14_s_1"                , "drm_14_s_1.png"              , "drm_14_s_1.png"                , 0x2F0U  , "DRM-14"      , "Paint 1"                       , 0 },
    { RR_SKIN_CAT_WEAPON       , "Drm14S2"                 , "drm_14_s_2"                , "drm_14_s_2.png"              , "drm_14_s_2.png"                , 0x2F8U  , "DRM-14"      , "Cobra Paint"                   , 0 },
    { RR_SKIN_CAT_WEAPON       , "Drm14S3"                 , "drm_14_s_3"                , "drm_14_s_3.png"              , "drm_14_s_3.png"                , 0x300U  , "DRM-14"      , "Paint 3"                       , 0 },
    { RR_SKIN_CAT_WEAPON       , "Drm14S4"                 , "drm_14_s_4"                , "drm_14_s_4.png"              , "drm_14_s_4.png"                , 0x308U  , "DRM-14"      , "Wolf Den Paint"                , 0 },
    { RR_SKIN_CAT_WEAPON       , "Drm14S5"                 , "drm_14_s_5"                , "drm_14_s_5.png"              , "drm_14_s_5.png"                , 0x310U  , "DRM-14"      , "Paint 5"                       , 0 },
    { RR_SKIN_CAT_WEAPON       , "Drm14S6"                 , "drm_14_s_6"                , "drm_14_s_6.png"              , "drm_14_s_6.png"                , 0x318U  , "DRM-14"      , "Garage Paint"                  , 0 },
    { RR_SKIN_CAT_WEAPON       , "Mc10S0"                  , "mc_10_s_0"                 , "mc_10_s_0.png"               , "mc_10_s_0.png"                 , 0x320U  , "MC-10"       , "Factory Paint"                 , 0 },
    { RR_SKIN_CAT_WEAPON       , "Mc10S1"                  , "mc_10_s_1"                 , "mc_10_s_1.png"               , "mc_10_s_1.png"                 , 0x328U  , "MC-10"       , "Paint 1"                       , 0 },
    { RR_SKIN_CAT_WEAPON       , "Mc10S2"                  , "mc_10_s_2"                 , "mc_10_s_2.png"               , "mc_10_s_2.png"                 , 0x330U  , "MC-10"       , "Paint 2"                       , 0 },
    { RR_SKIN_CAT_WEAPON       , "Mc10S3"                  , "mc_10_s_3"                 , "mc_10_s_3.png"               , "mc_10_s_3.png"                 , 0x338U  , "MC-10"       , "Flash Paint"                   , 0 },
    { RR_SKIN_CAT_WEAPON       , "Mc10S4"                  , "mc_10_s_4"                 , "mc_10_s_4.png"               , "mc_10_s_4.png"                 , 0x340U  , "MC-10"       , "Paint 4"                       , 0 },
    { RR_SKIN_CAT_WEAPON       , "Mc10S5"                  , "mc_10_s_5"                 , "mc_10_s_5.png"               , "mc_10_s_5.png"                 , 0x348U  , "MC-10"       , "Paint 5"                       , 0 },
    { RR_SKIN_CAT_WEAPON       , "Mc10S6"                  , "mc_10_s_6"                 , "mc_10_s_6.png"               , "mc_10_s_6.png"                 , 0x350U  , "MC-10"       , "Prism Paint"                   , 0 },
    { RR_SKIN_CAT_WEAPON       , "Mc10S7"                  , "mc_10_s_7"                 , "mc_10_s_7.png"               , "mc_10_s_7.png"                 , 0x358U  , "MC-10"       , "Pungent Paint"                 , 0 },
    { RR_SKIN_CAT_WEAPON       , "Mc10S8"                  , "mc_10_s_8"                 , "mc_10_s_8.png"               , "mc_10_s_8.png"                 , 0x360U  , "MC-10"       , "Rensha Paint"                  , 1 },
    { RR_SKIN_CAT_WEAPON       , "Mc10S9"                  , "mc_10_s_9"                 , "mc_10_s_9.png"               , "mc_10_s_9.png"                 , 0x368U  , "MC-10"       , "Paint 9"                       , 1 },
    { RR_SKIN_CAT_WEAPON       , "VultureS0"               , "vulture_50_s_0"            , "vulture_50_s_0.png"          , "vulture_50_s_0.png"            , 0x378U  , "Vulture 50"  , "Factory Paint"                 , 0 },
    { RR_SKIN_CAT_WEAPON       , "VultureS3"               , "vulture_50_s_3"            , "vulture_50_s_3.png"          , "vulture_50_s_3.png"            , 0x380U  , "Vulture 50"  , "Laguna Paint"                  , 0 },
    { RR_SKIN_CAT_OUTFIT_MALE  , "Body2Type1Paint1"        , "body_2_type_1_paint_1"     , "body_2_type_1_paint_1.png"   , "body_2_type_1_paint_1.png"     , 0x8U    , NULL          , "Classic Sporty"                , 0 },
    { RR_SKIN_CAT_OUTFIT_MALE  , "Body2Type1Paint2"        , "body_2_type_1_paint_2"     , "body_2_type_1_paint_2.png"   , "body_2_type_1_paint_2.png"     , 0x10U   , NULL          , "Bucks Sporty"                  , 0 },
    { RR_SKIN_CAT_OUTFIT_MALE  , "Body2Type1Paint3"        , "body_2_type_1_paint_3"     , "body_2_type_1_paint_3.png"   , "body_2_type_1_paint_3.png"     , 0x18U   , NULL          , "Rust Sporty"                   , 0 },
    { RR_SKIN_CAT_OUTFIT_MALE  , "Body2Type1Paint4"        , "body_2_type_1_paint_4"     , "body_2_type_1_paint_4.png"   , "body_2_type_1_paint_4.png"     , 0x20U   , NULL          , "Smoke Sporty"                  , 0 },
    { RR_SKIN_CAT_OUTFIT_MALE  , "Body3Type1Paint2"        , "body_3_type_1_paint_2"     , "body_3_type_1_paint_2.png"   , "body_3_type_1_paint_2.png"     , 0x30U   , NULL          , "AKINA Sporty"                  , 0 },
    { RR_SKIN_CAT_OUTFIT_MALE  , "Body3Type1Paint3"        , "body_3_type_1_paint_3"     , "body_3_type_1_paint_3.png"   , "body_3_type_1_paint_3.png"     , 0x38U   , NULL          , "Wolf Sporty"                   , 0 },
    { RR_SKIN_CAT_OUTFIT_MALE  , "Body3Type1Paint4"        , "body_3_type_1_paint_4"     , "body_3_type_1_paint_4.png"   , "body_3_type_1_paint_4.png"     , 0x40U   , NULL          , "Energy Sporty"                 , 0 },
    { RR_SKIN_CAT_OUTFIT_MALE  , "Body5Type1Paint1"        , "body_5_type_1_paint_1"     , "body_5_type_1_paint_1.png"   , "body_5_type_1_paint_1.png"     , 0x48U   , NULL          , "New Chapter"                   , 0 },
    { RR_SKIN_CAT_OUTFIT_MALE  , "Body12Type1Paint1"       , "body_12_type_1_paint_1"    , "body_12_type_1_paint_1.png"  , "body_12_type_1_paint_1.png"    , 0x118U  , NULL          , "Apex"                          , 0 },
    { RR_SKIN_CAT_OUTFIT_MALE  , "Body16Type1Paint1"       , "body_16_type_1_paint_1"    , "body_16_type_1_paint_1.png"  , "body_16_type_1_paint_1.png"    , 0x168U  , NULL          , "Hornet Cook"                   , 0 },
    { RR_SKIN_CAT_OUTFIT_MALE  , "Body16Type1Paint2"       , "body_16_type_1_paint_2"    , "body_16_type_1_paint_2.png"  , "body_16_type_1_paint_2.png"    , 0x170U  , NULL          , "Sky Cook"                      , 0 },
    { RR_SKIN_CAT_OUTFIT_MALE  , "Body16Type1Paint3"       , "body_16_type_1_paint_3"    , "body_16_type_1_paint_3.png"  , "body_16_type_1_paint_3.png"    , 0x178U  , NULL          , "Sea Cook"                      , 0 },
    { RR_SKIN_CAT_OUTFIT_MALE  , "Body18Type1Paint1"       , "body_18_type_1_paint_1"    , "body_18_type_1_paint_1.png"  , "body_18_type_1_paint_1.png"    , 0x190U  , NULL          , "Noise Street"                  , 0 },
    { RR_SKIN_CAT_OUTFIT_MALE  , "Body18Type1Paint2"       , "body_18_type_1_paint_2"    , "body_18_type_1_paint_2.png"  , "body_18_type_1_paint_2.png"    , 0x198U  , NULL          , "Tone Street"                   , 0 },
    { RR_SKIN_CAT_OUTFIT_MALE  , "Body18Type1Paint3"       , "body_18_type_1_paint_3"    , "body_18_type_1_paint_3.png"  , "body_18_type_1_paint_3.png"    , 0x1A0U  , NULL          , "Heat Street"                   , 0 },
    { RR_SKIN_CAT_OUTFIT_MALE  , "Body18Type1Paint4"       , "body_18_type_1_paint_4"    , "body_18_type_1_paint_4.png"  , "body_18_type_1_paint_4.png"    , 0x1A8U  , NULL          , "Angle Street"                  , 0 },
    { RR_SKIN_CAT_OUTFIT_MALE  , "Body19Type1Paint1"       , "body_19_type_1_paint_1"    , "body_19_type_1_paint_1.png"  , "body_19_type_1_paint_1.png"    , 0x1B0U  , NULL          , "Shadow Freedom"                , 0 },
    { RR_SKIN_CAT_OUTFIT_MALE  , "Body19Type1Paint2"       , "body_19_type_1_paint_2"    , "body_19_type_1_paint_2.png"  , "body_19_type_1_paint_2.png"    , 0x1B8U  , NULL          , "Hail Freedom"                  , 0 },
    { RR_SKIN_CAT_OUTFIT_MALE  , "Body22Type2Paint2"       , "body_22_type_2_paint_2"    , "body_22_type_2_paint_2.png"  , "body_22_type_2_paint_2.png"    , 0x1F0U  , NULL          , "Outfit 22 - V3"                , 1 },
    { RR_SKIN_CAT_OUTFIT_MALE  , "Body24Type1Paint1"       , "body_24_type_1_paint_1"    , "body_24_type_1_paint_1.png"  , "body_24_type_1_paint_1.png"    , 0x210U  , NULL          , "Farmer Country"                , 0 },
    { RR_SKIN_CAT_OUTFIT_MALE  , "Body24Type1Paint2"       , "body_24_type_1_paint_2"    , "body_24_type_1_paint_2.png"  , "body_24_type_1_paint_2.png"    , 0x218U  , NULL          , "Hunter Country"                , 0 },
    { RR_SKIN_CAT_OUTFIT_MALE  , "Body24Type1Paint3"       , "body_24_type_1_paint_3"    , "body_24_type_1_paint_3.png"  , "body_24_type_1_paint_3.png"    , 0x220U  , NULL          , "Lumberjack Country"            , 0 },
    { RR_SKIN_CAT_OUTFIT_MALE  , "Body28Type1Paint1"       , "body_28_type_1_paint_1"    , "body_28_type_1_paint_1.png"  , "body_28_type_1_paint_1.png"    , 0x248U  , NULL          , "Sinner"                        , 0 },
    { RR_SKIN_CAT_OUTFIT_MALE  , "Body30Type1Paint1"       , "body_30_type_1_paint_1"    , "body_30_type_1_paint_1.png"  , "body_30_type_1_paint_1.png"    , 0x258U  , NULL          , "Snow Cartel"                   , 0 },
    { RR_SKIN_CAT_OUTFIT_MALE  , "Body30Type1Paint2"       , "body_30_type_1_paint_2"    , "body_30_type_1_paint_2.png"  , "body_30_type_1_paint_2.png"    , 0x260U  , NULL          , "Sea Cartel"                    , 0 },
    { RR_SKIN_CAT_OUTFIT_MALE  , "Body31Type1Paint1"       , "body_31_type_1_paint_1"    , "body_31_type_1_paint_1.png"  , "body_31_type_1_paint_1.png"    , 0x268U  , NULL          , "Drive Retreat"                 , 0 },
    { RR_SKIN_CAT_OUTFIT_MALE  , "Body31Type2Paint1"       , "body_31_type_2_paint_1"    , "body_31_type_2_paint_1.png"  , "body_31_type_2_paint_1.png"    , 0x270U  , NULL          , "Style Retreat"                 , 0 },
    { RR_SKIN_CAT_OUTFIT_MALE  , "Body33Type2Paint1"       , "body_33_type_2_paint_1"    , "body_33_type_2_paint_1.png"  , "body_33_type_2_paint_1.png"    , 0x288U  , NULL          , "Power"                         , 0 },
    { RR_SKIN_CAT_OUTFIT_MALE  , "Body42Type1Paint1"       , "body_42_type_1_paint_1"    , "body_42_type_1_paint_1.png"  , "body_42_type_1_paint_1.png"    , 0x2B8U  , NULL          , "Sports Jacket"                 , 0 },
    { RR_SKIN_CAT_OUTFIT_MALE  , "Body42Type1Paint2"       , "body_42_type_1_paint_2"    , "body_42_type_1_paint_2.png"  , "body_42_type_1_paint_2.png"    , 0x2C8U  , NULL          , "Black Sports Jacket"           , 0 },
    { RR_SKIN_CAT_OUTFIT_MALE  , "Body42Type1Paint3"       , "body_42_type_1_paint_3"    , "body_42_type_1_paint_3.png"  , "body_42_type_1_paint_3.png"    , 0x2C0U  , NULL          , "Blue Sports Jacket"            , 0 },
    { RR_SKIN_CAT_OUTFIT_MALE  , "Body46Type1Paint1"       , "body_46_type_1_paint_1"    , "body_46_type_1_paint_1.png"  , "body_46_type_1_paint_1.png"    , 0x2D0U  , NULL          , "Outfit 46"                     , 0 },
    { RR_SKIN_CAT_OUTFIT_FEMALE, "Body2Type1Paint1"        , "f_body_2_type_1_paint_1"   , "body_2_type_1_paint_1.png"   , "f_body_2_type_1_paint_1.png"   , 0x8U    , NULL          , "Classic Sporty"                , 0 },
    { RR_SKIN_CAT_OUTFIT_FEMALE, "Body2Type1Paint2"        , "f_body_2_type_1_paint_2"   , "body_2_type_1_paint_2.png"   , "f_body_2_type_1_paint_2.png"   , 0x10U   , NULL          , "Bucks Sporty"                  , 0 },
    { RR_SKIN_CAT_OUTFIT_FEMALE, "Body2Type1Paint3"        , "f_body_2_type_1_paint_3"   , "body_2_type_1_paint_3.png"   , "f_body_2_type_1_paint_3.png"   , 0x18U   , NULL          , "Rust Sporty"                   , 0 },
    { RR_SKIN_CAT_OUTFIT_FEMALE, "Body2Type1Paint4"        , "f_body_2_type_1_paint_4"   , "body_2_type_1_paint_4.png"   , "f_body_2_type_1_paint_4.png"   , 0x20U   , NULL          , "Smoke Sporty"                  , 0 },
    { RR_SKIN_CAT_OUTFIT_FEMALE, "Body3Type2Paint1"        , "f_body_3_type_2_paint_1"   , "body_3_type_2_paint_1.png"   , "f_body_3_type_2_paint_1.png"   , 0x30U   , NULL          , "Outfit 3 - V2"                 , 0 },
    { RR_SKIN_CAT_OUTFIT_FEMALE, "Body3Type2Paint2"        , "f_body_3_type_2_paint_2"   , "body_3_type_2_paint_2.png"   , "f_body_3_type_2_paint_2.png"   , 0x38U   , NULL          , "Outfit 3 - V3"                 , 0 },
    { RR_SKIN_CAT_OUTFIT_FEMALE, "Body3Type2Paint3"        , "f_body_3_type_2_paint_3"   , "body_3_type_2_paint_3.png"   , "f_body_3_type_2_paint_3.png"   , 0x40U   , NULL          , "Outfit 3 - V4"                 , 0 },
    { RR_SKIN_CAT_OUTFIT_FEMALE, "Body5Type1Paint1"        , "f_body_5_type_1_paint_1"   , "body_5_type_1_paint_1.png"   , "f_body_5_type_1_paint_1.png"   , 0x50U   , NULL          , "New Chapter"                   , 0 },
    { RR_SKIN_CAT_OUTFIT_FEMALE, "Body16Type1Paint1"       , "f_body_16_type_1_paint_1"  , "body_16_type_1_paint_1.png"  , "f_body_16_type_1_paint_1.png"  , 0x118U  , NULL          , "Hornet Cook"                   , 0 },
    { RR_SKIN_CAT_OUTFIT_FEMALE, "Body16Type1Paint2"       , "f_body_16_type_1_paint_2"  , "body_16_type_1_paint_2.png"  , "f_body_16_type_1_paint_2.png"  , 0x120U  , NULL          , "Sky Cook"                      , 0 },
    { RR_SKIN_CAT_OUTFIT_FEMALE, "Body16Type1Paint3"       , "f_body_16_type_1_paint_3"  , "body_16_type_1_paint_3.png"  , "f_body_16_type_1_paint_3.png"  , 0x128U  , NULL          , "Sea Cook"                      , 0 },
    { RR_SKIN_CAT_OUTFIT_FEMALE, "Body18Type1Paint1"       , "f_body_18_type_1_paint_1"  , "body_18_type_1_paint_1.png"  , "f_body_18_type_1_paint_1.png"  , 0x138U  , NULL          , "1997 Street"                   , 0 },
    { RR_SKIN_CAT_OUTFIT_FEMALE, "Body18Type1Paint2"       , "f_body_18_type_1_paint_2"  , "body_18_type_1_paint_2.png"  , "f_body_18_type_1_paint_2.png"  , 0x140U  , NULL          , "Khaki Street"                  , 0 },
    { RR_SKIN_CAT_OUTFIT_FEMALE, "Body18Type1Paint3"       , "f_body_18_type_1_paint_3"  , "body_18_type_1_paint_3.png"  , "f_body_18_type_1_paint_3.png"  , 0x148U  , NULL          , "Wasp Street"                   , 0 },
    { RR_SKIN_CAT_OUTFIT_FEMALE, "Body18Type1Paint4"       , "f_body_18_type_1_paint_4"  , "body_18_type_1_paint_4.png"  , "f_body_18_type_1_paint_4.png"  , 0x150U  , NULL          , "INSTINCT Street"               , 0 },
    { RR_SKIN_CAT_OUTFIT_FEMALE, "Body19Type1Paint1"       , "f_body_19_type_1_paint_1"  , "body_19_type_1_paint_1.png"  , "f_body_19_type_1_paint_1.png"  , 0x158U  , NULL          , "Shadow Freedom"                , 0 },
    { RR_SKIN_CAT_OUTFIT_FEMALE, "Body19Type2Paint2"       , "f_body_19_type_2_paint_2"  , "body_19_type_2_paint_2.png"  , "f_body_19_type_2_paint_2.png"  , 0x168U  , NULL          , "Storm Freedom"                 , 0 },
    { RR_SKIN_CAT_OUTFIT_FEMALE, "Body22Type2Paint1"       , "f_body_22_type_2_paint_1"  , "body_22_type_2_paint_1.png"  , "f_body_22_type_2_paint_1.png"  , 0x198U  , NULL          , "SPARTA Athlete"                , 0 },
    { RR_SKIN_CAT_OUTFIT_FEMALE, "Body24Type1Paint1"       , "f_body_24_type_1_paint_1"  , "body_24_type_1_paint_1.png"  , "f_body_24_type_1_paint_1.png"  , 0x1B0U  , NULL          , "Farmer Country"                , 0 },
    { RR_SKIN_CAT_OUTFIT_FEMALE, "Body24Type1Paint2"       , "f_body_24_type_1_paint_2"  , "body_24_type_1_paint_2.png"  , "f_body_24_type_1_paint_2.png"  , 0x1B8U  , NULL          , "Hunter Country"                , 0 },
    { RR_SKIN_CAT_OUTFIT_FEMALE, "Body24Type1Paint3"       , "f_body_24_type_1_paint_3"  , "body_24_type_1_paint_3.png"  , "f_body_24_type_1_paint_3.png"  , 0x1C0U  , NULL          , "Lumberjack Country"            , 0 },
    { RR_SKIN_CAT_OUTFIT_FEMALE, "Body28Type1Paint1"       , "f_body_28_type_1_paint_1"  , "body_28_type_1_paint_1.png"  , "f_body_28_type_1_paint_1.png"  , 0x1E8U  , NULL          , "Sinner"                        , 0 },
    { RR_SKIN_CAT_OUTFIT_FEMALE, "Body30Type1Paint1"       , "f_body_30_type_1_paint_1"  , "body_30_type_1_paint_1.png"  , "f_body_30_type_1_paint_1.png"  , 0x1F8U  , NULL          , "Snow Cartel"                   , 0 },
    { RR_SKIN_CAT_OUTFIT_FEMALE, "Body30Type1Paint2"       , "f_body_30_type_1_paint_2"  , "body_30_type_1_paint_2.png"  , "f_body_30_type_1_paint_2.png"  , 0x200U  , NULL          , "Sea Cartel"                    , 0 },
    { RR_SKIN_CAT_OUTFIT_FEMALE, "Body31Type1Paint1"       , "f_body_31_type_1_paint_1"  , "body_31_type_1_paint_1.png"  , "f_body_31_type_1_paint_1.png"  , 0x208U  , NULL          , "Drive Retreat"                 , 0 },
    { RR_SKIN_CAT_OUTFIT_FEMALE, "Body31Type2Paint1"       , "f_body_31_type_2_paint_1"  , "body_31_type_2_paint_1.png"  , "f_body_31_type_2_paint_1.png"  , 0x210U  , NULL          , "Style Retreat"                 , 0 },
    { RR_SKIN_CAT_OUTFIT_FEMALE, "Body33Type2Paint1"       , "f_body_33_type_2_paint_1"  , "body_33_type_2_paint_1.png"  , "f_body_33_type_2_paint_1.png"  , 0x228U  , NULL          , "Power"                         , 0 },
    { RR_SKIN_CAT_OUTFIT_FEMALE, "Body35Type1Paint1"       , "f_body_35_type_1_paint_1"  , "body_35_type_1_paint_1.png"  , "f_body_35_type_1_paint_1.png"  , 0x250U  , NULL          , "Raid"                          , 0 },
    { RR_SKIN_CAT_OUTFIT_FEMALE, "Body42Type1Paint1"       , "f_body_42_type_1_paint_1"  , "body_42_type_1_paint_1.png"  , "f_body_42_type_1_paint_1.png"  , 0x270U  , NULL          , "Sports Jacket"                 , 0 },
    { RR_SKIN_CAT_OUTFIT_FEMALE, "Body42Type1Paint2"       , "f_body_42_type_1_paint_2"  , "body_42_type_1_paint_2.png"  , "f_body_42_type_1_paint_2.png"  , 0x278U  , NULL          , "Black Sports Jacket"           , 0 },
    { RR_SKIN_CAT_OUTFIT_FEMALE, "Body42Type1Paint3"       , "f_body_42_type_1_paint_3"  , "body_42_type_1_paint_3.png"  , "f_body_42_type_1_paint_3.png"  , 0x280U  , NULL          , "Blue Sports Jacket"            , 0 },
    { RR_SKIN_CAT_OUTFIT_FEMALE, "Body47Type1Paint1"       , "f_body_47_type_1_paint_1"  , "body_47_type_1_paint_1.png"  , "f_body_47_type_1_paint_1.png"  , 0x288U  , NULL          , "Apex"                          , 0 },
    { RR_SKIN_CAT_MASK         , "Mask3Type1Paint1"        , "mask_3_type_1_paint_1"     , "mask_3_type_1_paint_1.png"   , "f_mask_3_type_1_paint_1.png"   , 0x48U   , NULL          , "Black Ballistic"               , 0 },
    { RR_SKIN_CAT_MASK         , "Mask3Type1Paint2"        , "mask_3_type_1_paint_2"     , "mask_3_type_1_paint_2.png"   , "f_mask_3_type_1_paint_2.png"   , 0x50U   , NULL          , "Carbon Ballistic"              , 0 },
    { RR_SKIN_CAT_MASK         , "Mask6Type1Paint2"        , "mask_6_type_1_paint_2"     , "mask_6_type_1_paint_2.png"   , "f_mask_6_type_1_paint_2.png"   , 0x88U   , NULL          , "Flames Welder"                 , 0 },
    { RR_SKIN_CAT_MASK         , "Mask7Type1Paint1"        , "mask_7_type_1_paint_1"     , "mask_7_type_1_paint_1.png"   , "f_mask_7_type_1_paint_1.png"   , 0xA8U   , NULL          , "Respirator"                    , 0 },
    { RR_SKIN_CAT_MASK         , "Mask9Type1Paint3"        , "mask_9_type_1_paint_3"     , "mask_9_type_1_paint_3.png"   , "f_mask_9_type_1_paint_3.png"   , 0xC0U   , NULL          , "Biker 'Teeth'"                 , 0 },
    { RR_SKIN_CAT_MASK         , "Mask10Type1Paint1"       , "mask_10_type_1_paint_1"    , "mask_10_type_1_paint_1.png"  , "f_mask_10_type_1_paint_1.png"  , 0xD0U   , NULL          , "Pink Gas Mask"                 , 0 },
    { RR_SKIN_CAT_MASK         , "Mask10Type1Paint2"       , "mask_10_type_1_paint_2"    , "mask_10_type_1_paint_2.png"  , "f_mask_10_type_1_paint_2.png"  , 0xD8U   , NULL          , "Blue Gas Mask"                 , 0 },
    { RR_SKIN_CAT_MASK         , "Mask11Type1Paint1"       , "mask_11_type_1_paint_1"    , "mask_11_type_1_paint_1.png"  , "f_mask_11_type_1_paint_1.png"  , 0xE0U   , NULL          , "Demon"                         , 0 },
    { RR_SKIN_CAT_MASK         , "Mask12Type1Paint1"       , "mask_12_type_1_paint_1"    , "mask_12_type_1_paint_1.png"  , "f_mask_12_type_1_paint_1.png"  , 0xE8U   , NULL          , "Mask 12"                       , 0 },
    { RR_SKIN_CAT_MASK         , "Mask13Type1Paint1"       , "mask_13_type_1_paint_1"    , "mask_13_type_1_paint_1.png"  , "f_mask_13_type_1_paint_1.png"  , 0xF0U   , NULL          , "Gold Doll"                     , 0 },
    { RR_SKIN_CAT_MASK         , "Mask15Type1Paint1"       , "mask_15_type_1_paint_1"    , "mask_15_type_1_paint_1.png"  , "f_mask_15_type_1_paint_1.png"  , 0x100U  , NULL          , "Gold Skull"                    , 0 },
    { RR_SKIN_CAT_MASK         , "Mask16Type1Paint2"       , "mask_16_type_1_paint_2"    , "mask_16_type_1_paint_2.png"  , "f_mask_16_type_1_paint_2.png"  , 0x110U  , NULL          , "Green Lover"                   , 0 },
    { RR_SKIN_CAT_MASK         , "Mask18Type1Paint1"       , "mask_18_type_1_paint_1"    , "mask_18_type_1_paint_1.png"  , "f_mask_18_type_1_paint_1.png"  , 0x120U  , NULL          , "Skull Respirator"              , 0 },
    { RR_SKIN_CAT_MASK         , "Mask19Type1Paint1"       , "mask_19_type_1_paint_1"    , "mask_19_type_1_paint_1.png"  , "f_mask_19_type_1_paint_1.png"  , 0x128U  , NULL          , "Mime Doll"                     , 0 },
    { RR_SKIN_CAT_MASK         , "Mask20Type1Paint2"       , "mask_20_type_1_paint_2"    , "mask_20_type_1_paint_2.png"  , "f_mask_20_type_1_paint_2.png"  , 0x138U  , NULL          , "Pink Biker"                    , 1 },
    { RR_SKIN_CAT_MASK         , "Mask21Type1Paint1"       , "mask_21_type_1_paint_1"    , "mask_21_type_1_paint_1.png"  , "f_mask_21_type_1_paint_1.png"  , 0x140U  , NULL          , "Star Horn"                     , 0 },
    { RR_SKIN_CAT_MASK         , "Mask27Type1Paint1"       , "mask_27_type_1_paint_1"    , "mask_27_type_1_paint_1.png"  , "f_mask_27_type_1_paint_1.png"  , 0x198U  , NULL          , "Black Bucket Hat"              , 0 },
    { RR_SKIN_CAT_MASK         , "Mask27Type1Paint2"       , "mask_27_type_1_paint_2"    , "mask_27_type_1_paint_2.png"  , "f_mask_27_type_1_paint_2.png"  , 0x1A0U  , NULL          , "Yellow Bucket Hat"             , 0 },
    { RR_SKIN_CAT_MASK         , "Mask28Type1Paint1"       , "mask_28_type_1_paint_1"    , "mask_28_type_1_paint_1.png"  , "f_mask_28_type_1_paint_1.png"  , 0x1B8U  , NULL          , "Urban Biker"                   , 0 },
    { RR_SKIN_CAT_MASK         , "Mask31Type1Paint1"       , "mask_31_type_1_paint_1"    , "mask_31_type_1_paint_1.png"  , "f_mask_31_type_1_paint_1.png"  , 0x1C8U  , NULL          , "Wild West"                     , 0 },
    { RR_SKIN_CAT_MASK         , "Mask33Type1Paint1"       , "mask_33_type_1_paint_1"    , "mask_33_type_1_paint_1.png"  , "f_mask_33_type_1_paint_1.png"  , 0x1D8U  , NULL          , "Panther"                       , 0 },
    { RR_SKIN_CAT_MASK         , "Mask34Type1Paint1"       , "mask_34_type_1_paint_1"    , "mask_34_type_1_paint_1.png"  , "f_mask_34_type_1_paint_1.png"  , 0x1E0U  , NULL          , "Cap"                           , 0 },
    { RR_SKIN_CAT_MASK         , "Mask36Type1Paint1"       , "mask_36_type_1_paint_1"    , "mask_36_type_1_paint_1.png"  , "f_mask_36_type_1_paint_1.png"  , 0x1E8U  , NULL          , "Fan"                           , 0 },
    { RR_SKIN_CAT_MASK         , "Mask38Type1Paint1"       , "mask_38_type_1_paint_1"    , "mask_38_type_1_paint_1.png"  , "f_mask_38_type_1_paint_1.png"  , 0x1F8U  , NULL          , "Fearsome"                      , 0 },
    { RR_SKIN_CAT_MASK         , "Mask38Type1Paint2"       , "mask_38_type_1_paint_2"    , "mask_38_type_1_paint_2.png"  , "f_mask_38_type_1_paint_2.png"  , 0x200U  , NULL          , "Madman"                        , 0 },
    { RR_SKIN_CAT_MASK         , "Mask41Type1Paint1"       , "mask_41_type_1_paint_1"    , "mask_41_type_1_paint_1.png"  , "f_mask_41_type_1_paint_1.png"  , 0x218U  , NULL          , "Silence"                       , 0 },
    { RR_SKIN_CAT_MASK         , "Mask44Type1Paint1"       , "mask_44_type_1_paint_1"    , "mask_44_type_1_paint_1.png"  , "f_mask_44_type_1_paint_1.png"  , 0x240U  , NULL          , "Concrete Gang"                 , 0 },
    { RR_SKIN_CAT_MASK         , "Mask44Type1Paint2"       , "mask_44_type_1_paint_2"    , "mask_44_type_1_paint_2.png"  , "f_mask_44_type_1_paint_2.png"  , 0x248U  , NULL          , "Gray Gang"                     , 0 },
    { RR_SKIN_CAT_MASK         , "Mask44Type1Paint3"       , "mask_44_type_1_paint_3"    , "mask_44_type_1_paint_3.png"  , "f_mask_44_type_1_paint_3.png"  , 0x250U  , NULL          , "Graffiti Gang"                 , 0 },
    { RR_SKIN_CAT_BAG          , "Bag1Type1Paint1"         , "bag_1_type_1_paint_1"      , "bag_1_type_1_paint_1.png"    , "f_bag_1_type_1_paint_1.png"    , 0x8U    , NULL          , "Classic Sporty"                , 0 },
    { RR_SKIN_CAT_BAG          , "Bag7Type1Paint1"         , "bag_7_type_1_paint_1"      , "bag_7_type_1_paint_1.png"    , "f_bag_7_type_1_paint_1.png"    , 0x48U   , NULL          , "Orange Sporty"                 , 0 },
    { RR_SKIN_CAT_BAG          , "Bag7Type1Paint2"         , "bag_7_type_1_paint_2"      , "bag_7_type_1_paint_2.png"    , "f_bag_7_type_1_paint_2.png"    , 0x50U   , NULL          , "Tactics Sporty"                , 0 },
    { RR_SKIN_CAT_BAG          , "Bag7Type1Paint3"         , "bag_7_type_1_paint_3"      , "bag_7_type_1_paint_3.png"    , "f_bag_7_type_1_paint_3.png"    , 0x58U   , NULL          , "Edges Sporty"                  , 0 },
    { RR_SKIN_CAT_BAG          , "Bag9Type1Paint1"         , "bag_9_type_1_paint_1"      , "bag_9_type_1_paint_1.png"    , "f_bag_9_type_1_paint_1.png"    , 0x68U   , NULL          , "Crocodile Premium"             , 0 },
    { RR_SKIN_CAT_BAG          , "Bag12Type1Paint1"        , "bag_12_type_1_paint_1"     , "bag_12_type_1_paint_1.png"   , "f_bag_12_type_1_paint_1.png"   , 0x88U   , NULL          , "Lady Urban"                    , 0 },
    { RR_SKIN_CAT_BAG          , "Bag13Type1Paint1"        , "bag_13_type_1_paint_1"     , "bag_13_type_1_paint_1.png"   , "f_bag_13_type_1_paint_1.png"   , 0x90U   , NULL          , "Red Demon"                     , 0 },
    { RR_SKIN_CAT_BAG          , "Bag13Type2Paint1"        , "bag_13_type_2_paint_1"     , "bag_13_type_2_paint_1.png"   , "f_bag_13_type_2_paint_1.png"   , 0x98U   , NULL          , "Brown Demon"                   , 0 },
    { RR_SKIN_CAT_BAG          , "Bag14Type1Paint1"        , "bag_14_type_1_paint_1"     , "bag_14_type_1_paint_1.png"   , "f_bag_14_type_1_paint_1.png"   , 0xA0U   , NULL          , "Black Urban"                   , 0 },
    { RR_SKIN_CAT_BAG          , "Bag15Type1Paint1"        , "bag_15_type_1_paint_1"     , "bag_15_type_1_paint_1.png"   , "f_bag_15_type_1_paint_1.png"   , 0xB0U   , NULL          , "DANGER Chemical"               , 0 },
    { RR_SKIN_CAT_BAG          , "Bag15Type1Paint2"        , "bag_15_type_1_paint_2"     , "bag_15_type_1_paint_2.png"   , "f_bag_15_type_1_paint_2.png"   , 0xB8U   , NULL          , "MATRIX Chemical"               , 0 },
    { RR_SKIN_CAT_BAG          , "Bag18Type1Paint1"        , "bag_18_type_1_paint_1"     , "bag_18_type_1_paint_1.png"   , "f_bag_18_type_1_paint_1.png"   , 0xE0U   , NULL          , "Independence"                  , 0 },
    { RR_SKIN_CAT_BAG          , "Bag18Type1Paint2"        , "bag_18_type_1_paint_2"     , "bag_18_type_1_paint_2.png"   , "f_bag_18_type_1_paint_2.png"   , 0xE8U   , NULL          , "Red Hill"                      , 0 },
    { RR_SKIN_CAT_BAG          , "Bag21Type1Paint1"        , "bag_21_type_1_paint_1"     , "bag_21_type_1_paint_1.png"   , "f_bag_21_type_1_paint_1.png"   , 0x100U  , NULL          , "Duffel"                        , 0 },
    { RR_SKIN_CAT_BAG          , "Bag23Type1Paint1"        , "bag_23_type_1_paint_1"     , "bag_23_type_1_paint_1.png"   , "f_bag_23_type_1_paint_1.png"   , 0x118U  , NULL          , "Leopard"                       , 0 },
    { RR_SKIN_CAT_BAG          , "Bag26Type1Paint1"        , "bag_26_type_1_paint_1"     , "bag_26_type_1_paint_1.png"   , "f_bag_26_type_1_paint_1.png"   , 0x130U  , NULL          , "Klain"                         , 0 },
    { RR_SKIN_CAT_BAG          , "Bag32Type1Paint1"        , "bag_32_type_1_paint_1"     , "bag_32_type_1_paint_1.png"   , "f_bag_32_type_1_paint_1.png"   , 0x168U  , NULL          , "Extreme"                       , 0 },
    { RR_SKIN_CAT_BAG          , "Bag33Type1Paint1"        , "bag_33_type_1_paint_1"     , "bag_33_type_1_paint_1.png"   , "f_bag_33_type_1_paint_1.png"   , 0x170U  , NULL          , "Fluffy Street"                 , 1 },
    { RR_SKIN_CAT_KEYCHAIN     , "Keychain4Paint1"         , "keychain_4_paint_1"        , "keychain_4_paint_1.png"      , "keychain_4_paint_1.png"        , 0x28U   , NULL          , "RIP"                           , 0 },
    { RR_SKIN_CAT_KEYCHAIN     , "Keychain15Paint1"        , "keychain_15_paint_1"       , "keychain_15_paint_1.png"     , "keychain_15_paint_1.png"       , 0x78U   , NULL          , "Like"                          , 0 },
    { RR_SKIN_CAT_KEYCHAIN     , "Keychain16Paint1"        , "keychain_16_paint_1"       , "keychain_16_paint_1.png"     , "keychain_16_paint_1.png"       , 0x80U   , NULL          , "Peace"                         , 0 },
    { RR_SKIN_CAT_KEYCHAIN     , "Keychain17Paint1"        , "keychain_17_paint_1"       , "keychain_17_paint_1.png"     , "keychain_17_paint_1.png"       , 0x88U   , NULL          , "Heart"                         , 0 },
    { RR_SKIN_CAT_KEYCHAIN     , "Keychain19Paint1"        , "keychain_19_paint_1"       , "keychain_19_paint_1.png"     , "keychain_19_paint_1.png"       , 0x98U   , NULL          , "Alien"                         , 0 },
    { RR_SKIN_CAT_KEYCHAIN     , "Keychain25Paint1"        , "keychain_25_paint_1"       , "keychain_25_paint_1.png"     , "keychain_25_paint_1.png"       , 0xD0U   , NULL          , "Candy"                         , 0 },
    { RR_SKIN_CAT_KEYCHAIN     , "Keychain29Paint1"        , "keychain_29_paint_1"       , "keychain_29_paint_1.png"     , "keychain_29_paint_1.png"       , 0xF0U   , NULL          , "Brass Knuckles"                , 0 },
    { RR_SKIN_CAT_KEYCHAIN     , "Keychain39Paint1"        , "keychain_39_paint_1"       , "keychain_39_paint_1.png"     , "keychain_39_paint_1.png"       , 0x138U  , NULL          , "Flask"                         , 0 },
    { RR_SKIN_CAT_KEYCHAIN     , "Keychain42Paint1"        , "keychain_42_paint_1"       , "keychain_42_paint_1.png"     , "keychain_42_paint_1.png"       , 0x150U  , NULL          , "Bullet"                        , 0 },
    { RR_SKIN_CAT_KEYCHAIN     , "Keychain45Paint1"        , "keychain_45_paint_1"       , "keychain_45_paint_1.png"     , "keychain_45_paint_1.png"       , 0x168U  , NULL          , "Exhibit"                       , 0 },
    { RR_SKIN_CAT_KEYCHAIN     , "Keychain46Paint1"        , "keychain_46_paint_1"       , "keychain_46_paint_1.png"     , "keychain_46_paint_1.png"       , 0x170U  , NULL          , "Meat Grinder"                  , 0 },
    { RR_SKIN_CAT_KEYCHAIN     , "Keychain47Paint1"        , "keychain_47_paint_1"       , "keychain_47_paint_1.png"     , "keychain_47_paint_1.png"       , 0x178U  , NULL          , "Canister"                      , 0 },
    { RR_SKIN_CAT_KEYCHAIN     , "Keychain48Paint1"        , "keychain_48_paint_1"       , "keychain_48_paint_1.png"     , "keychain_48_paint_1.png"       , 0x180U  , NULL          , "Cellphone"                     , 0 },
    { RR_SKIN_CAT_KEYCHAIN     , "Keychain49Paint1"        , "keychain_49_paint_1"       , "keychain_49_paint_1.png"     , "keychain_49_paint_1.png"       , 0x188U  , NULL          , "Whistle"                       , 0 },
    { RR_SKIN_CAT_KEYCHAIN     , "Keychain52Paint1"        , "keychain_52_paint_1"       , "keychain_52_paint_1.png"     , "keychain_52_paint_1.png"       , 0x198U  , NULL          , "Little Paw"                    , 1 },
    { RR_SKIN_CAT_OUTFIT_MALE  , "PrisonBody1"             , "prisonbody_1"              , "prisonbody_1.png"            , "f_prisonbody_1.png"            , 0x2D8U  , NULL          , "Prisoner Jumpsuit #1"          , 0 },
    { RR_SKIN_CAT_OUTFIT_MALE  , "PrisonBody2"             , "prisonbody_2"              , "prisonbody_2.png"            , "f_prisonbody_2.png"            , 0x2E0U  , NULL          , "Prisoner Jumpsuit #2"          , 0 },
    { RR_SKIN_CAT_OUTFIT_FEMALE, "PrisonBody1"             , "f_prisonbody_1"            , "prisonbody_1.png"            , "f_prisonbody_1.png"            , 0x240U  , NULL          , "Prisoner Jumpsuit #1 (F)"      , 0 },
    { RR_SKIN_CAT_OUTFIT_FEMALE, "PrisonBody2"             , "f_prisonbody_2"            , "prisonbody_2.png"            , "f_prisonbody_2.png"            , 0x248U  , NULL          , "Prisoner Jumpsuit #2 (F)"      , 0 },
    { RR_SKIN_CAT_MASK         , "Mask17Type1aint1"        , "mask_17_type_1_paint_1"    , "mask_17_type_1_paint_1.png"  , "f_mask_17_type_1_paint_1.png"  , 0x118U  , NULL          , "Mask 17 (Hidden)"              , 0 },
};

#ifdef __cplusplus
}
#endif

#endif /* RR_SKIN_CATALOG_H */

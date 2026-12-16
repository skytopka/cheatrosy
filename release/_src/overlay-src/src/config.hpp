#pragma once
#include <cstdint>

struct Config {
    // ================================================================
    //  DEFAULT CONFIG (killywilly preset)
    //  Clean ESP + skeleton + head dot, cargo + bushes on, head aimbot
    //  (RMB, smooth=1.5, 150px acquisition), radar off, menu blurred.
    //  Deleted/cosmetic fields (trigger, rcs, humanize, prediction,
    //  reaction_ms) are kept in the struct so old saves still load but
    //  nothing in the menu or runtime reads them.
    // ================================================================

    // --- ESP (clean, not cluttered — box + small name above + skeleton) ---
    bool  esp_enable    = true;
    bool  esp_box       = true;      // the box itself
    bool  esp_name      = true;      // small name ABOVE the box (centered)
    bool  esp_role_pill = true;      // inline role pill: "name | CRIMINAL"
    bool  esp_dist      = true;      // distance BELOW the box (centered)
    bool  esp_skeleton  = true;      // stick-figure skeleton ON
    bool  esp_weapon    = true;      // show weapon under distance
    int   esp_weapon_display = 2;    // 0 name, 1 icon, 2 both
    bool  esp_outline   = true;      // readability on busy backgrounds
    bool  esp_filled    = false;
    float esp_box_col[4]   = {1.00f, 0.25f, 0.25f, 1.f};  // red enemy box
    float esp_text_col[4]  = {1.00f, 1.00f, 1.00f, 1.f};
    float esp_max_dist     = 300.f;
    float esp_box_thickness = 1.3f;

    // --- World/Loot: CARGO-ONLY per user request ---
    bool  loot_enable       = true;
    bool  loot_items        = false;
    bool  loot_containers   = true;   // CARGO on
    bool  loot_vehicles     = false;
    int   loot_min_rarity   = 0;
    float loot_max_dist     = 500.f;  // cargo visible across the map

    // --- Aimbot: snappy head ---
    bool  aim_enable       = true;
    int   aim_key          = 0x02;   // VK_RBUTTON (right mouse)
    int   aim_bone         = 0;      // HEAD
    /* Legit mode: when ON, randomly aims body-center instead of head on
     * `100 - aim_headshot_pct` percent of target-switch events. Breaks the
     * server-side headshot-ratio detector (UC #782249/#782484 confirm). */
    bool  aim_legit_mode   = false;
    int   aim_headshot_pct = 70;     // 0 (all body) .. 100 (all head)
    float aim_fov          = 150.f;  // pixels of acquisition radius around crosshair
    float aim_smooth       = 1.5f;   // snappy default per owner preference; UC #782249 says low-smooth risks E-0503 flag but owner accepts that tradeoff
    float aim_max_dist     = 200.f;    // nobody shoots past this in practice
    bool  aim_visible_only = true;   // skip enemies behind cover — cleaner aim
    bool  aim_draw_fov     = true;
    float aim_fov_col[4]   = {1.f, 1.f, 1.f, 0.30f};
    bool  aim_prediction   = false;  // off for hitscan feel; flip on if lag
    float aim_prediction_strength = 0.f;   // hugs left (0..2) so slider looks off
    bool  aim_humanize     = false;  // user wants snappy, not humanized
    float aim_humanize_amount = 0.f;       // hugs left when humanize is off
    int   aim_priority     = 0;      // closest to crosshair
    int   aim_reaction_ms  = 0;      // zero delay — snappy

    // --- Silent aim: writes to shot_look buffer. OFF by default. ---
    // Owner intel: no bans on behavior-only detection, but heads-only at 100%
    // is suspicious. Random bone + low hit pct is the safe config.
    bool  aim_silent_enable  = false;
    int   aim_silent_key     = 0x56;   // V by default (distinct from aim_key)
    int   aim_silent_bone    = 2;      // 0=head, 1=neck, 2=chest, 3=pelvis, 4=random(head/chest/pelvis)
    int   aim_silent_hit_pct = 10;     // 1..100 — how often to actually hit
    int   aim_silent_rand_ms = 200;    // random window in ms (verg atomic g_aim_rand_us)
    int   aim_silent_fov     = 50;     // pixels of SA acquisition radius

    // --- RCS: everything off by default (visually consistent) ---
    bool  rcs_enable       = false;
    float rcs_strength     = 0.f;    // 0..1.5, slider shows empty when off
    bool  rcs_only_firing  = false;

    // --- Triggerbot: OFF per user request ---
    bool  trigger_enable       = false;
    int   trigger_key          = 0x05;
    int   trigger_delay_ms     = 10;
    float trigger_fov          = 2.f;
    bool  trigger_headshot_only = false;
    int   trigger_burst_ms     = 80;

    // --- Misc ---
    bool  no_recoil           = false;
    float camera_fov_estimate = 60.f;
    bool  crosshair           = false;  // Rob Run already has one
    float crosshair_col[4]    = {0.f, 1.f, 0.4f, 1.f};
    int   crosshair_style     = 0;    // 0 dot, 1 cross, 2 cross+dot, 3 T, 4 circle
    bool  hide_default_crosshair = false;  // writes PlayerAimPointerUpdater +0xD8 to divert
    int   crosshair_size      = 10;   // px (2..40)
    // Legacy aim-filter fields — kept in struct so old .cfg files still parse,
    // but no runtime code reads them any more. Allies list is the only filter.
    bool  aim_ignore_cop      = false;
    bool  aim_ignore_citizen  = false;
    bool  aim_ignore_criminal = false;
    bool  aim_ignore_settler  = false;
    bool  aim_ignore_knocked  = false;
    // Ally whitelist — comma-separated player nicknames the aimbot never
    // targets. Matched case-insensitively against RR_PLAYER.name.
    char  aim_allies[256]     = {0};
    // When on, head shots on crouched targets switch to neck — head sits very
    // low over the shoulders when crouched and over-shoots are common there.
    bool  aim_crouch_to_neck  = true;
    // FOV changer + FreeCam + Open-Map ESP
    bool  fov_enable          = false;
    int   fov_key             = 0;      // 0 = none
    int   fov_mode            = 0;      // 0 = Always, 1 = Toggle, 2 = Hold
    int   view_fov            = 90;     // 40..140
    bool  freecam_enable      = false;
    int   freecam_key         = 0x72;   // VK_F3
    int   freecam_mode        = 0;      // 0 = Toggle, 1 = Hold
    float freecam_speed       = 12.f;   // 1..60 m/s
    bool  map_esp_enable      = true;   // project players onto opened fullscreen map

    // --- Performance (weak-PC knobs) ---
    int   perf_fps_cap        = 144;   // 60 / 90 / 120 / 144 / 240 / 0=uncapped
    float perf_detail_dist    = 300.f; // skip chams+skeleton past this distance
    bool  perf_skip_offscreen = true;  // bypass chams/skeleton for behind-camera

    // --- Watermark ---
    bool  watermark_enable    = true;
    int   watermark_pos       = 0;    // 0=TL 1=TR 2=BL 3=BR 4=DVD-bounce
    bool  watermark_dvd       = false; // bouncing DVD-logo motion with Discord invite
    char  watermark_discord[96] = "sng"; // DVD bounce text (user-editable)

    // --- Extras exposed by the RRTool port ---
    bool  show_doors          = false;  // world ESP
    bool  show_wreck_loot     = true;   // vehicle_loot — on by default (user ask)
    bool  show_dropped_loot   = true;   // death bags — on by default (user ask)
    bool  show_dead_bodies    = true;   // dead player corpses — on by default (user ask)
    float dead_body_range     = 250.f;  // dead body ESP distance (20..800m)
    float bag_label_size      = 14.f;   // bag ESP label pixel size (10..24)
    float death_bag_range     = 250.f;  // death-bag draw distance (20..800m)
    float vehicle_bag_range   = 250.f;  // vehicle-bag draw distance (20..800m)
    bool  show_vehicle_markers = false;
    bool  show_vehicle_occupants = false;  /* label names of players in each car */
    bool  vehicle_chams       = false;
    bool  radar_enable        = false;
    int   radar_range         = 150;    // 25..500 (MI5 schema)
    int   radar_size          = 110;    // panel radius in px (60..220)
    bool  edge_indicators     = true;   // off-screen enemy arrows at screen edge
    float edge_indicator_range = 100.f; // metres
    // When true + aim_draw_fov is on, arrows ride the FOV circle at the enemy's
    // bearing instead of being pinned to the screen rectangle perimeter.
    bool  edge_indicators_on_fov = true;
    // 0=weapon name, 1=weapon icon, 2=icon + name, 3=arrow only (no label).
    int   edge_indicator_display = 0;
    bool  show_self           = false;  // ESP yourself (debug)
    bool  show_clan           = true;   // show clan/team members (otherwise filtered)
    bool  show_police         = true;
    bool  show_crouch         = false;  // crouch indicator
    bool  show_flags          = true;   // relationship flags on name
    int   aim_cal             = 100;    // 10..2000, sensitivity calibration
    bool  aim_target_clan     = false;  // also aim at clan/team
    bool  aim_target_police   = false;  // also aim at police
    bool  esp_head_dot        = true;   // head circle on skeleton
    bool  esp_facing_triangle = true;   // yellow compass arrow above head
    bool  esp_show_in_car     = true;   // append "[CAR]" + amber color if in vehicle
    bool  esp_cham            = false;  // solid cham (requires los runtime)
    // Cham fill color — RGBA, default cyan to match prior MI5 look.
    float cham_col[4]         = {0.31f, 0.86f, 1.00f, 1.00f};
    bool  esp_tracer          = false;  // snaplines (bottom-to-target)
    int   tracer_origin       = 2;      // 0=top 1=center 2=bottom
    bool  menu_blur           = true;   // backdrop blur on menu
    bool  screenshot_block    = false;  // off for debugging; flip on for shipping

    // --- Weed-bush ESP ---
    bool  bushes_enable       = true;   // master toggle
    bool  bushes_growing      = true;   // show growing stage
    bool  bushes_mature       = true;   // show harvest-ready
    bool  bushes_tier1        = true;   // common green
    bool  bushes_tier2        = true;   // epic purple
    bool  bushes_tier3        = true;   // legendary gold
    float bushes_max_dist     = 300.f;  // metres

    // --- Fast loot (write-side override of InventoryRevealView durations) ---
    bool  fast_loot           = false;
    // 0 = instant (opcode patched to movss, deadline = now)
    // 1 = fast (deadline patched to ~100ms past)
    // 2 = normal/slow (noop restore)
    int   fast_loot_mode      = 0;

    // --- Auto loot by rarity on keybind (press key e.g. 'B' to vacuum selected rarities) ---
    bool     auto_loot_enable      = false;
    int      auto_loot_key         = 0x42; // 'B' by default
    unsigned auto_loot_rarity_mask = (1u << 3) | (1u << 4) | (1u << 5); // Epic | Legendary | Exotic

    // --- Anti-Flash (patches flash grenade effect descriptors to zero) ---
    bool  anti_flash          = false;

    // --- Base cash ESP — shows "Base Cash: $N (max) (Xm)" at discovered
    // base-cash-pile anchors. Needs class scan at runtime; may miss until
    // the IL2CPP class name is confirmed. ---
    bool  base_cash_esp       = false;
    // --- Death-bag + vehicle-wreck-box ESP with 5-min countdown. Same
    // caveat — needs class discovery. ---
    bool  death_bag_esp       = false;
    bool  vehicle_box_esp     = false;

    // --- Dev HUD (the DIAGNOSTIC panel). ON while we're debugging the chain
    // bugs — flip off in menu once the cheat is stable. ---
    bool  debug_hud           = true;

    // Menu toggle VK. Default Insert (0x2D). Click-to-capture in the menu.
    int   menu_key            = 0x2D;
    bool  keybinds_hud        = true;

    // --- Skin changer (local preview). User pastes IDA addresses + skin id,
    // hits Apply once. See rrtool/rr_skin.h for the chain. ---
    /* sng: v2 engine (rr_skin_dict.c) uses dict-swap — writes only local view
       dict, never ServerModel/GlobalModel. Fixes "skin appears then disappears"
       and "character twitches while sprinting with no skin equipped". Default
       OFF for one build so users can A/B. Flip to true when confirmed stable. */
    bool  skin_use_v2           = true;
    bool  skin_apply_pending    = false;  // one-shot flag; reader clears it
    char  skin_wanted_id[64]    = {0};    // "38", "mask_variant_x", etc.
    char  skin_loader_addr[24]  = {0};    // hex string, user-pasted
    char  skin_temp_addr[24]    = {0};    // hex string, user-pasted
    unsigned int skin_typeinfo_rva = 0x8154E50; // default from poster's note
    unsigned int skin_category_off = 0x38;      // default from poster's note
    /* Category picker: 0=Mask 1=Outfit 2=Hair 3=Hat 4=Shoes 5=Gloves 6=Pants.
     * Each entry has its own pair of (typeinfo_rva, category_offset).
     * User fills via Skins tab; stored globally per category so switching
     * tabs doesn't wipe their values. */
    int          skin_category     = 0;
    unsigned int skin_cat_rva[8]   = { 0x8154E50, 0, 0, 0, 0, 0, 0, 0 };
    unsigned int skin_cat_off[8]   = { 0x38,     0x40, 0x48, 0x50, 0x58, 0x60, 0x68, 0x70 };
    /* Per-category last-applied id — persists across sessions so reconnecting
     * the overlay restores the look. Written on APPLY, read on first frame of
     * each category when nothing is selected. */
    char         skin_last_id[8][64] = {{0}};
    /* Gender picker for the skin changer. 0 = male (default), 1 = female.
     * Tile scanner reads assets/skins/<m|f>/<cat>/*.png. */
    int          skin_gender = 0;
    /* Positional pick: -1 = use skin_wanted_id string match; 0..N-1 = select
     * items[idx % count] from the live catalog. Menu stores the tile index. */
    int          skin_pick_index = -1;

    void save();
    void load();

    // Named profiles live next to RobRun.cfg as RobRun_<name>.cfg. Same binary
    // format. Overwrites existing. list_profiles fills up to `max` names and
    // returns how many were written.
    static void save_as(const char* name);
    static bool load_from(const char* name);
    static bool delete_profile(const char* name);
    static int  list_profiles(char names[][32], int max);
};

inline Config g_cfg;

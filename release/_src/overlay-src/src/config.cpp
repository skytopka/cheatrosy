#include "config.hpp"
#include <fstream>
#include <filesystem>
#include <cstring>
#include <windows.h>

// Config lives in %LOCALAPPDATA%\RobRun\RobRun.cfg so it survives being
// launched from any CWD (shortcut, Explorer, PLAY.bat all work). We fall
// back to CWD if LOCALAPPDATA is somehow unavailable. Named profiles live
// in the same directory as RobRun_<name>.cfg.
static const char* cfg_dir() {
    static char s_dir[MAX_PATH] = {0};
    if (s_dir[0]) return s_dir;
    const char* local = getenv("LOCALAPPDATA");
    if (local && local[0]) {
        std::snprintf(s_dir, sizeof s_dir, "%s\\RobRun", local);
        CreateDirectoryA(s_dir, nullptr);
    } else {
        std::snprintf(s_dir, sizeof s_dir, ".");
    }
    return s_dir;
}
static const char* cfg_path() {
    static char s_path[MAX_PATH] = {0};
    if (!s_path[0]) std::snprintf(s_path, sizeof s_path, "%s\\RobRun.cfg", cfg_dir());
    return s_path;
}
static void profile_path(const char* name, char out[MAX_PATH]) {
    // Sanitize: keep alnum/_/-, cap at 24 chars.
    char clean[32]; int o = 0;
    for (int i = 0; name[i] && o < 24; ++i) {
        char c = name[i];
        bool ok = (c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'||c=='-';
        if (ok) clean[o++] = c;
    }
    clean[o] = 0;
    if (!o) { out[0] = 0; return; }
    std::snprintf(out, MAX_PATH, "%s\\RobRun_%s.cfg", cfg_dir(), clean);
}

static void w(std::ofstream& f, const char* k, const void* v, size_t n) {
    unsigned char kl = (unsigned char)std::strlen(k);
    f.write((const char*)&kl, 1);
    f.write(k, kl);
    unsigned int nn = (unsigned int)n;
    f.write((const char*)&nn, 4);
    f.write((const char*)v, n);
}

// Controls which path save/load use. Empty => default RobRun.cfg.
static char g_override_path[MAX_PATH] = {0};
static const char* active_path() {
    return g_override_path[0] ? g_override_path : cfg_path();
}

void Config::save() {
    std::ofstream f(active_path(), std::ios::binary | std::ios::trunc);
    if (!f) return;
    // Bump magic to RRC2 — invalidates all configs saved before the clean
    // defaults pass (RCS visually off, crosshair off, cargo-only). Prevents
    // stale `rcs_only_firing=true` / `crosshair=true` from overriding the
    // new defaults for users returning to the overlay.
    const char magic[4] = {'R','R','C','9'};
    f.write(magic, 4);
#define S(x) w(f, #x, &x, sizeof(x))
    S(esp_enable); S(esp_box); S(esp_name); S(esp_role_pill); S(esp_dist);
    S(esp_skeleton); S(esp_weapon); S(esp_weapon_display);
    S(esp_outline); S(esp_filled);
    S(esp_box_col); S(esp_text_col); S(esp_max_dist);
    S(esp_box_thickness);
    S(loot_enable); S(loot_items); S(loot_containers); S(loot_vehicles);
    S(loot_min_rarity); S(loot_max_dist);
    S(aim_enable); S(aim_key); S(aim_fov); S(aim_smooth); S(aim_bone);
    S(aim_legit_mode); S(aim_headshot_pct);
    S(aim_visible_only); S(aim_max_dist); S(aim_draw_fov); S(aim_fov_col);
    S(aim_prediction); S(aim_prediction_strength);
    S(aim_humanize); S(aim_humanize_amount); S(aim_priority); S(aim_reaction_ms);
    S(aim_silent_enable); S(aim_silent_key); S(aim_silent_bone);
    S(aim_silent_hit_pct); S(aim_silent_rand_ms); S(aim_silent_fov);
    S(rcs_enable); S(rcs_strength); S(rcs_only_firing);
    S(trigger_enable); S(trigger_key); S(trigger_delay_ms); S(trigger_fov);
    S(trigger_headshot_only); S(trigger_burst_ms);
    S(no_recoil); S(camera_fov_estimate); S(crosshair); S(crosshair_col);
    S(crosshair_style); S(crosshair_size); S(hide_default_crosshair);
    S(aim_ignore_cop); S(aim_ignore_citizen); S(aim_ignore_criminal); S(aim_ignore_settler); S(aim_ignore_knocked); S(aim_allies); S(aim_crouch_to_neck); S(view_fov);
    S(fov_enable); S(fov_key); S(fov_mode); S(freecam_enable); S(freecam_key); S(freecam_mode); S(freecam_speed); S(map_esp_enable);
    S(watermark_enable); S(watermark_pos); S(watermark_dvd); S(watermark_discord);
    // Port-exposed extras.
    S(show_doors); S(show_wreck_loot); S(show_dropped_loot);
    S(bag_label_size); S(death_bag_range); S(vehicle_bag_range);
    S(show_dead_bodies); S(dead_body_range);
    S(show_vehicle_markers); S(show_vehicle_occupants); S(vehicle_chams);
    S(radar_enable); S(radar_range); S(radar_size); S(edge_indicators); S(edge_indicator_range); S(edge_indicators_on_fov); S(edge_indicator_display);
    S(show_self); S(show_clan); S(show_police); S(show_crouch); S(show_flags);
    S(aim_cal); S(aim_target_clan); S(aim_target_police);
    S(esp_head_dot); S(esp_facing_triangle); S(esp_show_in_car); S(esp_cham); S(cham_col); S(esp_tracer); S(tracer_origin);
    S(menu_blur);
    S(bushes_enable); S(bushes_growing); S(bushes_mature);
    S(bushes_tier1); S(bushes_tier2); S(bushes_tier3); S(bushes_max_dist);
    S(fast_loot); S(fast_loot_mode); S(anti_flash);
    S(auto_loot_enable); S(auto_loot_key); S(auto_loot_rarity_mask);
    S(debug_hud);
    S(perf_fps_cap); S(perf_detail_dist); S(perf_skip_offscreen);
    S(menu_key); S(keybinds_hud);
    S(skin_use_v2);
    S(skin_wanted_id); S(skin_loader_addr); S(skin_temp_addr);
    S(skin_typeinfo_rva); S(skin_category_off);
    S(skin_category); S(skin_cat_rva); S(skin_cat_off); S(skin_last_id); S(skin_gender);
#undef S
}

void Config::load() {
    // First-launch seed: if the user has no RobRun.cfg yet but we shipped a
    // default alongside the overlay (assets\RobRun.default.cfg), copy it into
    // place so every fresh user starts with the tuned "sng preset" instead of
    // the raw compile defaults. Only runs when the active path doesn't exist.
    {
        DWORD attr = GetFileAttributesA(active_path());
        if (attr == INVALID_FILE_ATTRIBUTES) {
            char seed[MAX_PATH]{};
            wchar_t selfW[MAX_PATH]{};
            if (GetModuleFileNameW(nullptr, selfW, MAX_PATH)) {
                std::string self;
                for (wchar_t* p = selfW; *p; ++p) self.push_back(*p < 128 ? (char)*p : '?');
                size_t slash = self.find_last_of("\\/");
                if (slash != std::string::npos) self.resize(slash + 1);
                std::snprintf(seed, sizeof seed, "%sassets\\RobRun.default.cfg", self.c_str());
                /* Non-destructive — only copies when active cfg is absent. */
                CopyFileA(seed, active_path(), TRUE);
            }
        }
    }
    std::ifstream f(active_path(), std::ios::binary);
    if (!f) return;
    char magic[4]{};
    f.read(magic, 4);
    // Accept only the current magic; older files are ignored (defaults win).
    if (std::memcmp(magic, "RRC9", 4) != 0) return;
    while (f) {
        unsigned char kl = 0;
        f.read((char*)&kl, 1);
        if (!f || kl == 0) break;
        char kb[256]{};
        f.read(kb, kl);
        unsigned int nn = 0;
        f.read((char*)&nn, 4);
        if (!f || nn > 4096) break;
        std::string k(kb, kl);
#define L(x) if (k == #x && nn == sizeof(x)) { f.read((char*)&x, nn); continue; }
        L(esp_enable); L(esp_box); L(esp_name); L(esp_role_pill); L(esp_dist);
        L(esp_skeleton); L(esp_weapon); L(esp_weapon_display);
        L(esp_outline); L(esp_filled);
        L(esp_box_col); L(esp_text_col); L(esp_max_dist);
        L(esp_box_thickness);
        L(loot_enable); L(loot_items); L(loot_containers); L(loot_vehicles);
        L(loot_min_rarity); L(loot_max_dist);
        L(aim_enable); L(aim_key); L(aim_fov); L(aim_smooth); L(aim_bone);
        L(aim_legit_mode); L(aim_headshot_pct);
        L(aim_visible_only); L(aim_max_dist); L(aim_draw_fov); L(aim_fov_col);
        L(aim_prediction); L(aim_prediction_strength);
        L(aim_humanize); L(aim_humanize_amount); L(aim_priority); L(aim_reaction_ms);
        L(aim_silent_enable); L(aim_silent_key); L(aim_silent_bone);
        L(aim_silent_hit_pct); L(aim_silent_rand_ms); L(aim_silent_fov);
        L(rcs_enable); L(rcs_strength); L(rcs_only_firing);
        L(trigger_enable); L(trigger_key); L(trigger_delay_ms); L(trigger_fov);
        L(trigger_headshot_only); L(trigger_burst_ms);
        L(no_recoil); L(camera_fov_estimate); L(crosshair); L(crosshair_col);
        L(crosshair_style); L(crosshair_size); L(hide_default_crosshair);
        L(aim_ignore_cop); L(aim_ignore_citizen); L(aim_ignore_criminal); L(aim_ignore_settler); L(aim_ignore_knocked); L(aim_allies); L(aim_crouch_to_neck); L(view_fov);
        L(fov_enable); L(fov_key); L(fov_mode); L(freecam_enable); L(freecam_key); L(freecam_mode); L(freecam_speed); L(map_esp_enable);
        L(watermark_enable); L(watermark_pos); L(watermark_dvd); L(watermark_discord);
        L(show_doors); L(show_wreck_loot); L(show_dropped_loot);
        L(bag_label_size); L(death_bag_range); L(vehicle_bag_range);
        L(show_dead_bodies); L(dead_body_range);
        L(show_vehicle_markers); L(show_vehicle_occupants); L(vehicle_chams);
        L(radar_enable); L(radar_range); L(radar_size); L(edge_indicators); L(edge_indicator_range); L(edge_indicators_on_fov); L(edge_indicator_display);
        L(show_self); L(show_clan); L(show_police); L(show_crouch); L(show_flags);
        L(aim_cal); L(aim_target_clan); L(aim_target_police);
        L(esp_head_dot); L(esp_facing_triangle); L(esp_show_in_car); L(esp_cham); L(cham_col); L(esp_tracer); L(tracer_origin);
        L(menu_blur);
        L(bushes_enable); L(bushes_growing); L(bushes_mature);
        L(bushes_tier1); L(bushes_tier2); L(bushes_tier3); L(bushes_max_dist);
        L(fast_loot); L(fast_loot_mode); L(anti_flash);
        L(auto_loot_enable); L(auto_loot_key); L(auto_loot_rarity_mask);
        L(debug_hud);
        L(perf_fps_cap); L(perf_detail_dist); L(perf_skip_offscreen);
        L(menu_key); L(keybinds_hud);
        L(skin_use_v2);
        L(skin_wanted_id); L(skin_loader_addr); L(skin_temp_addr);
        L(skin_typeinfo_rva); L(skin_category_off);
        L(skin_category); L(skin_cat_rva); L(skin_cat_off); L(skin_last_id); L(skin_gender);
#undef L
        f.seekg(nn, std::ios::cur);
    }
}

void Config::save_as(const char* name) {
    char path[MAX_PATH]; profile_path(name, path);
    if (!path[0]) return;
    std::strncpy(g_override_path, path, MAX_PATH-1);
    g_cfg.save();
    g_override_path[0] = 0;
}

bool Config::load_from(const char* name) {
    char path[MAX_PATH]; profile_path(name, path);
    if (!path[0]) return false;
    DWORD a = GetFileAttributesA(path);
    if (a == INVALID_FILE_ATTRIBUTES) return false;
    std::strncpy(g_override_path, path, MAX_PATH-1);
    g_cfg.load();
    g_override_path[0] = 0;
    return true;
}

bool Config::delete_profile(const char* name) {
    char path[MAX_PATH]; profile_path(name, path);
    if (!path[0]) return false;
    return DeleteFileA(path) != 0;
}

int Config::list_profiles(char names[][32], int max) {
    char pat[MAX_PATH];
    std::snprintf(pat, sizeof pat, "%s\\RobRun_*.cfg", cfg_dir());
    WIN32_FIND_DATAA fd{};
    HANDLE h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    int n = 0;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        const char* fn = fd.cFileName;
        if (std::strncmp(fn, "RobRun_", 7) != 0) continue;
        const char* stem = fn + 7;
        size_t len = std::strlen(stem);
        if (len < 5 || std::strcmp(stem + len - 4, ".cfg") != 0) continue;
        size_t nm_len = len - 4;
        if (nm_len > 31) nm_len = 31;
        std::memcpy(names[n], stem, nm_len);
        names[n][nm_len] = 0;
        if (++n >= max) break;
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    return n;
}

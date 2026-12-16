#pragma once
#include <atomic>
#include <cstdint>

struct cam_map_state {
    int   active;
    float cx;
    float cz;
    float rot_deg;
    float cam_size;
};

/* FOV changer config + live state (synced by verg_bridge). */
extern std::atomic<int> g_fov_on;
extern std::atomic<int> g_fov_key;
extern std::atomic<int> g_fov_mode;    /* 0 = Always, 1 = Toggle, 2 = Hold */
extern std::atomic<int> g_fov_val;     /* 40..130 degrees */
extern std::atomic<int> g_fov_active;  /* 1 while actively overriding lens */

/* FreeCam config + live state (synced by verg_bridge). */
extern std::atomic<int>   g_fc_on;
extern std::atomic<int>   g_fc_key;
extern std::atomic<int>   g_fc_mode;   /* 0 = Toggle, 1 = Hold */
extern std::atomic<float> g_fc_speed;  /* 1..60 m/s */
extern std::atomic<int>   g_fc_active; /* 1 while actively flying */

/* Open-map player projection toggle. */
extern std::atomic<int> g_map_esp_on;

void cam_mod_start();
bool cam_mod_map_get(cam_map_state& out);

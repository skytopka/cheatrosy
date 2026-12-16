#pragma once
#include "esp-cache/esp_cache.h"
#include <atomic>
#include <cstdint>
struct esp_cam_sample {
    float cam[3];
    float fwd[3];
    float right[3];
    float up[3];
    float fov;
    long long qpc;
};
void esp_snap_put(const esp_frame& f);
extern std::atomic<int> g_esp_pub;

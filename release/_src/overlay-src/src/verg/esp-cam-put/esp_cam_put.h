#pragma once
#include "esp-snap-put/esp_snap_put.h"
void esp_cam_put(const esp_cam_sample& s);
extern std::atomic<unsigned> g_cam_seq;
extern esp_cam_sample g_cam_sample;

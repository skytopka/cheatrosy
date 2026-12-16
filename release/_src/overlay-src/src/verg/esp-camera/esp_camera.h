#pragma once
#include <atomic>

extern std::atomic<int> g_cam_hz;

void esp_camera_start();

#pragma once
#include "esp-snap-put/esp_snap_put.h"

bool esp_project(const esp_cam_sample& cam, int sw, int sh, float x, float y, float z, float& sx, float& sy);

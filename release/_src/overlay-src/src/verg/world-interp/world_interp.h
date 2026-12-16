#pragma once
#include "world-snap-put/world_snap_put.h"

void world_interp(const world_ent& e, long long frame_qpc, long long now_qpc, long long qf, float* out);

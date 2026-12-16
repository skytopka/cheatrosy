#pragma once
#include <cstdint>

struct spread_snap {
    std::uint64_t seed;
    float spread;
    float smin;
    float smax;
    float tick_dec;
    int state_ok;
    float off_x;
    float off_y;
    float shot_pos[3];
    float shot_dir[3];
    float origin[3];
    float look[3];
    int shot;
    int origin_ok;
    int look_ok;
};

bool spread_read(spread_snap& out);

#pragma once
#include <cstdint>

enum {
    fl_reload = 1 << 0,
    fl_knocked = 1 << 1,
    fl_cuffing = 1 << 2,
    fl_cuffed = 1 << 3,
    fl_surrender = 1 << 4,
    fl_sprint = 1 << 5,
    fl_crouch = 1 << 6,
    fl_vehicle = 1 << 7,
    fl_armor = 1 << 8,
    fl_melee = 1 << 9,
    fl_arrest = 1 << 10
};

void flag_read(const std::uintptr_t* model, int n, unsigned* out);

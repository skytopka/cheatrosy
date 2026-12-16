#pragma once
#include <cstdint>

constexpr int inv_slots_max = 128;

struct inv_cache {
    std::uintptr_t inv;
    std::uintptr_t data[inv_slots_max];
    int raw[inv_slots_max];
    int n;
    int fresh;
};

bool inv_open(inv_cache& c);

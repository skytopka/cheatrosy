#pragma once
#include <cstdint>

struct loot_inf {
    std::uintptr_t item;
    int count;
    int dur;
};

const loot_inf* loot_item(std::uintptr_t lod);

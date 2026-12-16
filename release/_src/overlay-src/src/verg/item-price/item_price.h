#pragma once
#include <cstdint>

struct item_inf {
    char name[40];
    int rarity;
    int type;
    int unit;
    int stack;
    int dur_max;
};

const item_inf* item_price(std::uintptr_t desc);

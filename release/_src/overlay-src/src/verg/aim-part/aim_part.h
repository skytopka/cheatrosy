#pragma once
#include <atomic>
#include <cstdint>

struct aim_pick {
    int have;
    int id;
    int part;
    float p[3];
    long long qpc;
};

void aim_part_start();

extern std::atomic<int> g_aim_pick_mid;
extern std::atomic<int> g_aim_pick_hold;
extern std::atomic<int> g_aim_pick_pub;
extern aim_pick g_aim_pick_slot[3];

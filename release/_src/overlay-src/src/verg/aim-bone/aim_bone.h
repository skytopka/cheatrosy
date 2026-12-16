#pragma once
#include <atomic>
#include <cstdint>

struct aim_bone_ent {
    int id;
    int role;
    unsigned mask;
    unsigned flags;
    float sk[19][3];
    float raw[19][3];
};

struct aim_bone_frame {
    int n;
    long long qpc;
    aim_bone_ent e[48];
};

void aim_bone_start();

extern std::atomic<int> g_aim_bone_mid;
extern std::atomic<int> g_aim_bone_hold;
extern std::atomic<int> g_aim_bone_pub;
extern aim_bone_frame g_aim_bone_slot[3];

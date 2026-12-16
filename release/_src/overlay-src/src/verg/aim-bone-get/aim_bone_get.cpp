#include "aim_bone_get.h"

bool aim_bone_get(aim_bone_frame& out)
{
    if (!g_aim_bone_pub.load(std::memory_order_acquire))
        return false;
    int i = g_aim_bone_mid.load(std::memory_order_acquire);
    if (i < 0 || i > 2)
        return false;
    g_aim_bone_hold.store(i, std::memory_order_release);
    out = g_aim_bone_slot[i];
    return true;
}

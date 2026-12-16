#include "aim_part_get.h"

bool aim_part_get(aim_pick& out)
{
    if (!g_aim_pick_pub.load(std::memory_order_acquire))
        return false;
    int i = g_aim_pick_mid.load(std::memory_order_acquire);
    if (i < 0 || i > 2)
        return false;
    g_aim_pick_hold.store(i, std::memory_order_release);
    out = g_aim_pick_slot[i];
    return out.have != 0;
}

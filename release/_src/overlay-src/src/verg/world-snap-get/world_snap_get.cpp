#include "world_snap_get.h"

bool world_snap_get(world_frame& out)
{
    if (!g_world_pub.load(std::memory_order_acquire))
        return false;
    int i = g_world_mid.load(std::memory_order_acquire);
    if (i < 0 || i > 2)
        return false;
    g_world_hold.store(i, std::memory_order_release);
    out = g_world_slot[i];
    return true;
}

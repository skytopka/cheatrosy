#include "world_snap_put.h"

std::atomic<int> g_world_mid{ 0 };
std::atomic<int> g_world_hold{ -1 };
std::atomic<int> g_world_pub{ 0 };
world_frame g_world_slot[3]{};

void world_snap_put(const world_frame& f)
{
    int mid = g_world_mid.load(std::memory_order_acquire);
    int hold = g_world_hold.load(std::memory_order_acquire);
    int wr = -1;
    for (int i = 0; i < 3; i++) {
        if (i != mid && i != hold) {
            wr = i;
            break;
        }
    }
    if (wr < 0)
        wr = (mid + 1) % 3;
    g_world_slot[wr] = f;
    g_world_mid.store(wr, std::memory_order_release);
    g_world_pub.store(1, std::memory_order_release);
}

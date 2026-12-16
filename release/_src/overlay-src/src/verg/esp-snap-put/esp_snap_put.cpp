#include "esp_snap_put.h"

std::atomic<int> g_esp_pub{ 0 };

void esp_snap_put(const esp_frame& f)
{
    static int wr = 1;
    int mid = g_esp_mid.load(std::memory_order_relaxed);
    if (wr == mid)
        wr = 1 - mid;
    g_esp_slot[wr] = f;
    g_esp_mid.store(wr, std::memory_order_release);
    g_esp_pub.store(1, std::memory_order_release);
    wr = 1 - wr;
}

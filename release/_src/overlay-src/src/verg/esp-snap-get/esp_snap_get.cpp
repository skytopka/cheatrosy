#include "esp_snap_get.h"
#include "esp-snap-put/esp_snap_put.h"

bool esp_snap_get(esp_frame& out)
{
    if (!g_esp_pub.load(std::memory_order_acquire))
        return false;
    int i = g_esp_mid.load(std::memory_order_acquire);
    if (i != 0 && i != 1)
        return false;
    out = g_esp_slot[i];
    return true;
}

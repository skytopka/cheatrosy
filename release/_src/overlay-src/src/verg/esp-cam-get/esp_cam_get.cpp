#include "esp_cam_get.h"
#include "esp-cam-put/esp_cam_put.h"
#include <Windows.h>

bool esp_cam_get(esp_cam_sample& out)
{
    static thread_local esp_cam_sample last;
    static thread_local bool have = false;
    for (int t = 0; t < 4000; t++) {
        unsigned s = g_cam_seq.load(std::memory_order_acquire);
        if (s & 1) {
            YieldProcessor();
            continue;
        }
        if (s == 0)
            return false;
        out = g_cam_sample;
        if (g_cam_seq.load(std::memory_order_acquire) == s) {
            last = out;
            have = true;
            return true;
        }
    }
    if (!have)
        return false;
    out = last;
    return true;
}

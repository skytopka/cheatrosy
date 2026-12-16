#include "esp_cam_put.h"

std::atomic<unsigned> g_cam_seq{ 0 };
esp_cam_sample g_cam_sample{};

void esp_cam_put(const esp_cam_sample& s)
{
    unsigned n = g_cam_seq.load(std::memory_order_relaxed);
    g_cam_seq.store(n + 1, std::memory_order_release);
    g_cam_sample = s;
    g_cam_seq.store(n + 2, std::memory_order_release);
}

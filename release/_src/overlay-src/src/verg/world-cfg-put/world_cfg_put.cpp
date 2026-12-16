#include "world_cfg_put.h"
#include <cstring>

std::atomic<unsigned> g_wcfg_seq{ 0 };
world_cfg g_wcfg_pub{};

void world_cfg_put(const world_cfg& c)
{
    static world_cfg last{};
    static unsigned ver = 0;
    world_cfg a = c;
    a.ver = 0;
    if (ver && !std::memcmp(&a, &last, sizeof a))
        return;
    last = a;
    ver++;
    world_cfg t = a;
    t.ver = ver;
    unsigned s = g_wcfg_seq.load(std::memory_order_relaxed);
    g_wcfg_seq.store(s + 1, std::memory_order_release);
    g_wcfg_pub = t;
    g_wcfg_seq.store(s + 2, std::memory_order_release);
}

#include "world_cfg_get.h"
#include "world-cfg-put/world_cfg_put.h"
#include "world-cfg-def/world_cfg_def.h"
#include <Windows.h>

bool world_cfg_get(world_cfg& out)
{
    static thread_local world_cfg last;
    static thread_local bool have = false;
    for (int t = 0; t < 2000; t++) {
        unsigned s = g_wcfg_seq.load(std::memory_order_acquire);
        if (s & 1) {
            YieldProcessor();
            continue;
        }
        if (s == 0)
            break;
        out = g_wcfg_pub;
        if (g_wcfg_seq.load(std::memory_order_acquire) == s) {
            last = out;
            have = true;
            return true;
        }
    }
    if (!have) {
        world_cfg_def(last);
        have = true;
    }
    out = last;
    return false;
}

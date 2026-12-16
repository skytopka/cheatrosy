#include "loot_item.h"
#include "esp-cache/esp_cache.h"
#include "offsets-load/offsets_load.h"
#include "driver-read/driver_read.h"
#include <cstring>

const loot_inf* loot_item(std::uintptr_t lod)
{
    constexpr int cap = 2048;
    static loot_inf tab[cap];
    static std::uintptr_t key[cap];
    static std::uintptr_t ga0 = 0;
    std::uintptr_t ga = g_ga.load();
    if (ga != ga0) {
        ga0 = ga;
        std::memset(key, 0, sizeof key);
    }
    if (lod < 0x10000)
        return nullptr;
    unsigned h = ((unsigned)(lod >> 4) * 2654435761u) & (cap - 1);
    int slot = -1;
    for (int i = 0; i < cap; i++) {
        unsigned s = (h + i) & (cap - 1);
        if (key[s] == lod)
            return &tab[s];
        if (!key[s]) {
            slot = (int)s;
            break;
        }
    }
    auto rdu = [](std::uintptr_t a) {
        std::uintptr_t v = 0;
        if (a > 0xffff)
            driver_read(a, &v, 8);
        return v;
    };
    static loot_inf spare;
    loot_inf r{};
    std::uintptr_t fn = rdu(lod + off::loid_item_fn);
    std::uintptr_t tgt = fn ? rdu(fn + off::delegate_target) : 0;
    r.item = tgt ? rdu(tgt + 0x10) : 0;
    if (r.item < 0x10000)
        return nullptr;
    if (!driver_read(lod + off::loid_count, &r.count, 4) || !driver_read(lod + off::loid_dur, &r.dur, 4))
        return nullptr;
    if (r.count < 1 || r.count > 100000000)
        r.count = 1;
    if (slot < 0) {
        spare = r;
        return &spare;
    }
    tab[slot] = r;
    key[slot] = lod;
    return &tab[slot];
}

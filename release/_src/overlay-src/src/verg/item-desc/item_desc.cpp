#include "item_desc.h"
#include "esp-cache/esp_cache.h"
#include "offsets-load/offsets_load.h"
#include "driver-read/driver_read.h"
#include <vector>

bool item_desc(std::uintptr_t ga, int index, std::uintptr_t& desc)
{
    static std::vector<std::uintptr_t> tab;
    static int ep = -1;
    desc = 0;
    int now = g_world_epoch.load(std::memory_order_relaxed);
    if (now != ep) {
        ep = now;
        tab.clear();
    }
    if (!ga || index < 0)
        return false;
    if (tab.empty()) {
        std::uintptr_t k = 0;
        std::uintptr_t st = 0;
        std::uintptr_t en = 0;
        std::uintptr_t list = 0;
        std::uintptr_t arr = 0;
        int sz = 0;
        if (!driver_read(ga + off::item_desc_ti, &k, 8) || !k)
            return false;
        if (!driver_read(k + off::il2_statics, &st, 8) || !st)
            return false;
        if (!driver_read(st, &en, 8) || !en)
            return false;
        if (!driver_read(en + off::enum_list, &list, 8) || !list)
            return false;
        if (!driver_read(list + off::list_items, &arr, 8) || !arr)
            return false;
        if (!driver_read(list + off::list_size, &sz, 4) || sz <= 0 || sz > 65536)
            return false;
        std::vector<std::uintptr_t> t((std::size_t)sz);
        if (!driver_read(arr + off::arr_data, t.data(), t.size() * 8))
            return false;
        tab.swap(t);
    }
    if (index >= (int)tab.size())
        return false;
    desc = tab[(std::size_t)index];
    return desc != 0;
}

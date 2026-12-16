#include "dict_find.h"
#include "driver-read/driver_read.h"
#include "offsets-load/offsets_load.h"
#include <cstring>
#include <vector>

bool dict_find(std::uintptr_t dict, int key, std::uintptr_t& value)
{
    auto rd = [](std::uintptr_t a, void* d, std::size_t n) {
        return a > 0xffff && driver_read(a, d, n);
    };
    if (dict <= 0xffff)
        return false;
    std::uintptr_t buckets = 0;
    std::uintptr_t entries = 0;
    if (!rd(dict + 0x10, &buckets, sizeof buckets))
        return false;
    if (!rd(dict + off::dict_entries, &entries, sizeof entries))
        return false;
    int blen = 0;
    int elen = 0;
    if (!rd(buckets + 0x18, &blen, sizeof blen) || blen <= 0)
        return false;
    if (!rd(entries + 0x18, &elen, sizeof elen) || elen <= 0)
        return false;
    int hash = key & 0x7fffffff;
    int slot = 0;
    if (!rd(buckets + off::arr_data + (std::uintptr_t)(hash % blen) * 4, &slot, sizeof slot))
        return false;
    // bucket value is index + 1, 0 is empty
    slot--;
    for (int n = 0; n < 64 && slot >= 0; n++) {
        if (slot >= elen)
            return false;
        std::vector<unsigned char> en(off::entry_size);
        if (en.size() < 16)
            return false;
        if (!rd(entries + off::arr_data + (std::uintptr_t)slot * off::entry_size, en.data(), en.size()))
            return false;
        int h = 0;
        int nxt = 0;
        int k = 0;
        std::uintptr_t val = 0;
        std::memcpy(&h, en.data(), 4);
        std::memcpy(&nxt, en.data() + 4, 4);
        std::memcpy(&k, en.data() + off::entry_key, 4);
        std::memcpy(&val, en.data() + off::entry_value, 8);
        if (h >= 0 && k == key) {
            value = val;
            return val != 0;
        }
        slot = nxt;
    }
    return false;
}

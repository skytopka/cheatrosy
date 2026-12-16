#include "inv_open.h"
#include "offsets-load/offsets_load.h"
#include "driver-read/driver_read.h"
#include "dict-scan/dict_scan.h"
#include "chain-read/chain_read.h"
#include <cstring>

bool inv_open(inv_cache& c)
{
    c.n = 0;
    c.fresh = 0;
    std::memset(c.raw, 0, sizeof c.raw);
    auto rdu = [](std::uintptr_t a) {
        std::uintptr_t v = 0;
        if (a > 0xffff)
            driver_read(a, &v, 8);
        return v;
    };
    std::uintptr_t slots = rdu(c.inv + off::im_slots);
    std::uintptr_t dict = rdu(slots + off::rdm_models);
    int keys[inv_slots_max];
    std::uintptr_t vals[inv_slots_max];
    int n = dict_scan(dict, keys, vals, inv_slots_max);
    if (n <= 0)
        return false;
    static const std::uintptr_t offs[2] = { off::ism_item, off::isi_data };
    unsigned char out[inv_slots_max * 8];
    if (!chain_read(vals, n, offs, 2, 8, out))
        return false;
    int m = 0;
    for (int i = 0; i < n; i++) {
        std::uintptr_t d = 0;
        std::memcpy(&d, out + i * 8, 8);
        if (d > 0xffff)
            c.data[m++] = d;
    }
    c.n = m;
    return m > 0;
}

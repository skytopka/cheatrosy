#include "inv_read.h"
#include "offsets-load/offsets_load.h"
#include "driver-read-scatter/driver_read_scatter.h"
#include <cstring>

bool inv_read(inv_cache* const* c, int n)
{
    constexpr int cap = 128 * 192;
    static drv_span sp[cap];
    static int out[cap];
    static int at_of[cap];
    static int idx_of[cap];
    int m = 0;
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < c[i]->n && m < cap; j++) {
            sp[m].address = c[i]->data[j] + off::prim_value;
            sp[m].size = 4;
            sp[m].offset = (std::uint32_t)(m * 4);
            at_of[m] = i;
            idx_of[m] = j;
            m++;
        }
    }
    if (!m)
        return true;
    std::memset(out, 0, (std::size_t)m * 4);
    if (!driver_read_scatter(sp, (std::size_t)m, out, (std::size_t)m * 4))
        return false;
    for (int k = 0; k < m; k++) {
        inv_cache* q = c[at_of[k]];
        if (q->raw[idx_of[k]] != out[k]) {
            q->raw[idx_of[k]] = out[k];
            q->fresh = 1;
        }
    }
    return true;
}

#include "dict_head.h"
#include "offsets-load/offsets_load.h"
#include "driver-read-scatter/driver_read_scatter.h"
#include <cstring>

bool dict_head(const std::uintptr_t* dicts, int n, unsigned char* out)
{
    if (n <= 0 || n > 64)
        return false;
    std::memset(out, 0, (std::size_t)n * 24);
    drv_span sp[64];
    int m = 0;
    for (int i = 0; i < n; i++) {
        if (dicts[i] < 0x10000)
            continue;
        sp[m].address = dicts[i] + off::dict_entries;
        sp[m].size = 24;
        sp[m].offset = (std::uint32_t)(i * 24);
        m++;
    }
    if (!m)
        return true;
    return driver_read_scatter(sp, (std::size_t)m, out, (std::size_t)n * 24);
}

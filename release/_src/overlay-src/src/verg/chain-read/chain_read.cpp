#include "chain_read.h"
#include "driver-read-scatter/driver_read_scatter.h"
#include <algorithm>
#include <cstring>

bool chain_read(const std::uintptr_t* base, int n, const std::uintptr_t* offs, int len, int size, unsigned char* out)
{
    if (n <= 0 || len <= 0 || size <= 0 || size > 256)
        return false;
    std::memset(out, 0, (std::size_t)n * size);
    for (int from = 0; from < n; from += 256) {
        int cnt = std::min(256, n - from);
        std::uintptr_t cur[256];
        std::uintptr_t tmp[256];
        drv_span sp[256];
        for (int i = 0; i < cnt; i++)
            cur[i] = base[from + i];
        for (int h = 0; h < len; h++) {
            bool last = h == len - 1;
            int m = 0;
            for (int i = 0; i < cnt; i++) {
                if (cur[i] <= 0xffff)
                    continue;
                sp[m].address = cur[i] + offs[h];
                sp[m].size = last ? (std::uint32_t)size : 8u;
                sp[m].offset = last ? (std::uint32_t)(i * size) : (std::uint32_t)(i * 8);
                m++;
            }
            if (!m)
                break;
            if (last) {
                if (!driver_read_scatter(sp, m, out + (std::size_t)from * size, (std::size_t)cnt * size))
                    return false;
                break;
            }
            std::memset(tmp, 0, sizeof tmp);
            if (!driver_read_scatter(sp, m, tmp, (std::size_t)cnt * 8))
                return false;
            for (int i = 0; i < cnt; i++)
                cur[i] = tmp[i];
        }
    }
    return true;
}

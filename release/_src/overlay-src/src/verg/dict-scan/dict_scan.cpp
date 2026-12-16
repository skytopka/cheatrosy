#include "dict_scan.h"
#include "offsets-load/offsets_load.h"
#include "driver-read/driver_read.h"
#include <cstring>

int dict_scan(std::uintptr_t dict, int* keys, std::uintptr_t* vals, int cap, int* cut)
{
    if (cut)
        *cut = 0;
    if (dict < 0x10000 || cap <= 0)
        return -1;
    unsigned char hdr[24];
    if (!driver_read(dict + off::dict_entries, hdr, sizeof hdr))
        return -1;
    std::uintptr_t entries = 0;
    int count = 0;
    std::memcpy(&entries, hdr, 8);
    std::memcpy(&count, hdr + 8, 4);
    if (entries < 0x10000 || count <= 0)
        return 0;
    if (count > 65536)
        count = 65536;
    constexpr int chunk = 4096;
    static thread_local unsigned char buf[chunk * 24];
    int n = 0;
    bool more = false;
    for (int at = 0; at < count && !more; at += chunk) {
        int m = count - at;
        if (m > chunk)
            m = chunk;
        if (!driver_read(entries + off::arr_data + (std::uintptr_t)at * off::entry_size, buf, (std::size_t)m * off::entry_size))
            return -1;
        for (int i = 0; i < m; i++) {
            const unsigned char* e = buf + i * off::entry_size;
            int hash = 0;
            int next = 0;
            int key = 0;
            std::uintptr_t val = 0;
            std::memcpy(&hash, e, 4);
            std::memcpy(&next, e + 4, 4);
            std::memcpy(&key, e + off::entry_key, 4);
            std::memcpy(&val, e + off::entry_value, 8);
            if (hash < 0 || next < -1 || val < 0x10000)
                continue;
            if (n >= cap) {
                more = true;
                break;
            }
            keys[n] = key;
            vals[n] = val;
            n++;
        }
    }
    if (cut)
        *cut = more ? 1 : 0;
    return n;
}

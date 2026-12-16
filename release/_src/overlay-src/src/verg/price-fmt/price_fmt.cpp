#include "price_fmt.h"
#include <cstdio>
#include <cstring>

void price_fmt(char* out, int cap, long long v, int fmt)
{
    if (cap < 1)
        return;
    if (fmt == 2) {
        std::snprintf(out, (std::size_t)cap, "%lld", v);
        return;
    }
    if (fmt == 1) {
        if (v >= 1000000)
            std::snprintf(out, (std::size_t)cap, "$%.1fm", (double)v / 1000000.0);
        else if (v >= 1000)
            std::snprintf(out, (std::size_t)cap, "$%.1fk", (double)v / 1000.0);
        else
            std::snprintf(out, (std::size_t)cap, "$%lld", v);
        return;
    }
    char d[24];
    std::snprintf(d, sizeof d, "%lld", v < 0 ? -v : v);
    int len = (int)std::strlen(d);
    char t[40];
    int n = 0;
    t[n++] = '$';
    if (v < 0)
        t[n++] = '-';
    for (int i = 0; i < len; i++) {
        if (i && (len - i) % 3 == 0)
            t[n++] = ',';
        t[n++] = d[i];
    }
    t[n] = 0;
    std::snprintf(out, (std::size_t)cap, "%s", t);
}

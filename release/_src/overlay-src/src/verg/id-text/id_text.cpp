#include "id_text.h"
#include "esp-cache/esp_cache.h"
#include "offsets-load/offsets_load.h"
#include "driver-read/driver_read.h"
#include "str-read/str_read.h"
#include <cstdio>
#include <cstring>

bool id_text(std::uintptr_t obj, char* out, int cap)
{
    struct slot {
        std::uintptr_t p;
        int ok;
        char t[40];
    };
    static slot tab[2048];
    static std::uintptr_t ga0 = 0;
    std::uintptr_t ga = g_ga.load();
    if (ga != ga0) {
        ga0 = ga;
        std::memset(tab, 0, sizeof tab);
    }
    if (cap > 0)
        out[0] = 0;
    if (obj < 0x10000 || cap < 1)
        return false;
    unsigned h = ((unsigned)(obj >> 4) * 2654435761u) & 2047;
    int at = -1;
    for (int i = 0; i < 2048; i++) {
        unsigned s = (h + i) & 2047;
        if (tab[s].p == obj) {
            if (!tab[s].ok)
                return false;
            std::snprintf(out, (std::size_t)cap, "%s", tab[s].t);
            return true;
        }
        if (!tab[s].p) {
            at = (int)s;
            break;
        }
    }
    std::uintptr_t sp = 0;
    if (!driver_read(obj + off::ident_id, &sp, 8) || sp < 0x10000)
        return false;
    char raw[40];
    if (!str_read(sp, raw, 40))
        return false;
    char t[40];
    int n = 0;
    bool letter = false;
    for (int i = 0; raw[i] && n < 39; i++) {
        char c = raw[i];
        if (c >= 'A' && c <= 'Z')
            c = (char)(c + 32);
        if (c == '_')
            c = ' ';
        if (c >= 'a' && c <= 'z')
            letter = true;
        if (c == ' ' && (n == 0 || t[n - 1] == ' '))
            continue;
        t[n++] = c;
    }
    while (n > 0 && t[n - 1] == ' ')
        n--;
    t[n] = 0;
    if (at >= 0) {
        tab[at].p = obj;
        tab[at].ok = letter && n > 0;
        std::memcpy(tab[at].t, t, 40);
    }
    if (!letter || !n)
        return false;
    std::snprintf(out, (std::size_t)cap, "%s", t);
    return true;
}

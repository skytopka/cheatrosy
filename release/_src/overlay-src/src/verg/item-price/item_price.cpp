#include "item_price.h"
#include "esp-cache/esp_cache.h"
#include "offsets-load/offsets_load.h"
#include "driver-read/driver_read.h"
#include "str-read/str_read.h"
#include <cmath>
#include <cstring>

const item_inf* item_price(std::uintptr_t desc)
{
    constexpr int cap = 2048;
    static item_inf tab[cap];
    static item_inf spare;
    static std::uintptr_t key[cap];
    static std::uintptr_t ga0 = 0;
    std::uintptr_t ga = g_ga.load();
    if (ga != ga0) {
        ga0 = ga;
        std::memset(key, 0, sizeof key);
    }
    if (desc < 0x10000)
        return nullptr;
    unsigned h = ((unsigned)(desc >> 4) * 2654435761u) & (cap - 1);
    int slot = -1;
    for (int i = 0; i < cap; i++) {
        unsigned s = (h + i) & (cap - 1);
        if (key[s] == desc)
            return &tab[s];
        if (!key[s]) {
            slot = (int)s;
            break;
        }
    }
    auto rd = [](std::uintptr_t a, void* d, std::size_t n) {
        return a > 0xffff && driver_read(a, d, n);
    };
    auto rdu = [&](std::uintptr_t a) {
        std::uintptr_t v = 0;
        rd(a, &v, 8);
        return v;
    };
    item_inf r{};
    unsigned char ty = 0;
    unsigned char st = 0;
    unsigned char hd = 0;
    int dm = 0;
    if (!rd(desc + off::desc_rarity, &r.rarity, 4) || !rd(desc + off::desc_type, &ty, 1))
        return nullptr;
    rd(desc + off::desc_stack, &st, 1);
    rd(desc + off::desc_has_dur, &hd, 1);
    rd(desc + off::desc_dur, &dm, 4);
    char nm[40]{};
    if (!str_read(rdu(desc + off::ident_id), nm, 40))
        return nullptr;
    for (int i = 0; nm[i]; i++) {
        if (nm[i] >= 'A' && nm[i] <= 'Z')
            nm[i] = (char)(nm[i] + 32);
    }
    char tk[8][40]{};
    int nt = 0;
    int pos = 0;
    for (int i = 0; nm[i] && nt < 8; i++) {
        if (nm[i] == '_') {
            if (pos) {
                nt++;
                pos = 0;
            }
            continue;
        }
        tk[nt][pos++] = nm[i];
    }
    if (pos)
        nt++;
    auto digits = [&](const char* t) {
        if (!*t)
            return false;
        for (; *t; t++)
            if (*t < '0' || *t > '9')
                return false;
        return true;
    };
    int keep = nt;
    if (keep >= 3 && !tk[keep - 2][1] && (tk[keep - 2][0] == 'm' || tk[keep - 2][0] == 's') && digits(tk[keep - 1]))
        keep -= 2;
    else if (keep >= 2 && (tk[keep - 1][0] == 'm' || tk[keep - 1][0] == 's') && tk[keep - 1][1] && digits(tk[keep - 1] + 1))
        keep -= 1;
    char out[40]{};
    int on = 0;
    for (int k = 0; k < keep && on < 38; k++) {
        const char* t = tk[k];
        if (k)
            out[on++] = ' ';
        for (int c = 0; t[c] && on < 39; c++)
            out[on++] = t[c];
    }
    out[on] = 0;
    if (on)
        std::memcpy(nm, out, 40);
    int base = 0;
    float mod = 1.f;
    std::uintptr_t fn = rdu(desc + off::desc_price_fn);
    std::uintptr_t tgt = fn ? rdu(fn + off::delegate_target) : 0;
    if (tgt)
        rd(tgt + 0x18, &base, 4);
    std::uintptr_t mf = rdu(desc + off::desc_sell_fn);
    std::uintptr_t mt = mf ? rdu(mf + off::delegate_target) : 0;
    std::uintptr_t mo = mt ? rdu(mt + off::dc_mod) : 0;
    float f = 0.f;
    if (mo && rd(mo + off::isp_mod, &f, 4) && f > 0.f && f < 10.f)
        mod = f;
    std::uintptr_t af = ty == 0 ? rdu(desc + off::desc_ammo_fn) : 0;
    std::uintptr_t at = af ? rdu(af + off::delegate_target) : 0;
    std::uintptr_t ad = at ? rdu(at + off::dc_ammo) : 0;
    int ab = 0;
    if (ad && rd(ad + off::ammo_base, &ab, 4) && ab > 0 && ab < 10000000) {
        base = ab;
        mod = 1.f;
        std::uintptr_t amf = rdu(ad + off::ammo_mod_fn);
        std::uintptr_t amt = amf ? rdu(amf + off::delegate_target) : 0;
        std::uintptr_t amo = amt ? rdu(amt + off::dc_mod) : 0;
        float f2 = 0.f;
        if (amo && rd(amo + off::isp_mod, &f2, 4) && f2 > 0.f && f2 < 10.f)
            mod = f2;
    }
    r.type = ty;
    r.stack = st;
    r.dur_max = hd && dm > 0 && dm < 1000000 ? dm : 0;
    r.unit = base > 0 && base < 100000000 ? (int)std::nearbyint((double)((float)base * mod)) : 0;
    std::memcpy(r.name, nm, 40);
    if (slot < 0) {
        spare = r;
        return &spare;
    }
    tab[slot] = r;
    key[slot] = desc;
    return &tab[slot];
}

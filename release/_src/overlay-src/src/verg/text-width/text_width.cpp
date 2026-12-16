#include "text_width.h"
#include <cfloat>
#include <cstdint>

float text_width(ImFont* f, float sz, const char* s)
{
    struct slot {
        unsigned h;
        float w;
    };
    static slot tab[4096];
    unsigned h = 2166136261u ^ (unsigned)(sz * 8.f) ^ (unsigned)((std::uintptr_t)f >> 4);
    for (const char* p = s; *p; p++)
        h = (h ^ (unsigned char)*p) * 16777619u;
    if (!h)
        h = 1;
    slot& c = tab[h & 4095];
    if (c.h == h)
        return c.w;
    c.h = h;
    c.w = f->CalcTextSizeA(sz, FLT_MAX, 0.f, s).x;
    return c.w;
}

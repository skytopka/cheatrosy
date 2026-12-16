#include "spread_pcg.h"

float spread_pcg(std::uint64_t& state)
{
    std::uint64_t x = state;
    state = x * 0x5851F42D4C957F2Dull + 0x14057B7EF767814Full;
    std::uint32_t v = (std::uint32_t)((x >> 27) ^ (x >> 45));
    unsigned n = (unsigned)(x >> 59) & 31u;
    std::uint32_t r = (v >> n) | (v << ((32u - n) & 31u));
    return (float)(r >> 8) * 5.9604644775390625e-8f;
}

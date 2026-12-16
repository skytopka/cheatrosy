#include "world_color.h"

unsigned world_color(const world_cfg& c, const wc_el& e, int rarity, int role, long long value)
{
    if (e.mode == 1)
        return c.rare_col[rarity < 0 ? 0 : rarity > 6 ? 6 : rarity];
    if (e.mode == 2)
        return c.role_col[role == 1 ? 0 : role == 2 ? 1 : 2];
    if (e.mode == 3)
        return c.tier_col[value < c.tier_a ? 0 : value < c.tier_b ? 1 : 2];
    return e.col;
}

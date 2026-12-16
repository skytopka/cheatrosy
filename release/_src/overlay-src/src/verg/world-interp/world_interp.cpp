#include "world_interp.h"

void world_interp(const world_ent& e, long long, long long, long long, float* out)
{
    out[0] = e.x;
    out[1] = e.y;
    out[2] = e.z;
}

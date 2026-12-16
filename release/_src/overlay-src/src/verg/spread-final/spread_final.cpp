#include "spread_final.h"
#include <cmath>

void spread_final(const float* z, float sx, float sy, float* out)
{
    float x = z[2];
    float w = -z[0];
    float len = sqrtf(x * x + w * w);
    float bx[3];
    float by[3];
    if (len < 1e-5f) {
        bx[0] = 1.f;
        bx[1] = 0.f;
        bx[2] = 0.f;
    } else {
        float k = 1.f / len;
        bx[0] = x * k;
        bx[1] = 0.f;
        bx[2] = w * k;
    }
    by[0] = z[1] * bx[2] - z[2] * bx[1];
    by[1] = z[2] * bx[0] - z[0] * bx[2];
    by[2] = z[0] * bx[1] - z[1] * bx[0];
    float bl = sqrtf(by[0] * by[0] + by[1] * by[1] + by[2] * by[2]);
    if (bl > 1e-5f) {
        float k = 1.f / bl;
        by[0] *= k;
        by[1] *= k;
        by[2] *= k;
    }
    out[0] = z[0] + bx[0] * sx + by[0] * sy;
    out[1] = z[1] + bx[1] * sx + by[1] * sy;
    out[2] = z[2] + bx[2] * sx + by[2] * sy;
    float ol = sqrtf(out[0] * out[0] + out[1] * out[1] + out[2] * out[2]);
    if (ol < 1e-5f)
        return;
    float k = 1.f / ol;
    out[0] *= k;
    out[1] *= k;
    out[2] *= k;
}

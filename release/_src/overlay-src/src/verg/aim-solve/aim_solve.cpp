#include "aim_solve.h"
#include <cmath>

bool aim_solve(const aim_solve_in& in, float* look, float* dir)
{
    auto basis = [](const float* z, float* bx, float* by) {
        float x = z[2];
        float w = -z[0];
        float len = sqrtf(x * x + w * w);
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
        if (bl < 1e-5f)
            return;
        float k = 1.f / bl;
        by[0] *= k;
        by[1] *= k;
        by[2] *= k;
    };
    auto dot = [](const float* a, const float* b) {
        return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
    };
    auto norm = [](float* v) -> bool {
        float len = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
        if (len < 1e-5f)
            return false;
        float k = 1.f / len;
        v[0] *= k;
        v[1] *= k;
        v[2] *= k;
        return true;
    };

    float o[3] = { in.o[0], in.o[1], in.o[2] };
    int have_o = in.have_o;
    float bx[3];
    float by[3];
    if (!have_o && in.have_origin) {
        basis(in.fwd, bx, by);
        float d[3] = {
            in.cam[0] - in.origin[0],
            in.cam[1] - in.origin[1],
            in.cam[2] - in.origin[2]
        };
        o[0] = dot(d, bx);
        o[1] = dot(d, by);
        o[2] = dot(d, in.fwd);
        float ol = sqrtf(o[0] * o[0] + o[1] * o[1] + o[2] * o[2]);
        if (ol < 4.f)
            have_o = 1;
    }
    if (have_o) {
        float ol = sqrtf(o[0] * o[0] + o[1] * o[1] + o[2] * o[2]);
        if (ol > 4.f)
            have_o = 0;
    }

    float c[3];
    if (have_o && in.have_origin) {
        basis(in.fwd, bx, by);
        c[0] = in.origin[0] + bx[0] * o[0] + by[0] * o[1] + in.fwd[0] * o[2];
        c[1] = in.origin[1] + bx[1] * o[0] + by[1] * o[1] + in.fwd[1] * o[2];
        c[2] = in.origin[2] + bx[2] * o[0] + by[2] * o[1] + in.fwd[2] * o[2];
    } else {
        c[0] = in.cam[0];
        c[1] = in.cam[1];
        c[2] = in.cam[2];
    }
    float z[3] = { in.target[0] - c[0], in.target[1] - c[1], in.target[2] - c[2] };
    if (!norm(z))
        return false;

    float sx = in.sx;
    float sy = in.sy;
    for (int i = 0; i < 8; i++) {
        basis(z, bx, by);
        if (have_o && in.have_origin) {
            c[0] = in.origin[0] + bx[0] * o[0] + by[0] * o[1] + z[0] * o[2];
            c[1] = in.origin[1] + bx[1] * o[0] + by[1] * o[1] + z[1] * o[2];
            c[2] = in.origin[2] + bx[2] * o[0] + by[2] * o[1] + z[2] * o[2];
        } else {
            c[0] = in.cam[0];
            c[1] = in.cam[1];
            c[2] = in.cam[2];
        }
        float t[3] = { in.target[0] - c[0], in.target[1] - c[1], in.target[2] - c[2] };
        if (!norm(t))
            return false;
        float b = sx * dot(t, bx) + sy * dot(t, by);
        float disc = b * b + 1.f - sx * sx - sy * sy;
        if (disc < 0.f) {
            z[0] = t[0];
            z[1] = t[1];
            z[2] = t[2];
            break;
        }
        float lam = b + sqrtf(disc);
        z[0] = lam * t[0] - bx[0] * sx - by[0] * sy;
        z[1] = lam * t[1] - bx[1] * sx - by[1] * sy;
        z[2] = lam * t[2] - bx[2] * sx - by[2] * sy;
        if (!norm(z))
            return false;
    }
    look[0] = atan2f(z[0], z[2]);
    look[1] = atan2f(-z[1], sqrtf(z[0] * z[0] + z[2] * z[2]));
    dir[0] = z[0];
    dir[1] = z[1];
    dir[2] = z[2];
    return true;
}

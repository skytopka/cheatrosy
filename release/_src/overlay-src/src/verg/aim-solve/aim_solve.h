#pragma once

struct aim_solve_in {
    float target[3];
    float origin[3];
    float cam[3];
    float fwd[3];
    float sx;
    float sy;
    float o[3];
    int have_o;
    int have_origin;
};

bool aim_solve(const aim_solve_in& in, float* look, float* dir);

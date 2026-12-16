#pragma once
#include "world-cfg/world_cfg.h"
#include <imgui/imgui.h>

struct wl_seg {
    char t[40];
    unsigned col;
    float w;
};

struct wl_line {
    int dot;
    unsigned dot_col;
    int n;
    wl_seg s[14];
    float w;
};

struct wl_plan {
    int n;
    wl_line l[world_lines + 3];
    float w;
    float h;
};

void world_plan(wl_plan& p, const world_ent& e, const world_cfg& c, ImFont* f, float sz, float dist);

#pragma once
#include "imgui.h"

extern bool esp_out;
extern bool esp_fly;
extern ImVec2 esp_anchor;
extern float esp_cw;
extern float esp_ch;
extern float esp_k;
extern int esp_page;
extern int esp_i;

void esp_window(ImVec2 pos, ImVec2 size, ImVec2 inner_min, ImVec2 inner_max, ImU32 black, ImU32 inset, ImU32 top, ImU32 bot, float gap, int seg_w, int active, int secs_lay, const int* hs, bool win_drag);

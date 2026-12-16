#pragma once
#include "imgui.h"

void resize_drag(int active, int secs_lay, int inner_w, int gaps, const int* col_of_page);
void resize_mins(float dots_w);
int resize_width(int page, int col, int fallback);
int resize_height(int page, int child, int natural);
int resize_column_count(int active, int secs_lay, int esp_on = 1, int esp_i = -1);
void resize_hit(int active, int secs_lay, int nch, bool pane_hold, int skip, const ImVec2* r0, const ImVec2* r1, const int* colw, const int* hs, bool* block_drag);
int resize_held();

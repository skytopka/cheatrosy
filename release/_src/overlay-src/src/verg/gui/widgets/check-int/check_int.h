#pragma once
#include "imgui.h"
#include "imgui_internal.h"

void check_int(ImGuiWindow* window, float box_h, ImDrawList* draw, ImU32 accent, ImU32 black, const char* label, int* v, float label_w);

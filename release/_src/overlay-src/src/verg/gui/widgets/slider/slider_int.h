#pragma once
#include "imgui.h"
#include "imgui_internal.h"

void slider_int(ImGuiWindow* window, ImDrawList* draw, ImU32 accent, ImU32 black, float box_h, const char* label, ImVec2 p, float w, int* v, int lo, int hi);

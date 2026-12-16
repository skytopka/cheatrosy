#pragma once
#include "imgui.h"
#include "imgui_internal.h"

void slider_span(ImGuiWindow* window, ImDrawList* draw, ImU32 accent, ImU32 black, float box_h, const char* label, ImVec2 p, float w, int* a, int* b, int lo, int hi);

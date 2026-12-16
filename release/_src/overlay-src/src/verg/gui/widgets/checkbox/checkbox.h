#pragma once
#include "imgui.h"
#include "imgui_internal.h"

void checkbox(ImGuiWindow* window, float box_h, ImDrawList* draw, ImU32 accent, ImU32 black, const char* label, bool* v, float label_w);

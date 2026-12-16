#pragma once
#include "imgui.h"
#include "imgui_internal.h"

void drop2(float drop_h, ImGuiWindow* window, float box_h, ImDrawList* draw, ImU32 black, ImU32 inset, ImU32 accent, const char* pop, ImVec2 p, float w, const char** items, int n, bool* on, int* one);

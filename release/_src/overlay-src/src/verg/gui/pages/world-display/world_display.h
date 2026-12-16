#pragma once
#include "imgui.h"
#include "imgui_internal.h"

constexpr int world_display_rows = 14;

void world_display(ImGuiWindow* window, ImDrawList* draw, ImU32 accent, ImU32 black, ImU32 inset, float box_h, ImVec2 origin, float w, int side = 0);

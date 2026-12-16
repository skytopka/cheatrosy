#pragma once
#include "imgui.h"
#include "imgui_internal.h"

constexpr int world_filters_rows = 2;
constexpr int world_filters_drops = 0;

void world_filters(ImGuiWindow* window, ImDrawList* draw, ImU32 accent, ImU32 black, ImU32 inset, float box_h, float drop_h, ImVec2 origin, float w);

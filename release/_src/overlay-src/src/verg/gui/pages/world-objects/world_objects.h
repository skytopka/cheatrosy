#pragma once
#include "imgui.h"
#include "imgui_internal.h"

constexpr int world_objects_rows = 11;
constexpr int world_objects_drops = 9;

void world_objects(ImGuiWindow* window, ImDrawList* draw, ImU32 accent, ImU32 black, ImU32 inset, float box_h, float drop_h, ImVec2 origin, float w, int side = 0);

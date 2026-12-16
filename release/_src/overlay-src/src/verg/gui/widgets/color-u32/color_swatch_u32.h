#pragma once
#include "imgui.h"
#include "imgui_internal.h"

void color_swatch_u32(ImGuiWindow* window, ImDrawList* draw, ImU32 black, ImU32 inset, const char* id, unsigned* col, float x, float y, float box_h);

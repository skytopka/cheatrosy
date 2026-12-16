#pragma once
#include "imgui.h"
#include "imgui_internal.h"

void watermark(ImGuiWindow* window, float box_h, ImDrawList* draw, ImU32 accent, ImU32 black, ImU32 inset, float drop_h, ImVec2 r0, float step, float ww, float wrap, float lab);
void watermark_bar(ImU32 black, ImU32 inset, ImVec2 pos, ImVec2 size);
ImVec2 watermark_right_anchor();

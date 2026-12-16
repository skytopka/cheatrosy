#pragma once
#include "imgui.h"

void outlined(ImDrawList* draw, ImU32 black, ImVec2 p, ImU32 c, const char* s);
void ellipsis(char* dst, int n, const char* s, float max_w);

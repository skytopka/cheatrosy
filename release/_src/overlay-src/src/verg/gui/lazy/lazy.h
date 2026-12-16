#pragma once
#include "imgui.h"

enum {
	LI_CROSSHAIR,
	LI_TARGET,
	LI_EYE,
	LI_WORLD,
	LI_GRID,
	LI_MONITOR,
	LI_FOLDER,
	LI_GEAR,
	LI_KEYBOARD,
	LI_SEARCH,
	LI_CHEVRON,
	LI_CHECK,
	LI_USER
};

void lazy_icon(ImDrawList* draw, int kind, ImVec2 center, float s, ImU32 col);
void lazy_logo_reset();
void* lazy_logo_tex(int* out_w, int* out_h);
void lazy_frame(ImDrawList* draw, ImVec2 pos, ImVec2 size);
int lazy_rail(ImDrawList* draw, ImVec2 pos, float w, float h, int active);
int lazy_list(ImDrawList* draw, ImVec2 p, float w, float h, const char* const* items, const int* icons, int n, int sel);
void lazy_profile(ImDrawList* draw, ImVec2 p, float w, float h, const char* nick);

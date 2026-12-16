#include "gui/widgets/block/block.h"
#include "gui/state/state.h"

void block(ImDrawList* draw, ImU32 black, float wrap_w, ImVec2 p, const char* s)
{
	ImFont* font = ImGui::GetFont();
	float sz = ImGui::GetFontSize();
	ImVec2 o[8] = { { 1.f, 0.f }, { -1.f, 0.f }, { 0.f, 1.f }, { 0.f, -1.f }, { 1.f, 1.f }, { -1.f, -1.f }, { 1.f, -1.f }, { -1.f, 1.f } };
	for (int i = 0; i < 8; ++i)
		draw->AddText(font, sz, ImVec2(p.x + o[i].x, p.y + o[i].y), black, s, NULL, wrap_w);
	draw->AddText(font, sz, p, ImColor(205, 214, 244, 255), s, NULL, wrap_w);
}

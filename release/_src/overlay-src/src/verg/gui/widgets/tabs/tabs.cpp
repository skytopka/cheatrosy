#include "gui/widgets/tabs/tabs.h"
#include "gui/state/state.h"
#include "gui/widgets/outlined/outlined.h"

void tabs(ImDrawList* draw, const char* const names[], int n, int& cur, float x0, float y0, float row_w, float row_h)
{
	if (!names || n < 1)
		return;
	ImU32 face = ui_face;
	ImU32 black = ImColor(0, 0, 0, 255);
	ImU32 on = ui_accent;
	ImU32 hot_col = ui_text;
	ImU32 off = ui_muted;
	float slot = row_w / (float)n;
	ImVec2 a(x0, y0);
	ImVec2 b(x0 + row_w, y0 + row_h);
	draw->AddRectFilled(a, b, face);
	draw->AddRectFilledMultiColor(a, b, IM_COL32(0, 0, 0, 0), IM_COL32(0, 0, 0, 0), IM_COL32(0, 0, 0, 150), IM_COL32(0, 0, 0, 150));
	draw->AddRect(a, b, black);
	draw->AddRect(ImVec2(a.x + 1.f, a.y + 1.f), ImVec2(b.x - 1.f, b.y - 1.f), face);
	for (int i = 0; i < n; ++i) {
		ImVec2 p(x0 + slot * (float)i, y0);
		ImGui::SetCursorScreenPos(p);
		if (ImGui::InvisibleButton(names[i], ImVec2(slot, row_h)))
			cur = i;
		bool selected = cur == i;
		bool hot = ImGui::IsItemHovered();
		if (selected)
			draw->AddRectFilledMultiColor(ImVec2(p.x + 2.f, p.y + 2.f), ImVec2(p.x + slot - 2.f, p.y + row_h - 2.f), IM_COL32(0, 0, 0, 25), IM_COL32(0, 0, 0, 25), IM_COL32(0, 0, 0, 80), IM_COL32(0, 0, 0, 80));
		char tshow[32];
		float tw = slot - 4.f;
		if (tw < 1.f) tw = 1.f;
		ellipsis(tshow, 32, names[i], tw);
		ImVec2 ts = ImGui::CalcTextSize(tshow);
		ImVec2 tp(p.x + (slot - ts.x) * 0.5f, p.y + (row_h - ts.y) * 0.5f);
		if (tp.x < p.x + 2.f) tp.x = p.x + 2.f;
		ImU32 col = selected ? on : hot ? hot_col : off;
		draw->AddText(ImVec2(tp.x + 1.f, tp.y), black, tshow);
		draw->AddText(ImVec2(tp.x - 1.f, tp.y), black, tshow);
		draw->AddText(ImVec2(tp.x, tp.y + 1.f), black, tshow);
		draw->AddText(ImVec2(tp.x, tp.y - 1.f), black, tshow);
		draw->AddText(ImVec2(tp.x + 1.f, tp.y + 1.f), black, tshow);
		draw->AddText(ImVec2(tp.x - 1.f, tp.y - 1.f), black, tshow);
		draw->AddText(ImVec2(tp.x + 1.f, tp.y - 1.f), black, tshow);
		draw->AddText(ImVec2(tp.x - 1.f, tp.y + 1.f), black, tshow);
		draw->AddText(tp, col, tshow);
	}
}

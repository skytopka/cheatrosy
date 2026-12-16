#include "gui/pages/world-filters/world_filters.h"
#include "gui/widgets/check-int/check_int.h"
#include "world-cfg/world_cfg.h"

void world_filters(ImGuiWindow* window, ImDrawList* draw, ImU32 accent, ImU32 black, ImU32 inset, float box_h, float drop_h, ImVec2 origin, float w)
{
	wc_group& a = g_wcfg_ui.g[0];
	float step = box_h + 6.f;
	float lab = w - box_h - 6.f;
	if (lab < 1.f) lab = 1.f;
	float y = origin.y;
	ImGui::PushID("##wf");
	ImGui::SetCursorScreenPos(ImVec2(origin.x, y));
	check_int(window, box_h, draw, accent, black, "Hide empty", &a.hide_empty, lab);
	y += step;
	ImGui::SetCursorScreenPos(ImVec2(origin.x, y));
	check_int(window, box_h, draw, accent, black, "Show contents", &a.contents, lab);
	for (int i = 1; i < wg_n; i++) {
		wc_group& g = g_wcfg_ui.g[i];
		g.hide_empty = a.hide_empty;
		g.contents = a.contents;
	}
	ImGui::PopID();
}

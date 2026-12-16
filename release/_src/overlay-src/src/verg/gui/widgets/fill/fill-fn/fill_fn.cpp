#include "gui/widgets/fill/fill-fn/fill_fn.h"
#include "gui/widgets/fill/mix/mix.h"

void fill(ImVec2 pos, ImVec2 size, ImU32 top, ImU32 bot, ImDrawList* draw, float cw, ImVec2 p, float hgt)
{
	float t0 = (p.y - pos.y) / size.y;
	float t1 = (p.y + hgt - pos.y) / size.y;
	ImVec4 ga = ImGui::ColorConvertU32ToFloat4(top);
	ImVec4 gb = ImGui::ColorConvertU32ToFloat4(bot);
	draw->AddRectFilledMultiColor(p, ImVec2(p.x + cw, p.y + hgt), mix(ga, gb, t0), mix(ga, gb, t0), mix(ga, gb, t1), mix(ga, gb, t1));
}

#include "gui/widgets/outlined/outlined.h"
#include "gui/state/state.h"
#include "imgui_internal.h"

void ellipsis(char* dst, int n, const char* s, float max_w)
{
	dst[0] = 0;
	if (!s || n < 2)
		return;
	int i = 0;
	while (s[i] && i < n - 1) {
		dst[i] = s[i];
		++i;
	}
	dst[i] = 0;
	if (max_w < 1.f) {
		dst[0] = 0;
		return;
	}
	if (ImGui::CalcTextSize(dst).x <= max_w)
		return;
	float dots = ImGui::CalcTextSize("...").x;
	if (dots > max_w) {
		dst[0] = 0;
		return;
	}
	while (i > 0) {
		--i;
		dst[i] = 0;
		if (ImGui::CalcTextSize(dst).x + dots <= max_w)
			break;
	}
	int k = 0;
	while (dst[k])
		++k;
	if (k + 4 > n) {
		while (k > 0 && k + 3 >= n) {
			--k;
			dst[k] = 0;
		}
	}
	dst[k] = '.';
	dst[k + 1] = '.';
	dst[k + 2] = '.';
	dst[k + 3] = 0;
}

void outlined(ImDrawList* draw, ImU32 black, ImVec2 p, ImU32 c, const char* s)
{
	ImVec2 rp(IM_ROUND(p.x), IM_ROUND(p.y));
	if (ui_plain) {
		draw->AddText(rp, c, s);
		return;
	}
	draw->AddText(ImVec2(rp.x + 1.f, rp.y), black, s);
	draw->AddText(ImVec2(rp.x - 1.f, rp.y), black, s);
	draw->AddText(ImVec2(rp.x, rp.y + 1.f), black, s);
	draw->AddText(ImVec2(rp.x, rp.y - 1.f), black, s);
	draw->AddText(ImVec2(rp.x + 1.f, rp.y + 1.f), black, s);
	draw->AddText(ImVec2(rp.x - 1.f, rp.y - 1.f), black, s);
	draw->AddText(ImVec2(rp.x + 1.f, rp.y - 1.f), black, s);
	draw->AddText(ImVec2(rp.x - 1.f, rp.y + 1.f), black, s);
	draw->AddText(rp, c, s);
}

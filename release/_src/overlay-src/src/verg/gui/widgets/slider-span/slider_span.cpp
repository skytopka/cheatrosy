#include "gui/widgets/slider-span/slider_span.h"
#include "gui/widgets/outlined/outlined.h"
#include "gui/state/state.h"
#include <cmath>

void slider_span(ImGuiWindow* window, ImDrawList* draw, ImU32 accent, ImU32 black, float box_h, const char* label, ImVec2 p, float w, int* a, int* b, int lo, int hi)
{
	if (*a > *b) {
		int t = *a;
		*a = *b;
		*b = t;
	}
	if (*a < lo) *a = lo;
	if (*b > hi) *b = hi;
	if (*a > *b) *a = *b;
	ImVec2 q(p.x + w, p.y + box_h);
	ImGui::SetCursorScreenPos(p);
	ImGuiID id = window->GetID(label);
	ImRect bb(p, q);
	ImGui::ItemSize(bb);
	if (!ImGui::ItemAdd(bb, id))
		return;
	bool hot = false;
	bool held = false;
	ImGui::ButtonBehavior(bb, id, &hot, &held);
	if (hot || held)
		ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
	float span = hi > lo ? (float)(hi - lo) : 1.f;
	auto at = [&](int v) {
		return p.x + w * ((float)(v - lo) / span);
	};
	static ImGuiID held_id = 0;
	static int grab = 0;
	if (held) {
		float t = (ImGui::GetIO().MousePos.x - p.x) / w;
		if (t < 0.f) t = 0.f;
		if (t > 1.f) t = 1.f;
		int v = lo + (int)(t * span + 0.5f);
		if (held_id != id) {
			held_id = id;
			grab = fabsf(ImGui::GetIO().MousePos.x - at(*a)) <= fabsf(ImGui::GetIO().MousePos.x - at(*b)) ? 0 : 1;
		}
		if (grab == 0) {
			*a = v;
			if (*a > *b) *a = *b;
		} else {
			*b = v;
			if (*b < *a) *b = *a;
		}
	} else if (held_id == id)
		held_id = 0;
	float x0 = IM_ROUND(at(*a));
	float x1 = IM_ROUND(at(*b));
	float line_h = ImGui::GetFontSize();
	char num[32];
	ImFormatString(num, 32, "%d-%d", *a, *b);
	ImVec2 ns = ImGui::CalcTextSize(num);
	char shown[96];
	const char* vis = label;
	char cut[96];
	int n = 0;
	while (label[n] && n < 95 && !(label[n] == '#' && label[n + 1] == '#')) {
		cut[n] = label[n];
		n++;
	}
	cut[n] = 0;
	if (n)
		vis = cut;
	ellipsis(shown, 96, vis, w - ns.x - 22.f);
	float ty = p.y;
	outlined(draw, black, ImVec2(p.x + 2.f, ty), IM_COL32(218, 222, 230, 255), shown);
	outlined(draw, black, ImVec2(q.x - 2.f - ns.x, ty), IM_COL32(218, 222, 230, 255), num);

	float bar_y = IM_ROUND(q.y - 4.f);
	float bar_h = 4.f;
	float bx0 = IM_ROUND(p.x + 1.f);
	float bx1 = IM_ROUND(q.x - 1.f);
	draw->AddRectFilled(ImVec2(bx0, bar_y), ImVec2(bx1, bar_y + bar_h), IM_COL32(28, 29, 37, 255), 2.f);
	if (x1 > x0)
		draw->AddRectFilled(ImVec2(x0, bar_y), ImVec2(x1, bar_y + bar_h), accent, 2.f);

	auto draw_knob = [&](float cx) {
		float kw = 18.f;
		float kh = 14.f;
		float kx0 = IM_ROUND(cx - kw * 0.5f);
		float kx1 = kx0 + kw;
		float ky0 = IM_ROUND(bar_y + (bar_h - kh) * 0.5f);
		float ky1 = ky0 + kh;
		draw->AddRectFilled(ImVec2(kx0, ky0), ImVec2(kx1, ky1), IM_COL32(39, 40, 46, 255), 2.5f);
		draw->AddRect(ImVec2(kx0, ky0), ImVec2(kx1, ky1), IM_COL32(87, 97, 107, 110), 2.5f);
	};
	draw_knob(x0);
	draw_knob(x1);
}

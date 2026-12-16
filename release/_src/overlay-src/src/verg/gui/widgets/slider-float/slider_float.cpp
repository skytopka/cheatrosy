#include "gui/widgets/slider-float/slider_float.h"
#include "gui/widgets/outlined/outlined.h"
#include "gui/widgets/tween/tween.h"
#include "gui/state/state.h"
#include <cmath>

void slider_float(ImGuiWindow* window, ImDrawList* draw, ImU32 accent, ImU32 black, float box_h, const char* label, ImVec2 p, float w, float* v, float lo, float hi)
{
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
	if (held) {
		float t = (ImGui::GetIO().MousePos.x - p.x) / w;
		if (t < 0.f) t = 0.f;
		if (t > 1.f) t = 1.f;
		*v = lo + t * (hi - lo);
	}
	if (*v < lo) *v = lo;
	if (*v > hi) *v = hi;
	*v = floorf(*v * 100.f + 0.5f) / 100.f;
	if (*v < lo) *v = lo;
	if (*v > hi) *v = hi;
	float t = hi > lo ? (*v - lo) / (hi - lo) : 0.f;
	float* shown_t = window->StateStorage.GetFloatRef(id + 1, t);
	*shown_t = tween(*shown_t, t, held ? 36.f : 18.f);

	float line_h = ImGui::GetFontSize();
	char num[16];
	ImFormatString(num, 16, "%.2f", *v);
	ImVec2 ns = ImGui::CalcTextSize(num);
	char shown[96];
	ellipsis(shown, 96, label, w - ns.x - 22.f);
	float ty = p.y;
	outlined(draw, black, ImVec2(p.x + 2.f, ty), IM_COL32(228, 230, 235, 255), shown);
	outlined(draw, black, ImVec2(q.x - 2.f - ns.x, ty), IM_COL32(228, 230, 235, 255), num);

	float bar_h = 4.f;
	float bar_y = IM_ROUND(q.y - 4.f);
	float x0 = IM_ROUND(p.x + 1.f);
	float x1 = IM_ROUND(q.x - 1.f);
	draw->AddRectFilled(ImVec2(x0, bar_y), ImVec2(x1, bar_y + bar_h), IM_COL32(22, 23, 29, 255), 2.f);

	float kw = 15.f;
	float kh = 8.f;
	float track_span = (x1 - x0) - kw;
	if (track_span < 1.f) track_span = 1.f;
	float kx0 = IM_ROUND(x0 + track_span * *shown_t);
	float kx1 = kx0 + kw;
	float ky0 = IM_ROUND(bar_y + (bar_h - kh) * 0.5f);
	float ky1 = ky0 + kh;

	float fill_end = kx0 + kw * 0.5f;
	if (fill_end > x0 + 1.f) {
		draw->AddRectFilled(ImVec2(x0, bar_y), ImVec2(fill_end, bar_y + bar_h), accent, 2.5f);
	}

	draw->AddRectFilled(ImVec2(kx0, ky0), ImVec2(kx1, ky1), held || hot ? IM_COL32(42, 44, 52, 255) : IM_COL32(34, 35, 42, 255), 2.f);
	draw->AddRect(ImVec2(kx0, ky0), ImVec2(kx1, ky1), held || hot ? accent : IM_COL32(87, 97, 107, 110), 2.f);
	float gx = IM_ROUND((kx0 + kx1) * 0.5f);
	float gy0 = ky0 + 2.f;
	float gy1 = ky1 - 2.f;
	ImU32 gcol = IM_COL32(72, 76, 86, 255);
	draw->AddRectFilled(ImVec2(gx - 3.f, gy0), ImVec2(gx - 2.f, gy1), gcol);
	draw->AddRectFilled(ImVec2(gx, gy0), ImVec2(gx + 1.f, gy1), gcol);
	draw->AddRectFilled(ImVec2(gx + 3.f, gy0), ImVec2(gx + 4.f, gy1), gcol);
}

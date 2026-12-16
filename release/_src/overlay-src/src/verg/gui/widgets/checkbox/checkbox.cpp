#include "gui/widgets/checkbox/checkbox.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "gui/widgets/tween/tween.h"
#include "gui/widgets/outlined/outlined.h"
#include "gui/state/state.h"
#include "gui/lazy/lazy.h"

void checkbox(ImGuiWindow* window, float box_h, ImDrawList* draw, ImU32 accent, ImU32 black, const char* label, bool* v, float label_w)
{
	char shown[96];
	ellipsis(shown, 96, label, label_w);
	ImGuiID id = window->GetID(label);
	ImVec2 p = ImGui::GetCursorScreenPos();
	ImVec2 ls = ImGui::CalcTextSize(shown);
	float side = 14.f;
	if (side > box_h * 0.78f) side = IM_ROUND(box_h * 0.78f);
	ImRect bb(p, ImVec2(p.x + side + 8.f + ls.x, p.y + box_h));
	ImGui::ItemSize(bb);
	if (!ImGui::ItemAdd(bb, id))
		return;
	bool hot = false;
	bool held = false;
	if (ImGui::ButtonBehavior(bb, id, &hot, &held))
		*v = !*v;
	if (hot)
		ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
	float* ck = window->StateStorage.GetFloatRef(id + 1, *v ? 1.f : 0.f);
	float* hk = window->StateStorage.GetFloatRef(id + 2, 0.f);
	*ck = tween(*ck, *v ? 1.f : 0.f, 18.f);
	*hk = tween(*hk, hot ? 1.f : 0.f, 20.f);

	ImVec2 a(IM_ROUND(p.x), IM_ROUND(p.y + (box_h - side) * 0.5f));
	ImVec2 b(a.x + side, a.y + side);
	float r = 4.f;

	ImU32 track_off = IM_COL32(20, 21, 26, 255);
	ImU32 track_hot = IM_COL32(52, 46, 20, 255);
	ImU32 track_on = accent;
	auto mix_c = [](ImU32 c0, ImU32 c1, float t) {
		if (t <= 0.f) return c0;
		if (t >= 1.f) return c1;
		auto ch = [&](int sh) {
			float o = (float)((c0 >> sh) & 255);
			float n = (float)((c1 >> sh) & 255);
			return (int)(o + (n - o) * t + 0.5f);
		};
		return IM_COL32(ch(0), ch(8), ch(16), ch(24));
	};

	ImU32 bg = mix_c(mix_c(track_off, track_hot, *hk * (1.f - *ck)), track_on, *ck);
	draw->AddRectFilled(a, b, bg, r);
	ImU32 border = mix_c(IM_COL32(87, 97, 107, 64), accent, *ck);
	draw->AddRect(a, b, border, r - 0.5f);

	if (*ck > 0.05f) {
		ImU32 tc = IM_COL32(0, 0, 0, (int)(255.f * *ck));
		lazy_icon(draw, LI_CHECK, ImVec2((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f), side * 0.45f, tc);
	}

	float text_t = *ck > *hk * 0.45f ? *ck : *hk * 0.45f;
	ImU32 text_col = mix_c(IM_COL32(123, 129, 161, 255), IM_COL32(228, 230, 235, 255), text_t);
	outlined(draw, black, ImVec2(b.x + 8.f, p.y + (box_h - ls.y) * 0.5f), text_col, shown);
	float max_x = ImGui::GetDrawListSharedData()->ClipRectFullscreen.z;
	ImVec2 cr_min = draw->GetClipRectMin();
	ImVec2 cr_max = draw->GetClipRectMax();
	if (cr_max.x > cr_min.x && cr_max.x < max_x) {
		float sep_y = IM_ROUND(p.y + box_h + 2.f);
		draw->AddRectFilled(ImVec2(p.x, sep_y), ImVec2(cr_max.x - 10.f, sep_y + 1.f), IM_COL32(20, 21, 26, 255));
	}
}

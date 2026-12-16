#include "gui/widgets/drop/drop2.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "gui/widgets/tween/tween.h"
#include "gui/widgets/fade/fade_vtx.h"
#include "gui/widgets/outlined/outlined.h"
#include "gui/state/state.h"
#include "gui/lazy/lazy.h"

void drop2(float drop_h, ImGuiWindow* window, float box_h, ImDrawList* draw, ImU32 black, ImU32 inset, ImU32 accent, const char* pop, ImVec2 p, float w, const char** items, int n, bool* on, int* one)
{
	(void)inset;
	ImVec2 q(p.x + w, p.y + drop_h);
	ImGui::SetCursorScreenPos(p);
	ImGui::PushID(pop);
	ImGuiID id = window->GetID("##d");
	ImRect bb(p, q);
	ImGui::ItemSize(bb);
	float list_h = box_h * n + 4.f;
	float* want = window->StateStorage.GetFloatRef(id + 2, 0.f);
	float* da = window->StateStorage.GetFloatRef(id + 3, 0.f);
	if (ImGui::ItemAdd(bb, id)) {
		bool hot = false;
		bool held = false;
		bool pressed = ImGui::ButtonBehavior(bb, id, &hot, &held);
		if (hot)
			ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
		bool open = ImGui::IsPopupOpen(pop);
		if (!open && *want > 0.5f && !pressed)
			*want = 0.f;
		if (pressed)
			*want = *want > 0.5f ? 0.f : 1.f;
		*da = tween(*da, *want > 0.5f ? 1.f : 0.f, 16.f);
		ImU32 track = *want > 0.5f ? IM_COL32(18, 19, 24, 255) : hot ? IM_COL32(14, 15, 20, 255) : IM_COL32(10, 10, 14, 255);
		draw->AddRectFilled(p, q, track, 6.f);
		draw->AddRect(p, q, *want > 0.5f || hot ? IM_COL32(87, 97, 107, 140) : IM_COL32(87, 97, 107, 64), 5.5f);
		char preview[128];
		int at = 0;
		preview[0] = 0;
		if (one) {
			if (*one >= 0 && *one < n)
				at += ImFormatString(preview, 128, "%s", items[*one]);
		} else {
			for (int i = 0; i < n; ++i) {
				if (!on[i]) continue;
				if (at) at += ImFormatString(preview + at, 128 - at, ", %s", items[i]);
				else at += ImFormatString(preview + at, 128 - at, "%s", items[i]);
			}
		}
		if (!at) ImFormatString(preview, 128, "none");
		float max_w = (q.x - 24.f) - (p.x + 10.f);
		char face[128];
		ellipsis(face, 128, preview, max_w);
		ImVec2 ps = ImGui::CalcTextSize(face);
		outlined(draw, black, ImVec2(p.x + 10.f, p.y + (drop_h - ps.y) * 0.5f), IM_COL32(123, 129, 161, 255), face);
		ImVec2 ac(IM_ROUND(q.x - 13.f), IM_ROUND(p.y + drop_h * 0.5f));
		lazy_icon(draw, LI_CHEVRON, ac, 5.f, IM_COL32(87, 97, 107, 255));
		draw->AddRectFilled(ImVec2(p.x, q.y + 2.f), ImVec2(q.x, q.y + 3.f), IM_COL32(20, 21, 26, 255));
	}
	int shown = (int)(*da * list_h + 0.5f);
	if (shown < 1 && (*want > 0.5f || ImGui::IsPopupOpen(pop)))
		shown = 1;
	if (shown > 0) {
		ImGui::SetNextWindowPos(ImVec2(p.x, q.y + 3.f), ImGuiCond_Always);
		ImGui::SetNextWindowSize(ImVec2(w, (float)shown), ImGuiCond_Always);
		if (!ImGui::IsPopupOpen(pop))
			ImGui::OpenPopup(pop);
	}
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(2.f, 2.f));
	ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, 0.f);
	ImGui::PushStyleColor(ImGuiCol_PopupBg, ImVec4(0.f, 0.f, 0.f, 0.f));
	if (ImGui::BeginPopup(pop, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
		ImDrawList* pd = ImGui::GetWindowDrawList();
		pd->Flags |= ImDrawListFlags_AntiAliasedLines | ImDrawListFlags_AntiAliasedLinesUseTex | ImDrawListFlags_AntiAliasedFill;
		ImVec2 pp = ImGui::GetWindowPos();
		ImVec2 psz = ImGui::GetWindowSize();
		pd->AddRectFilled(pp, ImVec2(pp.x + psz.x, pp.y + psz.y), IM_COL32(15, 15, 20, 255), 8.f);
		pd->AddRect(pp, ImVec2(pp.x + psz.x, pp.y + psz.y), IM_COL32(87, 97, 107, 110), 7.5f);
		for (int i = 0; i < n; ++i) {
			ImVec2 ip(pp.x + 3.f, pp.y + 2.f + box_h * i);
			ImVec2 iq(pp.x + psz.x - 3.f, ip.y + box_h);
			ImGui::SetCursorScreenPos(ip);
			ImGui::PushID(i);
			ImGuiID iid = ImGui::GetCurrentWindow()->GetID("##it");
			ImRect ib(ip, iq);
			ImGui::ItemSize(ib);
			if (ImGui::ItemAdd(ib, iid)) {
				bool ih = false;
				bool iheld = false;
				if (ImGui::ButtonBehavior(ib, iid, &ih, &iheld)) {
					if (one) {
						*one = i;
						*want = 0.f;
					} else {
						on[i] = !on[i];
					}
				}
				if (ih)
					ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
				bool sel = one ? (*one == i) : on[i];
				ImU32 tc = sel ? accent : ih ? IM_COL32(218, 222, 230, 255) : IM_COL32(123, 129, 161, 255);
				if (ih)
					pd->AddRectFilled(ip, iq, IM_COL32(26, 28, 33, 255), 6.f);
				float* sk = window->StateStorage.GetFloatRef(iid + 4, sel ? 1.f : 0.f);
				*sk = tween(*sk, sel ? 1.f : 0.f, 16.f);
				char ishow[96];
				float iroom = iq.x - ip.x - 16.f;
				if (iroom < 1.f) iroom = 1.f;
				ellipsis(ishow, 96, items[i], iroom);
				ImVec2 ts = ImGui::CalcTextSize(ishow);
				ImVec2 tp(IM_ROUND(ip.x + 10.f + *sk * 4.f), IM_ROUND(ip.y + (box_h - ts.y) * 0.5f));
				pd->AddText(tp, tc, ishow);
			}
			ImGui::PopID();
		}
		fade_vtx(pd, *da);
		if (*want < 0.5f && *da <= 0.02f)
			ImGui::CloseCurrentPopup();
		ImGui::EndPopup();
	}
	ImGui::PopStyleColor();
	ImGui::PopStyleVar(2);
	ImGui::PopID();
}

#include "gui/widgets/color/color_swatch.h"
#include "gui/state/state.h"

void color_swatch(ImGuiWindow* window, ImDrawList* draw, ImU32 black, ImU32 inset, const char* id, float* c, float x, float y, float box_h)
{
	(void)inset;
	auto rgb_of = [](float h, float s, float v, float* o) {
		float x = h * 6.f;
		int i = (int)x;
		float f = x - (float)i;
		float p = v * (1.f - s);
		float q = v * (1.f - s * f);
		float t = v * (1.f - s * (1.f - f));
		i %= 6;
		if (i == 0) { o[0] = v; o[1] = t; o[2] = p; }
		else if (i == 1) { o[0] = q; o[1] = v; o[2] = p; }
		else if (i == 2) { o[0] = p; o[1] = v; o[2] = t; }
		else if (i == 3) { o[0] = p; o[1] = q; o[2] = v; }
		else if (i == 4) { o[0] = t; o[1] = p; o[2] = v; }
		else { o[0] = v; o[1] = p; o[2] = q; }
	};
	float bw = 26.f;
	float bh = 14.f;
	if (bh > box_h * 0.78f) bh = IM_ROUND(box_h * 0.78f);
	float right_edge = x + box_h * 2.f;
	ImVec2 a(IM_ROUND(right_edge - bw), IM_ROUND(y + (box_h - bh) * 0.5f));
	ImVec2 b(a.x + bw, a.y + bh);
	ImGui::SetCursorScreenPos(a);
	ImGui::PushID(id);
	ImGuiID sid = window->GetID("##s");
	ImRect bb(a, b);
	ImGui::ItemSize(bb);
	if (ImGui::ItemAdd(bb, sid)) {
		bool hot = false;
		bool held = false;
		if (ImGui::ButtonBehavior(bb, sid, &hot, &held))
			ImGui::OpenPopup("##p");
		if (hot)
			ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
		int r = (int)(c[0] * 255.f);
		int g = (int)(c[1] * 255.f);
		int bl = (int)(c[2] * 255.f);
		int al = (int)(c[3] * 255.f);
		ImU32 fill_col = IM_COL32(r, g, bl, (int)(al * 0.88f));
		ImU32 border_col = IM_COL32(r, g, bl, 255);
		draw->AddRectFilled(a, b, fill_col, 4.5f);
		draw->AddRect(a, b, hot ? IM_COL32(255, 255, 255, 255) : border_col, 4.f);
	}
	ImGui::SetNextWindowPos(ImVec2(b.x + 6.f, a.y), ImGuiCond_Always);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8.f, 8.f));
	ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, 0.f);
	ImGui::PushStyleColor(ImGuiCol_PopupBg, ImVec4(0.f, 0.f, 0.f, 0.f));
	if (ImGui::BeginPopup("##p", ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
		ImDrawList* pd = ImGui::GetWindowDrawList();
		pd->Flags |= ImDrawListFlags_AntiAliasedLines | ImDrawListFlags_AntiAliasedLinesUseTex | ImDrawListFlags_AntiAliasedFill;
		pd->ChannelsSplit(2);
		pd->ChannelsSetCurrent(1);
		float mx = c[0] > c[1] ? c[0] : c[1];
		if (c[2] > mx) mx = c[2];
		float mn = c[0] < c[1] ? c[0] : c[1];
		if (c[2] < mn) mn = c[2];
		float d = mx - mn;
		float hue = 0.f, sat = mx > 0.f ? d / mx : 0.f, val = mx;
		if (d > 0.f) {
			if (mx == c[0]) hue = (c[1] - c[2]) / d;
			else if (mx == c[1]) hue = 2.f + (c[2] - c[0]) / d;
			else hue = 4.f + (c[0] - c[1]) / d;
			hue /= 6.f;
			if (hue < 0.f) hue += 1.f;
		}
		float sv = 120.f;
		ImVec2 sp = ImGui::GetCursorScreenPos();
		ImGui::InvisibleButton("##sv", ImVec2(sv, sv));
		if (ImGui::IsItemActive()) {
			sat = (ImGui::GetIO().MousePos.x - sp.x) / sv;
			val = 1.f - (ImGui::GetIO().MousePos.y - sp.y) / sv;
			if (sat < 0.f) sat = 0.f;
			if (sat > 1.f) sat = 1.f;
			if (val < 0.f) val = 0.f;
			if (val > 1.f) val = 1.f;
		}
		float rgb[3];
		rgb_of(hue, 1.f, 1.f, rgb);
		ImU32 pure = IM_COL32((int)(rgb[0] * 255.f), (int)(rgb[1] * 255.f), (int)(rgb[2] * 255.f), 255);
		pd->AddRectFilledMultiColor(sp, ImVec2(sp.x + sv, sp.y + sv), IM_COL32(255, 255, 255, 255), pure, pure, IM_COL32(255, 255, 255, 255));
		pd->AddRectFilledMultiColor(sp, ImVec2(sp.x + sv, sp.y + sv), IM_COL32(0, 0, 0, 0), IM_COL32(0, 0, 0, 0), IM_COL32(0, 0, 0, 255), IM_COL32(0, 0, 0, 255));
		pd->AddRect(sp, ImVec2(sp.x + sv, sp.y + sv), IM_COL32(87, 97, 107, 90));
		pd->AddCircle(ImVec2(sp.x + sat * sv, sp.y + (1.f - val) * sv), 4.f, IM_COL32(255, 255, 255, 255));
		pd->AddCircle(ImVec2(sp.x + sat * sv, sp.y + (1.f - val) * sv), 5.f, black);
		ImGui::SameLine();
		ImVec2 hp = ImGui::GetCursorScreenPos();
		ImGui::InvisibleButton("##h", ImVec2(14.f, sv));
		if (ImGui::IsItemActive()) {
			hue = (ImGui::GetIO().MousePos.y - hp.y) / sv;
			if (hue < 0.f) hue = 0.f;
			if (hue > 1.f) hue = 1.f;
		}
		for (int i = 0; i < 6; i++) {
			float y0 = hp.y + sv * (float)i / 6.f;
			float y1 = hp.y + sv * (float)(i + 1) / 6.f;
			float ca[3], cb[3];
			rgb_of((float)i / 6.f, 1.f, 1.f, ca);
			rgb_of((float)(i + 1) / 6.f, 1.f, 1.f, cb);
			pd->AddRectFilledMultiColor(ImVec2(hp.x, y0), ImVec2(hp.x + 14.f, y1),
				IM_COL32((int)(ca[0] * 255.f), (int)(ca[1] * 255.f), (int)(ca[2] * 255.f), 255),
				IM_COL32((int)(ca[0] * 255.f), (int)(ca[1] * 255.f), (int)(ca[2] * 255.f), 255),
				IM_COL32((int)(cb[0] * 255.f), (int)(cb[1] * 255.f), (int)(cb[2] * 255.f), 255),
				IM_COL32((int)(cb[0] * 255.f), (int)(cb[1] * 255.f), (int)(cb[2] * 255.f), 255));
		}
		pd->AddRect(hp, ImVec2(hp.x + 14.f, hp.y + sv), IM_COL32(87, 97, 107, 90));
		pd->AddRectFilled(ImVec2(hp.x, hp.y + hue * sv - 2.f), ImVec2(hp.x + 14.f, hp.y + hue * sv + 2.f), IM_COL32(255, 255, 255, 255));
		ImVec2 ap(sp.x, sp.y + sv + 8.f);
		ImGui::SetCursorScreenPos(ap);
		ImGui::InvisibleButton("##a", ImVec2(sv + 22.f, 12.f));
		if (ImGui::IsItemActive()) {
			c[3] = (ImGui::GetIO().MousePos.x - ap.x) / (sv + 22.f);
			if (c[3] < 0.f) c[3] = 0.f;
			if (c[3] > 1.f) c[3] = 1.f;
		}
		ImU32 right = IM_COL32((int)(c[0] * 255.f), (int)(c[1] * 255.f), (int)(c[2] * 255.f), 255);
		pd->AddRectFilledMultiColor(ap, ImVec2(ap.x + sv + 22.f, ap.y + 12.f), IM_COL32(0, 0, 0, 255), right, right, IM_COL32(0, 0, 0, 255));
		pd->AddRect(ap, ImVec2(ap.x + sv + 22.f, ap.y + 12.f), IM_COL32(87, 97, 107, 90));
		pd->AddRectFilled(ImVec2(ap.x + c[3] * (sv + 22.f) - 1.f, ap.y), ImVec2(ap.x + c[3] * (sv + 22.f) + 1.f, ap.y + 12.f), IM_COL32(255, 255, 255, 255));
		rgb_of(hue, sat, val, c);
		pd->ChannelsSetCurrent(0);
		ImVec2 pp = ImGui::GetWindowPos();
		ImVec2 psz = ImGui::GetWindowSize();
		pd->AddRectFilled(pp, ImVec2(pp.x + psz.x, pp.y + psz.y), IM_COL32(10, 11, 15, 255), 10.f);
		pd->AddRect(pp, ImVec2(pp.x + psz.x, pp.y + psz.y), IM_COL32(87, 97, 107, 110), 9.5f);
		pd->ChannelsMerge();
		ImGui::EndPopup();
	}
	ImGui::PopStyleColor();
	ImGui::PopStyleVar(2);
	ImGui::PopID();
}

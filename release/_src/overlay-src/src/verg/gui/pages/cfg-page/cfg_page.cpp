#include "gui/pages/cfg-page/cfg_page.h"
#include "gui/widgets/drop/drop2.h"
#include "gui/widgets/outlined/outlined.h"
#include "gui/state/state.h"
#include "cfg-io/cfg_io.h"
#include <cstring>

void cfg_page(ImGuiWindow* window, ImDrawList* draw, ImU32 accent, ImU32 black, ImU32 inset, float box_h, float drop_h, ImVec2 origin, float w)
{
	(void)accent;
	(void)inset;
	static char names[24][40];
	static const char* items[24];
	static int n = 0;
	static int sel = -1;
	static char typed[40];
	static int listed = 0;
	auto refresh = [&]() {
		char blob[24 * 41];
		blob[0] = 0;
		cfg_io(0, nullptr, blob, (int)sizeof blob);
		n = 0;
		for (int i = 0; blob[i] && n < 24;) {
			int m = 0;
			while (blob[i] && blob[i] != '\n' && m < 39)
				names[n][m++] = blob[i++];
			names[n][m] = 0;
			if (blob[i] == '\n')
				i++;
			if (m) {
				items[n] = names[n];
				n++;
			}
		}
		if (sel >= n)
			sel = n ? 0 : -1;
		listed = 1;
	};
	if (!listed)
		refresh();
	const char* none_item = "none";
	static int none_sel = -1;
	float y = origin.y;
	drop2(drop_h, window, box_h, draw, black, inset, accent, "##cfg", origin, w, n ? items : &none_item, n ? n : 1, nullptr, n ? &sel : &none_sel);
	y += drop_h + 6.f;
	ImVec2 ia(origin.x, y);
	ImVec2 ib(origin.x + w, y + box_h);
	ImGui::SetCursorScreenPos(ia);
	ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.06f, 0.06f, 0.08f, 1.f));
	ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(0.09f, 0.09f, 0.12f, 1.f));
	ImGui::PushStyleColor(ImGuiCol_FrameBgActive, ImVec4(0.11f, 0.11f, 0.15f, 1.f));
	ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(ui_text));
	ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 6.f);
	ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(10.f, (box_h - ImGui::GetFontSize()) * 0.5f));
	ImGui::SetNextItemWidth(w);
	ImGui::InputText("##cfgname", typed, sizeof typed);
	ImGui::PopStyleVar(2);
	ImGui::PopStyleColor(4);
	draw->AddRect(ia, ib, IM_COL32(87, 97, 107, 74), 5.5f);
	y += box_h + 6.f;
	auto press = [&](const char* id, const char* label, float x, float bw) {
		ImVec2 a(IM_ROUND(x), IM_ROUND(y));
		ImVec2 b(a.x + bw, a.y + box_h);
		ImGui::SetCursorScreenPos(a);
		ImGuiID nid = window->GetID(id);
		ImRect r(a, b);
		ImGui::ItemSize(r);
		bool hit = false;
		if (ImGui::ItemAdd(r, nid)) {
			bool hot = false;
			bool held = false;
			hit = ImGui::ButtonBehavior(r, nid, &hot, &held);
			if (hot)
				ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
			draw->AddRectFilled(a, b, held ? IM_COL32(34, 36, 46, 255) : hot ? IM_COL32(26, 28, 36, 255) : IM_COL32(18, 19, 25, 255), 6.f);
			draw->AddRect(a, b, hot ? accent : IM_COL32(87, 97, 107, 84), 5.5f);
			ImVec2 ts = ImGui::CalcTextSize(label);
			outlined(draw, black, ImVec2(a.x + (bw - ts.x) * 0.5f, a.y + (box_h - ts.y) * 0.5f), hot ? IM_COL32(255, 255, 255, 255) : ui_text, label);
		}
		return hit;
	};
	auto picked = [&]() -> const char* {
		if (typed[0])
			return typed;
		if (sel >= 0 && sel < n)
			return names[sel];
		return nullptr;
	};
	if (press("##load", "Load", origin.x, w)) {
		const char* nm = picked();
		if (nm && cfg_io(2, nm, nullptr, 0)) {
			int k = 0;
			for (; nm[k] && k < 39; k++)
				typed[k] = nm[k];
			typed[k] = 0;
		}
	}
	y += box_h + 6.f;
	float half = (w - 6.f) * 0.5f;
	if (press("##del", "Delete", origin.x, half)) {
		const char* nm = picked();
		if (nm && cfg_io(3, nm, nullptr, 0)) {
			typed[0] = 0;
			sel = -1;
			listed = 0;
		}
	}
	if (press("##save", "Save", origin.x + half + 6.f, half)) {
		const char* nm = picked();
		if (nm && cfg_io(1, nm, nullptr, 0)) {
			int k = 0;
			for (; nm[k] && k < 39; k++)
				typed[k] = nm[k];
			typed[k] = 0;
			listed = 0;
		}
	}
}

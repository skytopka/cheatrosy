#include "gui/pages/world-display/world_display.h"
#include "gui/widgets/check-int/check_int.h"
#include "gui/widgets/slider/slider_int.h"
#include "gui/widgets/color-u32/color_swatch_u32.h"
#include "esp-cache/esp_cache.h"
#include "world-cfg/world_cfg.h"

void world_display(ImGuiWindow* window, ImDrawList* draw, ImU32 accent, ImU32 black, ImU32 inset, float box_h, ImVec2 origin, float w, int side)
{
	world_cfg& c = g_wcfg_ui;
	wc_el wc_group::* const els[] = { &wc_group::title, &wc_group::name, &wc_group::count, &wc_group::price, &wc_group::total, &wc_group::dist };
	const char* names[] = { "Title", "Name", "Count", "Price", "Total", "Distance" };
	float step = box_h + 6.f;
	float lab = w - box_h * 2.f - 6.f;
	if (lab < 1.f) lab = 1.f;
	float y = origin.y;
	ImGui::PushID(side == 0 ? "##wd0" : "##wd1");
	if (side == 0) {
		for (int i = 0; i < 6; i++) {
			wc_el e = c.g[0].*els[i];
			ImGui::SetCursorScreenPos(ImVec2(origin.x, y));
			check_int(window, box_h, draw, accent, black, names[i], &e.on, lab);
			color_swatch_u32(window, draw, black, inset, names[i], &e.col, origin.x + w - box_h * 2.f, y, box_h);
			for (int k = 0; k < wg_n; k++) {
				wc_el& t = c.g[k].*els[i];
				t.on = e.on;
				t.col = e.col;
			}
			y += step;
		}
		int owner = c.g[0].owner.on;
		ImGui::SetCursorScreenPos(ImVec2(origin.x, y));
		check_int(window, box_h, draw, accent, black, "Owner", &owner, lab);
		y += step;
		int dot = c.g[0].dot;
		ImGui::SetCursorScreenPos(ImVec2(origin.x, y));
		check_int(window, box_h, draw, accent, black, "Rarity dot", &dot, lab);
		y += step;
		int tags = c.g[0].tags;
		ImGui::SetCursorScreenPos(ImVec2(origin.x, y));
		check_int(window, box_h, draw, accent, black, "Tags", &tags, lab);
		for (int k = 0; k < wg_n; k++) {
			c.g[k].owner.on = owner;
			c.g[k].dot = dot;
			c.g[k].tags = tags;
		}
	} else {
		slider_int(window, draw, accent, black, box_h, "Max distance", ImVec2(origin.x, y), w, &c.dist, 10, 1000);
		y += step;
		slider_int(window, draw, accent, black, box_h, "Text size", ImVec2(origin.x, y), w, &c.size, 8, 24);
		y += step;
		slider_int(window, draw, accent, black, box_h, "Opacity", ImVec2(origin.x, y), w, &c.alpha, 10, 100);
		y += step;
		ImGui::SetCursorScreenPos(ImVec2(origin.x, y));
		check_int(window, box_h, draw, accent, black, "Plate", &c.plate, lab);
		y += step;
		int probe = 0;
		ImGui::SetCursorScreenPos(ImVec2(origin.x, y));
		check_int(window, box_h, draw, accent, black, "Probe", &probe, lab);
		if (probe)
			g_world_probe.store(1);
	}
	ImGui::PopID();
}

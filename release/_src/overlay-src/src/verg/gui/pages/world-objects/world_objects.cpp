#include "gui/pages/world-objects/world_objects.h"
#include "gui/widgets/check-int/check_int.h"
#include "gui/widgets/color-u32/color_swatch_u32.h"
#include "gui/widgets/drop/drop2.h"
#include "gui/widgets/slider/slider_int.h"
#include "world-cfg/world_cfg.h"

void world_objects(ImGuiWindow* window, ImDrawList* draw, ImU32 accent, ImU32 black, ImU32 inset, float box_h, float drop_h, ImVec2 origin, float w, int side)
{
	world_cfg& c = g_wcfg_ui;
	wc_group& g = c.g[wg_ground];
	struct obj {
		const char* name;
		int cat[3];
	};
	static const obj objs[9] = {
		{ "Loot", { wc_loot, wc_cash, -1 } },
		{ "Bushes / Cargo", { wc_cargo, wc_bcargo, -1 } },
		{ "Bags", { wc_bag, wc_vloot, -1 } },
		{ "Containers", { wc_container, wc_safe, -1 } },
		{ "Furniture", { wc_furn, -1, -1 } },
		{ "Shelves", { wc_shelf, -1, -1 } },
		{ "Storages", { wc_storage, -1, -1 } },
		{ "Cars", { wc_vehicle, -1, -1 } },
		{ "Events", { wc_event, wc_grenade, -1 } },
	};
	const char* rare_items[] = { "All", "Common", "Uncommon", "Rare", "Epic", "Legendary", "Exotic" };
	const char* parts[] = { "Name", "Count", "Price", "Distance", "Title", "Total", "Owner", "Tags" };
	static const char* pops[9] = { "##p0", "##p1", "##p2", "##p3", "##p4", "##p5", "##p6", "##p7", "##p8" };
	float step = box_h + 6.f;
	float lab = w - box_h * 2.f - 6.f;
	if (lab < 1.f) lab = 1.f;
	float y = origin.y;
	if (g.min_rare < 0 || g.min_rare > 6) g.min_rare = 0;
	ImGui::PushID(side == 0 ? "##wo0" : "##wo1");
	int n0 = side == 0 ? 0 : 5;
	int n1 = side == 0 ? 5 : 9;
	for (int n = n0; n < n1; n++) {
		const obj& o = objs[n];
		int on = c.cat_on[o.cat[0]];
		unsigned col = c.cat_col[o.cat[0]];
		unsigned m = c.cat_show[o.cat[0]];
		bool part[ws_n];
		for (int i = 0; i < ws_n; i++)
			part[i] = (m & (1u << i)) != 0;
		ImGui::SetCursorScreenPos(ImVec2(origin.x, y));
		check_int(window, box_h, draw, accent, black, o.name, &on, lab);
		color_swatch_u32(window, draw, black, inset, o.name, &col, origin.x + w - box_h * 2.f, y, box_h);
		y += step;
		drop2(drop_h, window, box_h, draw, black, inset, accent, pops[n], ImVec2(origin.x, y), w, parts, ws_n, part, nullptr);
		y += drop_h + 6.f;
		m = 0;
		for (int i = 0; i < ws_n; i++)
			if (part[i])
				m |= 1u << i;
		for (int k : o.cat) {
			if (k < 0)
				continue;
			c.cat_on[k] = on;
			c.cat_col[k] = col;
			c.cat_show[k] = m;
		}
	}
	if (side == 0) {
		float tick = w - box_h - 6.f;
		if (tick < 1.f) tick = 1.f;
		ImGui::SetCursorScreenPos(ImVec2(origin.x, y));
		check_int(window, box_h, draw, accent, black, "Laundry workbenches", &c.cat_on[wc_laundry], tick);
	} else {
		int d = c.cat_dist[wc_loot] > 0 ? c.cat_dist[wc_loot] : c.dist;
		slider_int(window, draw, accent, black, box_h, "Loot distance", ImVec2(origin.x, y), w, &d, 10, 500);
		c.cat_dist[wc_loot] = c.cat_dist[wc_cash] = d;
		c.cat_dist[wc_cargo] = c.cat_dist[wc_bcargo] = 0;
		y += step;
		drop2(drop_h, window, box_h, draw, black, inset, accent, "##rare", ImVec2(origin.x, y), w, rare_items, 7, nullptr, &g.min_rare);
		y += drop_h + 6.f;
		slider_int(window, draw, accent, black, box_h, "Min price", ImVec2(origin.x, y), w, &g.min_price, 0, 5000);
		y += step;
		float tick = w - box_h - 6.f;
		if (tick < 1.f) tick = 1.f;
		ImGui::SetCursorScreenPos(ImVec2(origin.x, y));
		check_int(window, box_h, draw, accent, black, "Hide taken", &g.hide_taken, tick);
	}
	ImGui::PopID();
}

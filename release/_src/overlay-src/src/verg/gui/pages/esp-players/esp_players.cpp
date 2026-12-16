#include "gui/pages/esp-players/esp_players.h"
#include "gui/widgets/checkbox/checkbox.h"
#include "gui/widgets/drop/drop2.h"
#include "gui/widgets/color/color_swatch.h"
#include "gui/state/state.h"
#include "esp-cache/esp_cache.h"
#include "flag-read/flag_read.h"
#include "cfg-io/cfg_io.h"
#include "gui/widgets/slider/slider_int.h"

extern "C" int  sng_get_esp_max_dist(void);
extern "C" void sng_set_esp_max_dist(int metres);

void esp_players(ImGuiWindow* window, ImDrawList* draw, ImU32 accent, ImU32 black, ImU32 inset, float box_h, float drop_h, ImVec2 origin, float w, int side)
{
	static bool box = false;
	static bool fill = false;
	static bool skel = true;
	static bool head = false;
	static bool name = true;
	static bool cat = false;
	static bool dist_on = true;
	static bool sources = false;
	static bool item = true;
	static int box_type = 0;
	static bool item_part[2] = { true, true };
	static float box_col[4] = { 1.f, 1.f, 1.f, 1.f };
	static float fill_col[4] = { 1.f, 1.f, 1.f, 0x59 / 255.f };
	static float skel_col[4] = { 1.f, 1.f, 1.f, 1.f };
	static float head_col[4] = { 1.f, 1.f, 1.f, 1.f };
	static float name_col[4] = { 1.f, 1.f, 1.f, 1.f };
	static float dist_col[4] = { 1.f, 1.f, 1.f, 1.f };
	static float item_col[4] = { 1.f, 1.f, 1.f, 1.f };
	static bool skip_fac = false;
	static bool friends = false;
	static int friend_mode = 0;
	static float friend_col[4] = { 0.4f, 1.f, 0.55f, 1.f };
	static bool fac_on[3] = { true, true, true };
	static float fac_box[3][4] = { { 64.f / 255.f, 140.f / 255.f, 1.f, 1.f }, { 1.f, 150.f / 255.f, 30.f / 255.f, 1.f }, { 1.f, 1.f, 1.f, 1.f } };
	static float fac_name[3][4] = { { 64.f / 255.f, 140.f / 255.f, 1.f, 1.f }, { 1.f, 150.f / 255.f, 30.f / 255.f, 1.f }, { 1.f, 1.f, 1.f, 1.f } };
	static bool fac_el[3][6] = {
		{ true, true, true, true, true, true },
		{ true, true, true, true, true, true },
		{ true, true, true, true, true, true }
	};
	static bool flags = false;
	static bool flag_on[11] = { true, true, true, true, true, true, true, true, true, true, true };
	static float flag_col[4] = { 1.f, 1.f, 1.f, 1.f };
	static bool cham = false;
	static float cham_col[4] = { 1.f, 0.f, 0.f, 1.f };
	static bool cham_wall = false;
	static float cham_wall_col[4] = { 0.f, 0.65f, 1.f, 1.f };
	static bool target_hl = true;
	static float target_col[4] = { 252.f / 255.f, 213.f / 255.f, 1.f / 255.f, 1.f };
	static int  s_esp_max_m = 300;
	static int cfg_seen = 0;
	int cfg_rev = g_cfg_rev.load();
	if (cfg_rev != cfg_seen) {
		auto take = [](unsigned c, float* o) {
			o[0] = (c & 255) / 255.f;
			o[1] = ((c >> 8) & 255) / 255.f;
			o[2] = ((c >> 16) & 255) / 255.f;
			o[3] = ((c >> 24) & 255) / 255.f;
		};
		box = g_cfg_esp.box != 0;
		fill = g_cfg_esp.fill != 0;
		skel = g_cfg_esp.skel != 0;
		head = g_cfg_esp.head != 0;
		name = g_cfg_esp.name != 0;
		cat = g_cfg_esp.cat != 0;
		dist_on = g_cfg_esp.dist != 0;
		s_esp_max_m = sng_get_esp_max_dist();
		sources = g_cfg_esp.sources != 0;
		item = g_cfg_esp.item != 0;
		box_type = g_cfg_esp.box_type;
		if (box_type == 0) box_type = 1; /* corner brackets only */
		item_part[0] = (g_cfg_esp.item_mode & 1) != 0;
		item_part[1] = (g_cfg_esp.item_mode & 2) != 0;
		take(g_cfg_esp.box_col, box_col);
		take(g_cfg_esp.fill_col, fill_col);
		take(g_cfg_esp.skel_col, skel_col);
		take(g_cfg_esp.head_col, head_col);
		take(g_cfg_esp.name_col, name_col);
		if (g_cfg_esp.dist_col)
			take(g_cfg_esp.dist_col, dist_col);
		take(g_cfg_esp.item_col, item_col);
		skip_fac = g_cfg_esp.skip_fac != 0;
		friends = g_cfg_esp.friend_on != 0;
		friend_mode = g_cfg_esp.friend_mode;
		if (g_cfg_esp.friend_col)
			take(g_cfg_esp.friend_col, friend_col);
		cham = g_cfg_esp.chams != 0;
		cham_wall = g_cfg_esp.cham_wall != 0;
		if (g_cfg_esp.cham_col)
			take(g_cfg_esp.cham_col, cham_col);
		if (g_cfg_esp.cham_wall_col)
			take(g_cfg_esp.cham_wall_col, cham_wall_col);
		flags = g_cfg_esp.flags != 0;
		take(g_cfg_esp.flag_col, flag_col);
		for (int i = 0; i < 3; i++) {
			fac_on[i] = g_cfg_esp.fac_on[i] != 0;
			take(g_cfg_esp.fac_box[i], fac_box[i]);
			take(g_cfg_esp.fac_name[i], fac_name[i]);
			for (int b = 0; b < 6; b++)
				fac_el[i][b] = (g_cfg_esp.fac_el[i] & (1u << b)) != 0;
		}
		const unsigned flag_bit_l[11] = {
			fl_knocked, fl_reload, fl_armor, fl_melee, fl_cuffing,
			fl_cuffed, fl_arrest, fl_surrender, fl_crouch, fl_sprint, fl_vehicle
		};
		for (int i = 0; i < 11; i++)
			flag_on[i] = (g_cfg_esp.flag_mask & flag_bit_l[i]) != 0;
		cfg_seen = cfg_rev;
	}
	float step = box_h + 6.f;
	float lab = w - box_h - 6.f;
	if (lab < 1.f) lab = 1.f;
	float y = origin.y;
	auto pack = [](const float* c) {
		auto b = [](float x) {
			int v = (int)(x * 255.f);
			if (v < 0) v = 0;
			if (v > 255) v = 255;
			return v;
		};
		return (unsigned)b(c[0]) | ((unsigned)b(c[1]) << 8) | ((unsigned)b(c[2]) << 16) | ((unsigned)b(c[3]) << 24);
	};
	auto check = [&](const char* label, bool* v, float* col) {
		ImGui::SetCursorScreenPos(ImVec2(origin.x, y));
		checkbox(window, box_h, draw, accent, black, label, v, col ? lab - box_h * 2.f - 6.f : lab);
		if (col)
			color_swatch(window, draw, black, inset, label, col, origin.x + w - box_h * 2.f, y, box_h);
		y += step;
	};
	const char* box_items[] = { "Bounding", "Cornered" };
	const char* item_items[] = { "Icon", "Text" };
	const char* fac_name_s[] = { "Cop", "Robber", "Citizen" };
	const char* el_items[] = { "Box", "Fill", "Skeleton", "Head", "Name", "Item" };
	const char* flag_items[] = { "Knocked", "Reload", "Armor", "Melee", "Cuffing", "Cuffed", "Arrest", "Surrender", "Crouch", "Sprint", "Vehicle" };
	const unsigned flag_bit[11] = {
		fl_knocked, fl_reload, fl_armor, fl_melee, fl_cuffing,
		fl_cuffed, fl_arrest, fl_surrender, fl_crouch, fl_sprint, fl_vehicle
	};
	static const char* fac_pop[] = { "##fc0", "##fc1", "##fc2" };

	if (side == 0) {
		check("Box", &box, box_col);
		drop2(drop_h, window, box_h, draw, black, inset, accent, "##box_type", ImVec2(origin.x, y), w, box_items, 2, nullptr, &box_type);
		y += drop_h + 6.f;
		check("Box fill", &fill, fill_col);
		check("Skeleton", &skel, skel_col);
		check("Head dot", &head, head_col);
		check("Chams", &cham, cham_col);
		check("Target highlight", &target_hl, target_col);
		check("Name", &name, name_col);
		check("Distance", &dist_on, dist_col);
		check("Category", &cat, nullptr);
		check("Sources", &sources, nullptr);
		check("Item", &item, item_col);
		drop2(drop_h, window, box_h, draw, black, inset, accent, "##item_show", ImVec2(origin.x, y), w, item_items, 2, item_part, nullptr);
		y += drop_h + 6.f;
		slider_int(window, draw, accent, black, box_h, "ESP max distance (m)",
		           ImVec2(origin.x, y), w, &s_esp_max_m, 10, 1000);
		y += step;
	} else {
		ImGui::SetCursorScreenPos(ImVec2(origin.x, y));
		checkbox(window, box_h, draw, accent, black, "Skip my faction", &skip_fac, lab);
		y += step;
		if (friend_mode < 0) friend_mode = 0;
		if (friend_mode > 1) friend_mode = 1;
		float friend_lab = friend_mode == 1 ? lab - box_h * 2.f - 6.f : lab;
		if (friend_lab < 1.f) friend_lab = 1.f;
		ImGui::SetCursorScreenPos(ImVec2(origin.x, y));
		checkbox(window, box_h, draw, accent, black, "Friends", &friends, friend_lab);
		if (friend_mode == 1)
			color_swatch(window, draw, black, inset, "##friend_col", friend_col, origin.x + w - box_h * 2.f, y, box_h);
		y += step;
		const char* friend_items[] = { "Skip", "Color" };
		drop2(drop_h, window, box_h, draw, black, inset, accent, "##friend_mode", ImVec2(origin.x, y), w, friend_items, 2, nullptr, &friend_mode);
		y += drop_h + 6.f;
		float fac_lab = w - box_h * 4.f - 18.f;
		if (fac_lab < 1.f) fac_lab = 1.f;
		for (int i = 0; i < 3; i++) {
			ImGui::PushID(i);
			ImGui::SetCursorScreenPos(ImVec2(origin.x, y));
			checkbox(window, box_h, draw, accent, black, fac_name_s[i], &fac_on[i], fac_lab);
			color_swatch(window, draw, black, inset, "name", fac_name[i], origin.x + w - box_h * 4.f - 6.f, y, box_h);
			color_swatch(window, draw, black, inset, "box", fac_box[i], origin.x + w - box_h * 2.f, y, box_h);
			y += step;
			drop2(drop_h, window, box_h, draw, black, inset, accent, fac_pop[i], ImVec2(origin.x, y), w, el_items, 6, fac_el[i], nullptr);
			y += drop_h + 6.f;
			ImGui::PopID();
		}
		check("Flags", &flags, flag_col);
		drop2(drop_h, window, box_h, draw, black, inset, accent, "##flags", ImVec2(origin.x, y), w, flag_items, 11, flag_on, nullptr);
	}
	g_esp_box.store(box ? 1 : 0);
	g_esp_box_type.store(1);
	g_esp_fill.store(fill ? 1 : 0);
	g_esp_skel.store(skel ? 1 : 0);
	g_esp_name.store(name ? 1 : 0);
	g_esp_cat.store(cat ? 1 : 0);
	g_esp_dist.store(dist_on ? 1 : 0);
	g_esp_dist_col.store(pack(dist_col));
	g_esp_head.store(head ? 1 : 0);
	g_cham_on.store(cham ? 1 : 0);
	g_cham_mat.store(0);
	g_cham_col.store(pack(cham_col));
	g_cham_wall.store(cham_wall ? 1 : 0);
	g_cham_wall_col.store(pack(cham_wall_col));
	g_esp_target_hl.store(target_hl ? 1 : 0);
	g_esp_target_col.store(pack(target_col));
	g_esp_dbg.store(sources ? 1 : 0);
	g_esp_item.store(item ? 1 : 0);
	g_esp_item_mode.store((item_part[0] ? 1 : 0) | (item_part[1] ? 2 : 0));
	g_esp_box_col.store(pack(box_col));
	g_esp_fill_col.store(pack(fill_col));
	g_esp_skel_col.store(pack(skel_col));
	g_esp_name_col.store(pack(name_col));
	g_esp_head_col.store(pack(head_col));
	g_esp_item_col.store(pack(item_col));
	g_cfg_esp.box = box ? 1 : 0;
	g_cfg_esp.fill = fill ? 1 : 0;
	g_cfg_esp.skel = skel ? 1 : 0;
	g_cfg_esp.head = head ? 1 : 0;
	g_cfg_esp.name = name ? 1 : 0;
	g_cfg_esp.cat = cat ? 1 : 0;
	g_cfg_esp.dist = dist_on ? 1 : 0;
	g_cfg_esp.dist_col = pack(dist_col);
	g_cfg_esp.sources = sources ? 1 : 0;
	g_cfg_esp.item = item ? 1 : 0;
	g_cfg_esp.box_type = 1;
	g_cfg_esp.item_mode = (item_part[0] ? 1 : 0) | (item_part[1] ? 2 : 0);
	g_cfg_esp.box_col = pack(box_col);
	g_cfg_esp.fill_col = pack(fill_col);
	g_cfg_esp.skel_col = pack(skel_col);
	g_cfg_esp.head_col = pack(head_col);
	g_cfg_esp.name_col = pack(name_col);
	g_cfg_esp.item_col = pack(item_col);
	g_cfg_esp.chams = cham ? 1 : 0;
	g_cfg_esp.cham_wall = cham_wall ? 1 : 0;
	g_cfg_esp.cham_col = pack(cham_col);
	g_cfg_esp.cham_wall_col = pack(cham_wall_col);
	g_esp_skip_fac.store(skip_fac ? 1 : 0);
	unsigned flag_mask = 0;
	g_esp_friend.store(friends ? 1 : 0);
	g_esp_friend_mode.store(friend_mode);
	g_esp_friend_col.store(pack(friend_col));
	for (int i = 0; i < 3; i++) {
		unsigned bits = 0;
		for (int b = 0; b < 6; b++)
			if (fac_el[i][b])
				bits |= 1u << b;
		g_esp_fac_on[i].store(fac_on[i] ? 1 : 0);
		g_esp_fac_box[i].store(pack(fac_box[i]));
		g_esp_fac_name[i].store(pack(fac_name[i]));
		g_esp_fac_el[i].store(bits);
	}
	for (int i = 0; i < 11; i++)
		if (flag_on[i])
			flag_mask |= flag_bit[i];
	g_esp_flag_mask.store(flags ? flag_mask : 0);
	g_esp_flag_col.store(pack(flag_col));
	g_cfg_esp.skip_fac = skip_fac ? 1 : 0;
	g_cfg_esp.flags = flags ? 1 : 0;
	g_cfg_esp.flag_col = pack(flag_col);
	g_cfg_esp.flag_mask = flag_mask;
	g_cfg_esp.friend_on = friends ? 1 : 0;
	g_cfg_esp.friend_mode = friend_mode;
	g_cfg_esp.friend_col = pack(friend_col);
	for (int i = 0; i < 3; i++) {
		g_cfg_esp.fac_on[i] = fac_on[i] ? 1 : 0;
		g_cfg_esp.fac_box[i] = pack(fac_box[i]);
		g_cfg_esp.fac_name[i] = pack(fac_name[i]);
		unsigned bits = 0;
		for (int b = 0; b < 6; b++)
			if (fac_el[i][b])
				bits |= 1u << b;
		g_cfg_esp.fac_el[i] = bits;
	}
	sng_set_esp_max_dist(s_esp_max_m);
}

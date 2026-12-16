#include "gui/pages/screen-page/screen_page.h"
#include "gui/widgets/checkbox/checkbox.h"

/* sng: bridges to our g_cfg so this page's sng sub-tab can publish state. */
extern "C" void sng_set_fast_loot(int on, int mode);
extern "C" void sng_set_anti_flash(int on);
extern "C" void sng_set_hide_crosshair(int on);
extern "C" int  sng_get_fast_loot(int* mode_out);
extern "C" int  sng_get_anti_flash(void);
extern "C" int  sng_get_hide_crosshair(void);
extern "C" void sng_set_auto_loot(int on, int key, unsigned mask);
extern "C" int  sng_get_auto_loot(int* key_out, unsigned* mask_out);
extern "C" int  sng_get_auto_loot_last_count(void);
extern "C" int  sng_get_auto_loot_last_info(int* age_ms_out);

#include "gui/widgets/drop/drop2.h"
#include "gui/widgets/slider/slider_int.h"
#include "gui/widgets/slider-float/slider_float.h"
#include "gui/widgets/slider-span/slider_span.h"
#include "gui/widgets/color/color_swatch.h"
#include "gui/widgets/outlined/outlined.h"
#include "gui/state/state.h"
#include "esp-cache/esp_cache.h"
#include "cam-mod/cam_mod.h"
#include "cfg-io/cfg_io.h"
#include <Windows.h>
#include <cstdio>

void screen_page(ImGuiWindow* window, ImDrawList* draw, ImU32 accent, ImU32 black, ImU32 inset, float box_h, float drop_h, ImVec2 origin, float w, int side)
{
	static bool radar = false;
	static bool map_esp = true;
	static bool fc_on = false;
	static int fc_key = VK_F3;
	static int fc_mode = 0;
	static float fc_speed = 12.f;
	static int fc_listen = 0, fc_arm = 0;
	static bool fov_on = false;
	static int fov_key = 0;
	static int fov_mode = 0;
	static int fov_val = 90;
	static int fov_listen = 0, fov_arm = 0;
	static int scr_seen = -1;
	int scr_rev = g_cfg_rev.load();
	if (scr_seen != scr_rev) {
		scr_seen = scr_rev;
		radar    = g_scr_radar.load() != 0;
		map_esp  = g_map_esp_on.load() != 0;
		fc_on    = g_fc_on.load() != 0;
		fc_key   = g_fc_key.load();
		fc_mode  = g_fc_mode.load();
		fc_speed = g_fc_speed.load();
		fov_on   = g_fov_on.load() != 0;
		fov_key  = g_fov_key.load();
		fov_mode = g_fov_mode.load();
		fov_val  = g_fov_val.load();
		if (fov_val < 40 || fov_val > 140) fov_val = 90;
		if (fc_speed < 1.f || fc_speed > 60.f) fc_speed = 12.f;
	}
	static bool arrow = false;
	static int range = 500;
	static int dist = 120;
	static int world_a = 0;
	static int world_b = 500;
	static bool rwho[3] = { true, true, true };
	static bool awho[3] = { true, true, true };
	static bool rpart[5] = { true, false, true, true, false };
	static bool apart[5] = { true, true, true, true, true };
	static float acol[4] = { 1.f, 1.f, 1.f, 1.f };
	float step = box_h + 6.f;
	float lab = w - box_h - 6.f;
	if (lab < 1.f)
		lab = 1.f;
	float y = origin.y;
	static bool fly = false;
	static bool noclip = false;
	static int fly_key = 0;
	static float fly_speed = 8.f;
	static int clip_key = 0;
	static int fly_listen = 0;
	static int clip_listen = 0;
	static int fly_arm = 0;
	static int clip_arm = 0;
	auto key_name = [](int k, int listening, char* kb) -> const char* {
		if (listening) return "...";
		if (k == VK_LBUTTON) return "mouse1";
		if (k == VK_RBUTTON) return "mouse2";
		if (k == VK_MBUTTON) return "mouse3";
		if (k == VK_XBUTTON1) return "mouse4";
		if (k == VK_XBUTTON2) return "mouse5";
		if (k == VK_SHIFT || k == VK_LSHIFT || k == VK_RSHIFT) return "shift";
		if (k == VK_CONTROL || k == VK_LCONTROL || k == VK_RCONTROL) return "ctrl";
		if (k == VK_MENU || k == VK_LMENU || k == VK_RMENU) return "alt";
		if (k == VK_SPACE) return "space";
		if (k == VK_TAB) return "tab";
		if (k == VK_CAPITAL) return "caps";
		if (k == VK_BACK) return "back";
		if (k == VK_RETURN) return "enter";
		if (k == VK_INSERT) return "ins";
		if (k == VK_DELETE) return "del";
		if (k == VK_HOME) return "home";
		if (k == VK_END) return "end";
		if (k == VK_PRIOR) return "pgup";
		if (k == VK_NEXT) return "pgdn";
		if (k >= VK_F1 && k <= VK_F12) { std::snprintf(kb, 8, "f%d", k - VK_F1 + 1); return kb; }
		if (k >= 'A' && k <= 'Z') { kb[0] = (char)(k - 'A' + 'a'); kb[1] = 0; return kb; }
		if (k >= '0' && k <= '9') { kb[0] = (char)k; kb[1] = 0; return kb; }
		if (k > 0) { std::snprintf(kb, 8, "vk%d", k); return kb; }
		return "none";
	};
	auto poll = [](int* listening, int* armed, int* k) {
		if (!*listening) return;
		if (*armed) {
			if (!(GetAsyncKeyState(VK_LBUTTON) & 0x8000))
				*armed = 0;
			return;
		}
		for (int vk = 1; vk < 256; vk++) {
			if (!(GetAsyncKeyState(vk) & 0x8000))
				continue;
			if (vk == VK_LBUTTON)
				continue;
			*listening = 0;
			*k = vk == VK_ESCAPE ? 0 : vk;
			break;
		}
	};
	auto bind_at = [&](const char* id, int k, int listening, int* listen, int* armed, float y0) {
		char kb[8];
		const char* kn = key_name(k, listening, kb);
		float bw = ImGui::CalcTextSize(kn).x + 16.f;
		if (bw < box_h + 10.f) bw = box_h + 10.f;
		float bx = origin.x + w - bw;
		ImVec2 ba(IM_ROUND(bx), IM_ROUND(y0));
		ImVec2 bb(ba.x + bw, ba.y + box_h);
		ImGui::SetCursorScreenPos(ba);
		ImGuiID idn = window->GetID(id);
		ImRect br(ba, bb);
		ImGui::ItemSize(br);
		if (ImGui::ItemAdd(br, idn)) {
			bool hot = false;
			bool held = false;
			if (ImGui::ButtonBehavior(br, idn, &hot, &held)) {
				if (*listen) {
					*listen = 0;
					*armed = 0;
				} else {
					*listen = 1;
					*armed = 1;
				}
			}
			if (hot)
				ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
			draw->AddRectFilled(ba, bb, hot || listening ? IM_COL32(28, 30, 38, 255) : IM_COL32(18, 19, 25, 255), 6.f);
			draw->AddRect(ba, bb, listening ? accent : IM_COL32(87, 97, 107, 90), 5.5f);
			ImVec2 ts = ImGui::CalcTextSize(kn);
			outlined(draw, black, ImVec2(ba.x + (bw - ts.x) * 0.5f, ba.y + (box_h - ts.y) * 0.5f), listening ? accent : IM_COL32(163, 168, 174, 255), kn);
		}
	};
	auto row_lab = [&](int k, int listening) {
		char kb[8];
		const char* kn = key_name(k, listening, kb);
		float bw = ImGui::CalcTextSize(kn).x + 12.f;
		if (bw < box_h + 8.f) bw = box_h + 8.f;
		float n = w - bw - 6.f;
		if (n < 1.f) n = 1.f;
		return n;
	};
	poll(&fly_listen, &fly_arm, &fly_key);
	poll(&clip_listen, &clip_arm, &clip_key);
	poll(&fc_listen, &fc_arm, &fc_key);
	poll(&fov_listen, &fov_arm, &fov_key);
	const char* who_items[] = { "Cop", "Robber", "Citizen" };
	const char* radar_parts[] = { "Dot", "Flags", "Distance", "Nick", "Weapon" };
	const char* arrow_parts[] = { "Arrow", "Flags", "Distance", "Nick", "Weapon" };
	if (side == 0) {
		ImGui::SetCursorScreenPos(ImVec2(origin.x, y));
		checkbox(window, box_h, draw, accent, black, "Fly", &fly, row_lab(fly_key, fly_listen));
		bind_at("##flykey", fly_key, fly_listen, &fly_listen, &fly_arm, y);
		y += step;
		slider_float(window, draw, accent, black, box_h, "Speed", ImVec2(origin.x, y), w, &fly_speed, 1.f, 30.f);
		y += step;
		ImGui::SetCursorScreenPos(ImVec2(origin.x, y));
		checkbox(window, box_h, draw, accent, black, "Noclip", &noclip, row_lab(clip_key, clip_listen));
		bind_at("##clipkey", clip_key, clip_listen, &clip_listen, &clip_arm, y);
	} else if (side == 4) {
		const char* fc_modes[] = { "Toggle", "Hold" };
		const char* fov_modes[] = { "Always", "Toggle", "Hold" };
		ImGui::SetCursorScreenPos(ImVec2(origin.x, y));
		checkbox(window, box_h, draw, accent, black, "FreeCam", &fc_on, row_lab(fc_key, fc_listen));
		bind_at("##fckey", fc_key, fc_listen, &fc_listen, &fc_arm, y);
		y += step;
		drop2(drop_h, window, box_h, draw, black, inset, accent, "##fcmode", ImVec2(origin.x, y), w, fc_modes, 2, nullptr, &fc_mode);
		y += drop_h + 6.f;
		slider_float(window, draw, accent, black, box_h, "FreeCam Speed", ImVec2(origin.x, y), w, &fc_speed, 1.f, 60.f);
		y += step;
		ImGui::SetCursorScreenPos(ImVec2(origin.x, y));
		checkbox(window, box_h, draw, accent, black, "FOV Changer", &fov_on, row_lab(fov_key, fov_listen));
		bind_at("##fovkey", fov_key, fov_listen, &fov_listen, &fov_arm, y);
		y += step;
		drop2(drop_h, window, box_h, draw, black, inset, accent, "##fovmode", ImVec2(origin.x, y), w, fov_modes, 3, nullptr, &fov_mode);
		y += drop_h + 6.f;
		slider_int(window, draw, accent, black, box_h, "Camera FOV", ImVec2(origin.x, y), w, &fov_val, 40, 130);
		y += step;
		char cstat[96];
		std::snprintf(cstat, sizeof cstat, "FreeCam: %s  |  FOV: %s",
			g_fc_active.load() ? "ACTIVE" : (fc_on ? "armed" : "off"),
			g_fov_active.load() ? "LIVE" : (fov_on ? "armed" : "off"));
		outlined(draw, black, ImVec2(origin.x, y), (g_fc_active.load() || g_fov_active.load()) ? accent : IM_COL32(150, 155, 175, 255), cstat);
	} else if (side == 1) {
		ImGui::SetCursorScreenPos(ImVec2(origin.x, y));
		checkbox(window, box_h, draw, accent, black, "Radar", &radar, lab);
		y += step;
		ImGui::SetCursorScreenPos(ImVec2(origin.x, y));
		checkbox(window, box_h, draw, accent, black, "Fullscreen Map ESP", &map_esp, lab);
		y += step;
		slider_int(window, draw, accent, black, box_h, "Range", ImVec2(origin.x, y), w, &range, 20, 500);
		y += step;
		drop2(drop_h, window, box_h, draw, black, inset, accent, "##rwho", ImVec2(origin.x, y), w, who_items, 3, rwho, nullptr);
		y += drop_h + 6.f;
		drop2(drop_h, window, box_h, draw, black, inset, accent, "##rpart", ImVec2(origin.x, y), w, radar_parts, 5, rpart, nullptr);
	} else if (side == 2) {
		float alab = lab - box_h * 2.f - 6.f;
		if (alab < 1.f)
			alab = 1.f;
		ImGui::SetCursorScreenPos(ImVec2(origin.x, y));
		checkbox(window, box_h, draw, accent, black, "Offscreen arrow", &arrow, alab);
		color_swatch(window, draw, black, inset, "arrow", acol, origin.x + w - box_h * 2.f, y, box_h);
		y += step;
		drop2(drop_h, window, box_h, draw, black, inset, accent, "##awho", ImVec2(origin.x, y), w, who_items, 3, awho, nullptr);
		y += drop_h + 6.f;
		slider_int(window, draw, accent, black, box_h, "Distance on screen", ImVec2(origin.x, y), w, &dist, 20, 500);
		y += step;
		drop2(drop_h, window, box_h, draw, black, inset, accent, "##apart", ImVec2(origin.x, y), w, arrow_parts, 5, apart, nullptr);
		y += drop_h + 6.f;
		slider_span(window, draw, accent, black, box_h, "World##scr", ImVec2(origin.x, y), w, &world_a, &world_b, 0, 500);
	} else {
		/* sng tab: fast loot, anti-flash, hide crosshair, auto-loot by rarity on keybind.
		   State persists in our g_cfg via the bridge. */
		static bool s_fast_loot = false;
		static bool s_anti_flash = false;
		static bool s_hide_cross = false;
		static int  s_fast_loot_mode = 0;
		static bool s_auto_loot = false;
		static int  s_auto_loot_key = 0x42; /* 'B' */
		static int  s_al_listen = 0;
		static int  s_al_arm = 0;
		static bool s_al_rarities[6] = { false, false, false, true, true, true };
		static int  s_sng_seen_rev = -1;
		int cur_rev = g_cfg_rev.load();
		if (s_sng_seen_rev != cur_rev) {
			s_sng_seen_rev = cur_rev;
			s_fast_loot  = sng_get_fast_loot(&s_fast_loot_mode) != 0;
			s_anti_flash = sng_get_anti_flash() != 0;
			s_hide_cross = sng_get_hide_crosshair() != 0;
			unsigned rmask = 0;
			s_auto_loot = sng_get_auto_loot(&s_auto_loot_key, &rmask) != 0;
			for (int r = 0; r < 6; ++r)
				s_al_rarities[r] = (rmask & (1u << r)) != 0;
		}
		poll(&s_al_listen, &s_al_arm, &s_auto_loot_key);
		const char* fl_modes[] = { "Instant (opcode)", "Fast (descriptor)", "Off" };
		const char* rarity_items[] = { "Common", "Uncommon", "Rare", "Epic", "Legendary", "Exotic" };

		ImGui::SetCursorScreenPos(ImVec2(origin.x, y));
		checkbox(window, box_h, draw, accent, black, "Fast loot", &s_fast_loot, lab);
		y += step;
		drop2(drop_h, window, box_h, draw, black, inset, accent, "##fl_mode", ImVec2(origin.x, y), w, fl_modes, 3, nullptr, &s_fast_loot_mode);
		y += drop_h + 6.f;
		ImGui::SetCursorScreenPos(ImVec2(origin.x, y));
		checkbox(window, box_h, draw, accent, black, "Anti-flash", &s_anti_flash, lab);
		y += step;
		ImGui::SetCursorScreenPos(ImVec2(origin.x, y));
		checkbox(window, box_h, draw, accent, black, "Hide default crosshair", &s_hide_cross, lab);
		y += step;
		ImGui::SetCursorScreenPos(ImVec2(origin.x, y));
		checkbox(window, box_h, draw, accent, black, "Auto loot by rarity", &s_auto_loot, row_lab(s_auto_loot_key, s_al_listen));
		bind_at("##al_key", s_auto_loot_key, s_al_listen, &s_al_listen, &s_al_arm, y);
		y += step;
		drop2(drop_h, window, box_h, draw, black, inset, accent, "##al_rarities", ImVec2(origin.x, y), w, rarity_items, 6, s_al_rarities, nullptr);
		y += drop_h + 6.f;

		unsigned out_rmask = 0;
		int r_cnt = 0;
		for (int r = 0; r < 6; ++r)
			if (s_al_rarities[r]) { out_rmask |= (1u << r); r_cnt++; }

		int age_ms = -1;
		int last_cnt = sng_get_auto_loot_last_info(&age_ms);
		char al_info[96];
		if (age_ms >= 0 && age_ms < 5000 && last_cnt > 0)
			std::snprintf(al_info, sizeof al_info, "Last pull: %d items  (%d rarities)", last_cnt, r_cnt);
		else if (last_cnt > 0)
			std::snprintf(al_info, sizeof al_info, "%d rarities armed  (last pull: %d)", r_cnt, last_cnt);
		else
			std::snprintf(al_info, sizeof al_info, "%d rarities armed  |  Keybinds HUD: %s", r_cnt, g_kb_on ? "ON" : "OFF");
		outlined(draw, black, ImVec2(origin.x, y), (age_ms >= 0 && age_ms < 2000 && last_cnt > 0) ? accent : IM_COL32(150, 155, 175, 255), al_info);

		sng_set_fast_loot(s_fast_loot ? 1 : 0, s_fast_loot_mode);
		sng_set_anti_flash(s_anti_flash ? 1 : 0);
		sng_set_hide_crosshair(s_hide_cross ? 1 : 0);
		sng_set_auto_loot(s_auto_loot ? 1 : 0, s_auto_loot_key, out_rmask);
	}
	g_fly_on.store(fly ? 1 : 0);
	g_noclip_on.store(noclip ? 1 : 0);
	g_fly_key.store(fly_key);
	g_fly_speed.store(fly_speed);
	g_noclip_key.store(clip_key);
	auto bits3 = [](const bool* b) {
		return (unsigned)((b[0] ? 1 : 0) | (b[1] ? 2 : 0) | (b[2] ? 4 : 0));
	};
	auto bits5 = [](const bool* b) {
		unsigned m = 0;
		for (int i = 0; i < 5; i++)
			if (b[i])
				m |= 1u << i;
		return m;
	};
	auto pack = [](const float* c) {
		auto b = [](float x) {
			int v = (int)(x * 255.f);
			if (v < 0) v = 0;
			if (v > 255) v = 255;
			return v;
		};
		return (unsigned)b(c[0]) | ((unsigned)b(c[1]) << 8) | ((unsigned)b(c[2]) << 16) | ((unsigned)b(c[3]) << 24);
	};
	g_scr_radar.store(radar ? 1 : 0);
	g_map_esp_on.store(map_esp ? 1 : 0);
	g_fc_on.store(fc_on ? 1 : 0);
	g_fc_key.store(fc_key);
	g_fc_mode.store(fc_mode);
	g_fc_speed.store(fc_speed);
	g_fov_on.store(fov_on ? 1 : 0);
	g_fov_key.store(fov_key);
	g_fov_mode.store(fov_mode);
	g_fov_val.store(fov_val);
	g_scr_arrow.store(arrow ? 1 : 0);
	g_scr_radar_range.store(range);
	g_scr_radar_who.store(bits3(rwho));
	g_scr_radar_mask.store(bits5(rpart));
	g_scr_arrow_dist.store(dist);
	g_scr_world_a.store(world_a);
	g_scr_world_b.store(world_b);
	g_scr_arrow_who.store(bits3(awho));
	g_scr_arrow_mask.store(bits5(apart));
	g_scr_arrow_col.store(pack(acol));
}

#include "gui/pages/aim-tab/aim_tab.h"
#include "gui/widgets/checkbox/checkbox.h"
#include "gui/widgets/drop/drop2.h"
#include "gui/widgets/slider/slider_int.h"
#include "gui/widgets/slider-float/slider_float.h"
#include "gui/widgets/outlined/outlined.h"
#include "gui/widgets/color/color_swatch.h"
#include "gui/state/state.h"
#include "esp-cache/esp_cache.h"
#include "cfg-io/cfg_io.h"
#include "config.hpp"
#include <Windows.h>

void aim_tab(ImGuiWindow* window, ImDrawList* draw, ImU32 accent, ImU32 black, ImU32 inset, float box_h, float drop_h, ImVec2 origin, float w, int side)
{
	struct set {
		bool on = false;
		int key = VK_RBUTTON;
		int listen = 0;
		int arm = 0;
		bool recoil = false;
		bool spread = false;
		bool fov_on = false;
		int fov_r = 150;
		int fov_style = 1;
		float fov_col[4] = { 1.f, 1.f, 1.f, 1.f };
		bool who[3] = { true, true, true };
		int bone = 0;
		int bone_mode = 0;
		bool pool[4] = { true, true, true, true };
		bool rand_bone = false;
		int rand_us = 200000;
		bool hit_on = false;
		int hit_pct = 100;
		bool sticky = false;
		bool skip_ko = false;
		bool closest = false;
		int dist = 1000;
		bool tracer = false;
		float tracer_col[4] = { 1.f, 1.f, 1.f, 1.f };
		bool skip_team = true;
		bool pred = false;
		float smooth = 2.f;
		float speed = 5.f;
		int pred_x = 1;
		int pred_y = 1;
	};
	struct tb_set {
		bool on = false;
		int mode = 0;
		int key = 0;
		int listen = 0;
		int arm = 0;
		bool who[3] = { true, true, true };
		bool bones[6] = { true, false, false, false, false, false };
		int delay_ms = 15;
		int cd_ms = 120;
		int scale = 85;
		int dist = 300;
		int hit_pct = 100;
		bool skip_team = true;
		bool skip_friends = true;
		bool skip_ko = true;
		bool skip_veh = true;
		bool req_ads = false;
	};
	static set sa;
	static set ab;
	static tb_set tb;
	static int primed = 0;
	static bool pson = false;
	static bool pbot = false;
	if (!primed) {
		ab.key = 0;
		primed = 1;
	}
	static int cfg_seen = 0;
	int cfg_rev = g_cfg_rev.load();
	auto pull_tb = [](tb_set& s, const cfg_tb& c) {
		s.on = c.on != 0;
		s.mode = c.mode;
		s.key = c.key;
		for (int i = 0; i < 3; i++)
			s.who[i] = (c.who & (1 << i)) != 0;
		for (int i = 0; i < 6; i++)
			s.bones[i] = (c.bones & (1u << i)) != 0;
		s.delay_ms = c.delay_ms;
		s.cd_ms = c.cd_ms;
		s.scale = c.scale;
		s.dist = c.dist;
		s.hit_pct = c.hit_pct;
		s.skip_team = c.skip_team != 0;
		s.skip_friends = c.skip_friends != 0;
		s.skip_ko = c.skip_ko != 0;
		s.skip_veh = c.skip_veh != 0;
		s.req_ads = c.req_ads != 0;
	};
	auto push_tb = [](const tb_set& s, cfg_tb& c) {
		c.on = s.on ? 1 : 0;
		c.mode = s.mode;
		c.key = s.key;
		c.who = (s.who[0] ? 1 : 0) | (s.who[1] ? 2 : 0) | (s.who[2] ? 4 : 0);
		unsigned bm = 0;
		for (int i = 0; i < 6; i++)
			if (s.bones[i])
				bm |= 1u << i;
		c.bones = bm;
		c.delay_ms = s.delay_ms;
		c.cd_ms = s.cd_ms;
		c.scale = s.scale;
		c.dist = s.dist;
		c.hit_pct = s.hit_pct;
		c.skip_team = s.skip_team ? 1 : 0;
		c.skip_friends = s.skip_friends ? 1 : 0;
		c.skip_ko = s.skip_ko ? 1 : 0;
		c.skip_veh = s.skip_veh ? 1 : 0;
		c.req_ads = s.req_ads ? 1 : 0;
	};
	auto pull = [](set& s, const cfg_aim& c) {
		auto take = [](unsigned v, float* o) {
			o[0] = (v & 255) / 255.f;
			o[1] = ((v >> 8) & 255) / 255.f;
			o[2] = ((v >> 16) & 255) / 255.f;
			o[3] = ((v >> 24) & 255) / 255.f;
		};
		s.on = c.on != 0;
		s.key = c.key;
		s.recoil = c.recoil != 0;
		s.spread = c.spread != 0;
		s.fov_on = c.fov_on != 0;
		s.fov_r = c.fov_r;
		s.fov_style = c.fov_style;
		take(c.fov_col, s.fov_col);
		for (int i = 0; i < 3; i++)
			s.who[i] = (c.who & (1 << i)) != 0;
		s.bone = c.bone;
		s.bone_mode = c.bone_mode;
		for (int i = 0; i < 4; i++)
			s.pool[i] = (c.pool & (1 << i)) != 0;
		s.rand_bone = c.rand_bone != 0;
		s.rand_us = c.rand_us;
		s.hit_on = c.hit_on != 0;
		s.hit_pct = c.hit_pct;
		s.sticky = c.sticky != 0;
		s.skip_ko = c.skip_ko != 0;
		s.pred = c.pred != 0;
		s.dist = c.dist;
		s.tracer = c.tracer != 0;
		take(c.tracer_col, s.tracer_col);
		s.skip_team = c.skip_team != 0;
		s.smooth = c.smooth / 100.f;
		s.speed = c.speed / 100.f;
		s.pred_x = c.pred_x;
		s.pred_y = c.pred_y;
	};
	auto push = [](const set& s, cfg_aim& c) {
		auto pack = [](const float* col) {
			auto b = [](float x) {
				int v = (int)(x * 255.f);
				if (v < 0) v = 0;
				if (v > 255) v = 255;
				return v;
			};
			return (unsigned)b(col[0]) | ((unsigned)b(col[1]) << 8) | ((unsigned)b(col[2]) << 16) | ((unsigned)b(col[3]) << 24);
		};
		c.on = s.on ? 1 : 0;
		c.key = s.key;
		c.recoil = s.recoil ? 1 : 0;
		c.spread = s.spread ? 1 : 0;
		c.fov_on = g_cfg.aim_draw_fov ? 1 : 0;
		c.fov_r = s.fov_r;
		c.fov_style = s.fov_style;
		c.fov_col = pack(s.fov_col);
		c.who = (s.who[0] ? 1 : 0) | (s.who[1] ? 2 : 0) | (s.who[2] ? 4 : 0);
		c.bone = s.bone;
		c.bone_mode = s.bone_mode;
		c.pool = 0;
		for (int i = 0; i < 4; i++)
			if (s.pool[i])
				c.pool |= 1 << i;
		c.rand_bone = s.rand_bone ? 1 : 0;
		c.rand_us = s.rand_us;
		c.hit_on = s.hit_on ? 1 : 0;
		c.hit_pct = s.hit_pct;
		c.sticky = s.sticky ? 1 : 0;
		c.skip_ko = s.skip_ko ? 1 : 0;
		c.pred = s.pred ? 1 : 0;
		c.closest = s.closest ? 1 : 0;
		c.dist = s.dist;
		c.tracer = s.tracer ? 1 : 0;
		c.tracer_col = pack(s.tracer_col);
		c.skip_team = s.skip_team ? 1 : 0;
		c.smooth = (int)(s.smooth * 100.f + 0.5f);
		c.speed = (int)(s.speed * 100.f + 0.5f);
		c.pred_x = s.pred_x;
		c.pred_y = s.pred_y;
	};
	if (cfg_rev != cfg_seen) {
		pull(sa, g_cfg_sa);
		pull(ab, g_cfg_ab);
		pull_tb(tb, g_cfg_tb);
		cfg_seen = cfg_rev;
	}
	push(sa, g_cfg_sa);
	push(ab, g_cfg_ab);
	push_tb(tb, g_cfg_tb);
	const char* who_items[] = { "Cop", "Robber", "Citizen" };
	const char* fov_styles[] = { "Polygon", "Circle", "Pulse" };
	const char* bone_items[] = { "Head", "Neck", "Chest", "Body" };
	const char* tb_bone_items[] = { "Head", "Neck", "Chest", "Body", "Arms", "Legs" };
	const char* tb_modes[] = { "Hold key", "Toggle key", "Always on" };
	const char* mode_items[] = { "Part", "Closest" };
	auto clamp_set = [](set& s) {
		if (s.fov_style < 0) s.fov_style = 0;
		if (s.fov_style > 2) s.fov_style = 2;
		if (s.bone < 0) s.bone = 0;
		if (s.bone > 3) s.bone = 3;
		if (s.bone_mode < 0) s.bone_mode = 0;
		if (s.bone_mode > 1) s.bone_mode = 1;
		if (s.rand_us < 1000) s.rand_us = 1000;
		if (s.rand_us > 1000000) s.rand_us = 1000000;
		if (s.hit_pct < 1) s.hit_pct = 1;
		if (s.hit_pct > 100) s.hit_pct = 100;
		if (s.smooth < 1.f) s.smooth = 1.f;
		if (s.smooth > 4.f) s.smooth = 4.f;
		if (s.speed < 1.f) s.speed = 1.f;
		if (s.speed > 10.f) s.speed = 10.f;
		if (s.pred_x < 1) s.pred_x = 1;
		if (s.pred_x > 5) s.pred_x = 5;
		if (s.pred_y < 1) s.pred_y = 1;
		if (s.pred_y > 5) s.pred_y = 5;
	};
	auto clamp_tb = [](tb_set& s) {
		if (s.mode < 0) s.mode = 0;
		if (s.mode > 2) s.mode = 2;
		if (s.delay_ms < 0) s.delay_ms = 0;
		if (s.delay_ms > 250) s.delay_ms = 250;
		if (s.cd_ms < 20) s.cd_ms = 20;
		if (s.cd_ms > 1000) s.cd_ms = 1000;
		if (s.scale < 40) s.scale = 40;
		if (s.scale > 125) s.scale = 125;
		if (s.dist < 10) s.dist = 10;
		if (s.dist > 1000) s.dist = 1000;
		if (s.hit_pct < 1) s.hit_pct = 1;
		if (s.hit_pct > 100) s.hit_pct = 100;
	};
	clamp_set(sa);
	clamp_set(ab);
	clamp_tb(tb);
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
		if (k == VK_CAPITAL) return "caps";
		if (k == VK_TAB) return "tab";
		if (k == VK_SPACE) return "space";
		if (k == VK_BACK) return "back";
		if (k == VK_RETURN) return "enter";
		if (k == VK_INSERT) return "ins";
		if (k == VK_DELETE) return "del";
		if (k == VK_HOME) return "home";
		if (k == VK_END) return "end";
		if (k == VK_PRIOR) return "pgup";
		if (k == VK_NEXT) return "pgdn";
		if (k >= VK_F1 && k <= VK_F12) { ImFormatString(kb, 8, "f%d", k - VK_F1 + 1); return kb; }
		if (k >= 'A' && k <= 'Z') { kb[0] = (char)(k - 'A' + 'a'); kb[1] = 0; return kb; }
		if (k >= '0' && k <= '9') { kb[0] = (char)k; kb[1] = 0; return kb; }
		if (k > 0) { ImFormatString(kb, 8, "vk%d", k); return kb; }
		return "none";
	};
	auto poll = [](int* listening, int* armed, int* k) {
		if (!*listening) return;
		if (*armed) {
			if (!(GetAsyncKeyState(VK_LBUTTON) & 0x8000))
				*armed = 0;
			return;
		}
		/* sng: allow mouse1 as a bind by requiring a 300 ms hold — distinguishes
		   "click to open this keybind" from "I want mouse1 as the bind". Short
		   clicks still cancel listening mode. Other keys bind on first press. */
		static int    s_lbutton_hold_key = 0;  /* which "listening" is tracking */
		static ULONGLONG s_lbutton_start = 0;
		for (int vk = 1; vk < 256; vk++) {
			if (!(GetAsyncKeyState(vk) & 0x8000))
				continue;
			if (vk == VK_LBUTTON) {
				/* Track hold duration against this specific listening slot */
				if (s_lbutton_hold_key != (int)(uintptr_t)k) {
					s_lbutton_hold_key = (int)(uintptr_t)k;
					s_lbutton_start = GetTickCount64();
				}
				if (GetTickCount64() - s_lbutton_start >= 300) {
					*listening = 0;
					*armed     = 1;    /* don't re-trigger as a UI click */
					*k = VK_LBUTTON;
					s_lbutton_hold_key = 0;
					break;
				}
				return;  /* keep listening until hold threshold */
			}
			*listening = 0;
			*k = vk == VK_ESCAPE ? 0 : vk;
			s_lbutton_hold_key = 0;
			break;
		}
		/* No key held — reset LBUTTON tracker so next hold starts clean. */
		if (!(GetAsyncKeyState(VK_LBUTTON) & 0x8000))
			s_lbutton_hold_key = 0;
	};
	auto bind_at = [&](const char* id, int* k, int* listening, int* armed, float y0) {
		char kb[8];
		const char* kn = key_name(*k, *listening, kb);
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
				if (*listening) {
					*listening = 0;
					*armed = 0;
				} else {
					*listening = 1;
					*armed = 1;
				}
			}
			if (hot)
				ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
			draw->AddRectFilled(ba, bb, hot || *listening ? IM_COL32(28, 30, 38, 255) : IM_COL32(18, 19, 25, 255), 6.f);
			draw->AddRect(ba, bb, *listening ? accent : IM_COL32(87, 97, 107, 90), 5.5f);
			ImVec2 ts = ImGui::CalcTextSize(kn);
			outlined(draw, black, ImVec2(ba.x + (bw - ts.x) * 0.5f, ba.y + (box_h - ts.y) * 0.5f), *listening ? accent : IM_COL32(163, 168, 174, 255), kn);
		}
	};
	auto panel_options = [&](set& s, const char* aim_name) {
		char kb[8];
		const char* kn = key_name(s.key, s.listen, kb);
		float bw = ImGui::CalcTextSize(kn).x + 14.f;
		if (bw < box_h + 8.f) bw = box_h + 8.f;
		float aim_lab = w - bw - box_h - 10.f;
		if (aim_lab < 1.f) aim_lab = 1.f;
		float y = origin.y;
		float step = box_h + 6.f;
		float lab = w - box_h - 6.f;
		if (lab < 1.f) lab = 1.f;
		ImGui::SetCursorScreenPos(ImVec2(origin.x, y));
		checkbox(window, box_h, draw, accent, black, aim_name, &s.on, aim_lab);
		bind_at("##key", &s.key, &s.listen, &s.arm, y);
		y += step;
		ImGui::SetCursorScreenPos(ImVec2(origin.x, y));
		checkbox(window, box_h, draw, accent, black, "Prediction", &s.pred, lab);
		y += step;
		ImGui::SetCursorScreenPos(ImVec2(origin.x, y));
		checkbox(window, box_h, draw, accent, black, "Team check", &s.skip_team, lab);
		y += step;

		/* sng: wall check — g_cfg.aim_visible_only → g_aim_los_on, consumed by
		 * aim_part.cpp. LOS cache from rr_los (PhysicsScene snapshot). Fails
		 * open on stale cache to avoid aim stalling after scene load. */
		ImGui::SetCursorScreenPos(ImVec2(origin.x, y));
		checkbox(window, box_h, draw, accent, black, "Visible only", &g_cfg.aim_visible_only, lab);
		y += step;
		ImGui::SetCursorScreenPos(ImVec2(origin.x, y));
		checkbox(window, box_h, draw, accent, black, "Draw FOV", &g_cfg.aim_draw_fov, lab);
		color_swatch(window, draw, black, inset, "##fovcol", s.fov_col, origin.x + w - box_h * 2.f, y, box_h);
		y += step;
		ImGui::SetCursorScreenPos(ImVec2(origin.x, y));
		checkbox(window, box_h, draw, accent, black, "Sticky aim", &s.sticky, lab);
		y += step;
		ImGui::SetCursorScreenPos(ImVec2(origin.x, y));
		checkbox(window, box_h, draw, accent, black, side ? "Skip downed players" : "Skip knocked players", &s.skip_ko, lab);
		y += step;
		if (!side) {
			ImGui::SetCursorScreenPos(ImVec2(origin.x, y));
			checkbox(window, box_h, draw, accent, black, "Target closest", &s.closest, lab);
			y += step;
			ImGui::SetCursorScreenPos(ImVec2(origin.x, y));
			checkbox(window, box_h, draw, accent, black, "Random bone", &s.rand_bone, lab);
			y += step;
			ImGui::SetCursorScreenPos(ImVec2(origin.x, y));
			checkbox(window, box_h, draw, accent, black, "Hitchance", &s.hit_on, lab);
			y += step;
		}
		ImGui::SetCursorScreenPos(ImVec2(origin.x, y));
		checkbox(window, box_h, draw, accent, black, "Aim tracer", &s.tracer, lab);
		color_swatch(window, draw, black, inset, "##trcol", s.tracer_col, origin.x + w - box_h * 2.f, y, box_h);
		y += step;
		ImGui::SetCursorScreenPos(ImVec2(origin.x, y));
		checkbox(window, box_h, draw, accent, black, "No recoil", &s.recoil, lab);
		y += step;
		ImGui::SetCursorScreenPos(ImVec2(origin.x, y));
		checkbox(window, box_h, draw, accent, black, "No spread", &s.spread, lab);
		y += step;
		if (!side) {
			drop2(drop_h, window, box_h, draw, black, inset, accent, "##bone_mode", ImVec2(origin.x, y), w, mode_items, 2, nullptr, &s.bone_mode);
			y += drop_h + 6.f;
		}
		if (!side && s.bone_mode == 1)
			drop2(drop_h, window, box_h, draw, black, inset, accent, "##aim_bones", ImVec2(origin.x, y), w, bone_items, 4, s.pool, nullptr);
		else
			drop2(drop_h, window, box_h, draw, black, inset, accent, "##aim_bone", ImVec2(origin.x, y), w, bone_items, 4, nullptr, &s.bone);
	};
	auto panel_settings = [&](set& s) {
		float y = origin.y;
		float step = box_h + 6.f;
		if (side) {
			slider_float(window, draw, accent, black, box_h, "Smoothing", ImVec2(origin.x, y), w, &s.smooth, 1.f, 4.f);
			y += step;
			slider_float(window, draw, accent, black, box_h, "Speed", ImVec2(origin.x, y), w, &s.speed, 1.f, 10.f);
			y += step;
		}
		slider_int(window, draw, accent, black, box_h, "Max distance", ImVec2(origin.x, y), w, &s.dist, 50, 2000);
		y += step;
		slider_int(window, draw, accent, black, box_h, "FOV size", ImVec2(origin.x, y), w, &s.fov_r, 20, 500);
		y += step;
		drop2(drop_h, window, box_h, draw, black, inset, accent, "##fov_style", ImVec2(origin.x, y), w, fov_styles, 3, nullptr, &s.fov_style);
		y += drop_h + 6.f;
		drop2(drop_h, window, box_h, draw, black, inset, accent, "##aim_who", ImVec2(origin.x, y), w, who_items, 3, s.who, nullptr);
		y += drop_h + 6.f;
		if (!side) {
			slider_int(window, draw, accent, black, box_h, "Chance", ImVec2(origin.x, y), w, &s.hit_pct, 1, 100);
			y += step;
			slider_int(window, draw, accent, black, box_h, "Interval", ImVec2(origin.x, y), w, &s.rand_us, 1000, 1000000);
			y += step;
		}
	};
	auto panel_tb_options = [&]() {
		char kb[8];
		const char* kn = key_name(tb.key, tb.listen, kb);
		float bw = ImGui::CalcTextSize(kn).x + 14.f;
		if (bw < box_h + 8.f) bw = box_h + 8.f;
		float aim_lab = w - bw - box_h - 10.f;
		if (aim_lab < 1.f) aim_lab = 1.f;
		float y = origin.y;
		float step = box_h + 6.f;
		float lab = w - box_h - 6.f;
		if (lab < 1.f) lab = 1.f;
		ImGui::SetCursorScreenPos(ImVec2(origin.x, y));
		checkbox(window, box_h, draw, accent, black, "Enable Triggerbot", &tb.on, aim_lab);
		bind_at("##tbkey", &tb.key, &tb.listen, &tb.arm, y);
		y += step;
		drop2(drop_h, window, box_h, draw, black, inset, accent, "##tb_mode", ImVec2(origin.x, y), w, tb_modes, 3, nullptr, &tb.mode);
		y += drop_h + 6.f;
		drop2(drop_h, window, box_h, draw, black, inset, accent, "##tb_who", ImVec2(origin.x, y), w, who_items, 3, tb.who, nullptr);
		y += drop_h + 6.f;
		drop2(drop_h, window, box_h, draw, black, inset, accent, "##tb_bones", ImVec2(origin.x, y), w, tb_bone_items, 6, tb.bones, nullptr);
		y += drop_h + 6.f;
		ImGui::SetCursorScreenPos(ImVec2(origin.x, y));
		checkbox(window, box_h, draw, accent, black, "Team check", &tb.skip_team, lab);
		y += step;
		ImGui::SetCursorScreenPos(ImVec2(origin.x, y));
		checkbox(window, box_h, draw, accent, black, "Skip friends", &tb.skip_friends, lab);
		y += step;
		ImGui::SetCursorScreenPos(ImVec2(origin.x, y));
		checkbox(window, box_h, draw, accent, black, "Skip knocked players", &tb.skip_ko, lab);
		y += step;
		ImGui::SetCursorScreenPos(ImVec2(origin.x, y));
		checkbox(window, box_h, draw, accent, black, "Skip in vehicle", &tb.skip_veh, lab);
		y += step;
		ImGui::SetCursorScreenPos(ImVec2(origin.x, y));
		checkbox(window, box_h, draw, accent, black, "Require ADS (Mouse2)", &tb.req_ads, lab);
	};
	auto panel_tb_settings = [&]() {
		float y = origin.y;
		float step = box_h + 6.f;
		slider_int(window, draw, accent, black, box_h, "Delay (ms)", ImVec2(origin.x, y), w, &tb.delay_ms, 0, 250);
		y += step;
		slider_int(window, draw, accent, black, box_h, "Cooldown (ms)", ImVec2(origin.x, y), w, &tb.cd_ms, 20, 1000);
		y += step;
		slider_int(window, draw, accent, black, box_h, "Hitbox scale (%)", ImVec2(origin.x, y), w, &tb.scale, 40, 125);
		y += step;
		slider_int(window, draw, accent, black, box_h, "Max distance", ImVec2(origin.x, y), w, &tb.dist, 10, 1000);
		y += step;
		slider_int(window, draw, accent, black, box_h, "Hitchance (%)", ImVec2(origin.x, y), w, &tb.hit_pct, 1, 100);
	};
	poll(&sa.listen, &sa.arm, &sa.key);
	poll(&ab.listen, &ab.arm, &ab.key);
	poll(&tb.listen, &tb.arm, &tb.key);
	bool tb_page = (side & 4) != 0;
	int col = (side >> 1) & 1;
	side &= 1;
	/* sng: triggerbot card removed per project rules. tb struct retained so
	   saved profiles still load; render path collapses to aimbot+silent only. */
	if (false) {
		ImGui::PushID(col ? "##tb_set" : "##tb_opt");
		if (col == 0)
			panel_tb_options();
		else
			panel_tb_settings();
		ImGui::PopID();
	} else {
		ImGui::PushID(side ? (col ? "##ab_set" : "##ab_opt") : (col ? "##sa_set" : "##sa_opt"));
		/* sng: silent aim warning banner on the options panel. */
		if (side == 0 && col == 0) {
			ImDrawList* fg = ImGui::GetWindowDrawList();
			ImVec2 bo = origin;
			ImVec2 bs(w, 40.f);
			fg->AddRectFilled(bo, ImVec2(bo.x + bs.x, bo.y + bs.y),
							  IM_COL32(60, 44, 20, 220), 6.f);
			fg->AddRect(bo, ImVec2(bo.x + bs.x, bo.y + bs.y),
						IM_COL32(220, 160, 50, 200), 6.f, 0, 1.f);
			fg->AddText(ImVec2(bo.x + 10.f, bo.y + 4.f),
						IM_COL32(238, 190, 96, 255),
						"writes to shot_look buffer");
			fg->AddText(ImVec2(bo.x + 10.f, bo.y + 20.f),
						IM_COL32(198, 164, 96, 255),
						"keep hit low + bones varied — behavior bans only");
			origin.y += 46.f;   /* push content down so options don't overlap */
		}
		if (col == 0)
			panel_options(side ? ab : sa, side ? "Enable Aimbot" : "Enable Silent Aim");
		else
			panel_settings(side ? ab : sa);
		ImGui::PopID();
	}
	bool sa_held = sa.on && sa.key && (GetAsyncKeyState(sa.key) & 0x8000);
	bool ab_held = ab.on && ab.key && (GetAsyncKeyState(ab.key) & 0x8000);
	set* use = (sa.on && (!ab.on || (sa_held && !ab_held))) ? &sa : &ab;
	int mask = (use->who[0] ? 1 : 0) | (use->who[1] ? 2 : 0) | (use->who[2] ? 4 : 0);
	auto pack = [](const float* c) {
		auto b = [](float x) {
			int v = (int)(x * 255.f);
			if (v < 0) v = 0;
			if (v > 255) v = 255;
			return v;
		};
		return (unsigned)b(c[0]) | ((unsigned)b(c[1]) << 8) | ((unsigned)b(c[2]) << 16) | ((unsigned)b(c[3]) << 24);
	};
	g_aim_on.store((sa.on || ab.on) ? 1 : 0);
	g_aim_key.store(use->key);
	g_aim_type.store(ab.on ? 0 : 1);
	g_aim_on_sa.store(sa.on ? 1 : 0);
	g_aim_on_ab.store(ab.on ? 1 : 0);
	g_aim_key_sa.store(sa.key);
	g_aim_key_ab.store(ab.key);
	g_aim_dist.store(use->dist);
	g_aim_tracer.store(use->tracer ? 1 : 0);
	g_aim_tracer_col.store(pack(use->tracer_col));
	g_aim_skip_team.store(use->skip_team ? 1 : 0);
	g_aim_smooth.store(ab.smooth);
	g_aim_speed.store(ab.speed);
	g_aim_pred_x.store(use->pred ? 1 : 0);
	g_aim_fov.store(use->fov_on ? 1 : 0);
	g_aim_fov_r.store(use->fov_r);
	g_aim_fov_style.store(use->fov_style);
	g_aim_fov_col.store(pack(use->fov_col));
	g_aim_mask.store(mask);
	g_aim_bone.store(use->bone);
	unsigned pool = 0;
	for (int i = 0; i < 4; i++)
		if (sa.pool[i])
			pool |= 1u << i;
	g_aim_bone_mode.store(sa.bone_mode);
	g_aim_bone_mask.store(pool);
	g_aim_rand_bone.store(sa.rand_bone ? 1 : 0);
	g_aim_rand_us.store(sa.rand_us);
	g_aim_hit_on.store(sa.hit_on ? 1 : 0);
	g_aim_sticky.store(sa.sticky ? 1 : 0);
	g_aim_sticky.store(use->sticky ? 1 : 0);
	g_aim_skip_ko.store(sa.skip_ko ? 1 : 0);
	g_aim_skip_ko_ab.store(ab.skip_ko ? 1 : 0);
	g_aim_closest.store(sa.closest ? 1 : 0);
	g_aim_hit_pct.store(sa.hit_pct);
	g_aim_spread.store(use->spread ? 1 : 0);
	g_nr_on.store(use->recoil ? 1 : 0);
	push_tb(tb, g_cfg_tb);
	g_tb_on.store(g_cfg_tb.on);
	g_tb_mode.store(g_cfg_tb.mode);
	g_tb_key.store(g_cfg_tb.key);
	g_tb_who.store(g_cfg_tb.who);
	g_tb_bones.store(g_cfg_tb.bones);
	g_tb_delay_ms.store(g_cfg_tb.delay_ms);
	g_tb_cd_ms.store(g_cfg_tb.cd_ms);
	g_tb_scale.store(g_cfg_tb.scale);
	g_tb_dist.store(g_cfg_tb.dist);
	g_tb_hit_pct.store(g_cfg_tb.hit_pct);
	g_tb_skip_team.store(g_cfg_tb.skip_team);
	g_tb_skip_friends.store(g_cfg_tb.skip_friends);
	g_tb_skip_ko.store(g_cfg_tb.skip_ko);
	g_tb_skip_veh.store(g_cfg_tb.skip_veh);
	g_tb_req_ads.store(g_cfg_tb.req_ads);
}

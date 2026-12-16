#include "gui/keybinds/keybinds.h"
#include "gui/watermark/watermark.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "gui/widgets/checkbox/checkbox.h"
#include "gui/widgets/drop/drop2.h"
#include "gui/widgets/outlined/outlined.h"
#include "gui/widgets/tween/tween.h"
#include "gui/state/state.h"
#include "font/load-font/load_font.h"
#include "cfg-io/cfg_io.h"
#include "esp-cache/esp_cache.h"
#include "cam-mod/cam_mod.h"
#include <windows.h>
#include <cstdio>

extern "C" int sng_get_auto_loot(int* key_out, unsigned* mask_out);
extern "C" int sng_get_auto_loot_last_info(int* age_ms_out);

static ImVec2 kb_pos(-1.f, 44.f);
static bool kb_drag = false;
static ImVec2 kb_grab;
static bool kb_show[4] = { true, true, true, true };

void keybinds_child(ImGuiWindow* window, float box_h, ImDrawList* draw, ImU32 accent, ImU32 black, ImU32 inset, float drop_h, ImVec2 origin, float w, float lab_w)
{
	static int kb_seen = -1;
	int rev = g_cfg_rev.load();
	if (kb_seen != rev) {
		kb_seen = rev;
		kb_pos = ImVec2(g_kb_x, g_kb_y);
		for (int i = 0; i < 4; i++)
			kb_show[i] = (g_kb_show & (1 << i)) != 0;
	}
	ImGui::SetCursorScreenPos(origin);
	bool on = g_kb_on != 0;
	checkbox(window, box_h, draw, accent, black, "keybinds", &on, lab_w);
	g_kb_on = on ? 1 : 0;
	static const char* kb_items[] = { "name", "key", "type", "value" };
	drop2(drop_h, window, box_h, draw, black, inset, accent, "##kbshow", ImVec2(origin.x, origin.y + box_h + 6.f), w, kb_items, 4, kb_show, nullptr);
	int show = 0;
	for (int i = 0; i < 4; i++)
		if (kb_show[i])
			show |= 1 << i;
	g_kb_show = show;
}

void keybinds_bar(ImU32 black, ImU32 inset)
{
	(void)black;
	(void)inset;
	if (!g_kb_on)
		return;

	auto vk_name = [](int k, char* kb) -> const char* {
		if (!k) return "NONE";
		if (k == VK_LBUTTON) return "MOUSE1";
		if (k == VK_RBUTTON) return "MOUSE2";
		if (k == VK_MBUTTON) return "MOUSE3";
		if (k == VK_XBUTTON1) return "MOUSE4";
		if (k == VK_XBUTTON2) return "MOUSE5";
		if (k == VK_SHIFT || k == VK_LSHIFT || k == VK_RSHIFT) return "SHIFT";
		if (k == VK_CONTROL || k == VK_LCONTROL || k == VK_RCONTROL) return "CTRL";
		if (k == VK_MENU || k == VK_LMENU || k == VK_RMENU) return "ALT";
		if (k == VK_DELETE) return "DEL";
		if (k == VK_INSERT) return "INS";
		if (k == VK_HOME) return "HOME";
		if (k == VK_END) return "END";
		if (k == VK_SPACE) return "SPACE";
		if (k == VK_TAB) return "TAB";
		if (k == VK_CAPITAL) return "CAPS";
		if (k == VK_BACK) return "BACK";
		if (k == VK_RETURN) return "ENTER";
		if (k == VK_PRIOR) return "PGUP";
		if (k == VK_NEXT) return "PGDN";
		if (k == VK_ESCAPE) return "ESC";
		if (k >= VK_F1 && k <= VK_F12) {
			ImFormatString(kb, 8, "F%d", k - VK_F1 + 1);
			return kb;
		}
		if (k >= 'A' && k <= 'Z') { kb[0] = (char)k; kb[1] = 0; return kb; }
		if (k >= '0' && k <= '9') { kb[0] = (char)k; kb[1] = 0; return kb; }
		ImFormatString(kb, 8, "%d", k);
		return kb;
	};
	auto held = [](int k) { return k > 0 && (GetAsyncKeyState(k) & 0x8000) != 0; };

	struct row { char name[36]; int key; bool hot; char kb[10]; };
	row rows[10];
	int rn = 0;
	if (g_cfg_sa.on) {
		row& r = rows[rn++];
		std::snprintf(r.name, sizeof r.name, "Silent Aim");
		r.key = g_cfg_sa.key;
		r.hot = held(r.key);
		char tmp[8];
		std::snprintf(r.kb, sizeof r.kb, "%s", vk_name(r.key, tmp));
	}
	if (g_cfg_ab.on) {
		row& r = rows[rn++];
		std::snprintf(r.name, sizeof r.name, "Aimbot");
		r.key = g_cfg_ab.key;
		r.hot = held(r.key);
		char tmp[8];
		std::snprintf(r.kb, sizeof r.kb, "%s", vk_name(r.key, tmp));
	}
	if (g_cfg_tb.on && rn < 8) {
		row& r = rows[rn++];
		std::snprintf(r.name, sizeof r.name, "Triggerbot");
		r.key = g_cfg_tb.key;
		r.hot = g_tb_active.load() != 0;
		if (g_cfg_tb.mode == 2) {
			std::snprintf(r.kb, sizeof r.kb, "ALWAYS");
		} else {
			char tmp[8];
			std::snprintf(r.kb, sizeof r.kb, "%s", vk_name(r.key, tmp));
		}
	}
	{
		int al_key = 0;
		unsigned al_mask = 0;
		if (sng_get_auto_loot(&al_key, &al_mask) && rn < 8) {
			row& r = rows[rn++];
			static const char* const rtag[6] = { "C", "U", "R", "Ep", "L", "Ex" };
			int rcnt = 0;
			char rbuf[20] = {};
			int pos = 0;
			for (int i = 0; i < 6; ++i) {
				if (!(al_mask & (1u << i))) continue;
				if (rcnt > 0 && pos < (int)sizeof(rbuf) - 2) rbuf[pos++] = '/';
				for (const char* p = rtag[i]; *p && pos < (int)sizeof(rbuf) - 1; ++p) rbuf[pos++] = *p;
				rcnt++;
			}
			rbuf[pos] = 0;
			if (rcnt == 6)
				std::snprintf(r.name, sizeof r.name, "Auto Loot (All)");
			else if (rcnt == 0)
				std::snprintf(r.name, sizeof r.name, "Auto Loot (None)");
			else if (rcnt <= 3)
				std::snprintf(r.name, sizeof r.name, "Auto Loot (%s)", rbuf);
			else
				std::snprintf(r.name, sizeof r.name, "Auto Loot (%dR)", rcnt);
			r.key = al_key;
			int age_ms = -1;
			sng_get_auto_loot_last_info(&age_ms);
			r.hot = held(r.key) || (age_ms >= 0 && age_ms < 500);
			char tmp[8];
			std::snprintf(r.kb, sizeof r.kb, "%s", vk_name(r.key, tmp));
		}
	}
	if (g_fc_on.load() && rn < 10) {
		row& r = rows[rn++];
		std::snprintf(r.name, sizeof r.name, g_fc_mode.load() == 1 ? "FreeCam (Hold)" : "FreeCam");
		r.key = g_fc_key.load();
		r.hot = g_fc_active.load() != 0;
		char tmp[8];
		std::snprintf(r.kb, sizeof r.kb, "%s", vk_name(r.key, tmp));
	}
	if (g_fov_on.load() && g_fov_key.load() > 0 && g_fov_mode.load() > 0 && rn < 10) {
		row& r = rows[rn++];
		std::snprintf(r.name, sizeof r.name, "FOV %d", g_fov_val.load());
		r.key = g_fov_key.load();
		r.hot = g_fov_active.load() != 0;
		char tmp[8];
		std::snprintf(r.kb, sizeof r.kb, "%s", vk_name(r.key, tmp));
	}

	if (rn == 0 && !menu_on)
		return;

	ImFont* gf = g_font_geist ? g_font_geist : ImGui::GetFont();
	const float row_sz = 13.f;
	const float key_sz = 13.f;
	const float pill_h = 28.f;
	const float pill_gap = 6.f;
	const float pad_x = 11.f;
	const float sep_gap = 9.f;

	static float glow[10]{};
	float row_w[10]{};
	float max_w = 0.f;
	for (int i = 0; i < rn; i++) {
		glow[i] = tween(glow[i], rows[i].hot ? 1.f : 0.f, 14.f);
		float nw = gf->CalcTextSizeA(row_sz, FLT_MAX, 0.f, rows[i].name).x;
		float kw = gf->CalcTextSizeA(key_sz, FLT_MAX, 0.f, rows[i].kb).x;
		row_w[i] = pad_x + 4.f + nw + sep_gap + 1.f + sep_gap + kw + pad_x;
		if (row_w[i] > max_w) max_w = row_w[i];
	}
	if (rn == 0)
		max_w = gf->CalcTextSizeA(row_sz, FLT_MAX, 0.f, "Keybinds").x + pad_x * 2.f + 10.f;

	int vis_rows = rn > 0 ? rn : 1;
	float total_h = vis_rows * pill_h + (vis_rows - 1) * pill_gap;

	ImGuiIO& io = ImGui::GetIO();
	static int bar_seen = -1;
	int rev = g_cfg_rev.load();
	if (bar_seen != rev) {
		bar_seen = rev;
		if (g_kb_x >= 0.f)
			kb_pos = ImVec2(g_kb_x, g_kb_y);
		else
			kb_pos.x = -1.f;
	}
	if (kb_pos.x < 0.f && io.DisplaySize.x > 0.f) {
		ImVec2 anchor = watermark_right_anchor();
		if (anchor.x > 0.f) {
			kb_pos = anchor;
		} else {
			kb_pos.x = io.DisplaySize.x * 0.5f + 160.f;
			kb_pos.y = 8.f;
		}
	}
	if (!kb_drag && g_kb_x < 0.f) {
		ImVec2 anchor = watermark_right_anchor();
		if (anchor.x > 0.f)
			kb_pos = anchor;
	}

	ImVec2 mp = io.MousePos;
	ImVec2 ka(IM_ROUND(kb_pos.x), IM_ROUND(kb_pos.y));
	ImVec2 kb(ka.x + max_w, ka.y + total_h);
	bool over = mp.x >= ka.x && mp.x <= kb.x && mp.y >= ka.y && mp.y <= kb.y;
	if (!menu_on)
		kb_drag = false;
	if (kb_drag) {
		if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
			kb_pos = ImVec2(mp.x - kb_grab.x, mp.y - kb_grab.y);
			if (kb_pos.x > io.DisplaySize.x - max_w) kb_pos.x = io.DisplaySize.x - max_w;
			if (kb_pos.y > io.DisplaySize.y - total_h) kb_pos.y = io.DisplaySize.y - total_h;
			if (kb_pos.x < 0.f) kb_pos.x = 0.f;
			if (kb_pos.y < 0.f) kb_pos.y = 0.f;
			g_kb_x = kb_pos.x;
			g_kb_y = kb_pos.y;
			ka = ImVec2(IM_ROUND(kb_pos.x), IM_ROUND(kb_pos.y));
			kb = ImVec2(ka.x + max_w, ka.y + total_h);
		} else
			kb_drag = false;
	} else if (menu_on && over && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
		kb_drag = true;
		kb_grab = ImVec2(mp.x - ka.x, mp.y - ka.y);
	}

	ImDrawList* fg = ImGui::GetForegroundDrawList();
	fg->Flags |= ImDrawListFlags_AntiAliasedLines | ImDrawListFlags_AntiAliasedLinesUseTex | ImDrawListFlags_AntiAliasedFill;
	ImU32 accent = IM_COL32(252, 213, 1, 255);

	if (rn == 0) {
		fg->AddRectFilled(ka, kb, IM_COL32(4, 4, 6, 240), 7.f);
		fg->AddRect(ka, kb, IM_COL32(87, 97, 107, 70), 7.f);
		fg->AddRectFilled(ImVec2(ka.x + 8.f, ka.y), ImVec2(kb.x - 8.f, ka.y + 1.5f), accent, 1.f);
		fg->AddText(gf, row_sz, ImVec2(ka.x + pad_x, ka.y + 7.f), IM_COL32(140, 146, 166, 255), "Keybinds");
		return;
	}

	float ry = ka.y;
	for (int i = 0; i < rn; i++) {
		float g = glow[i];
		float pw = row_w[i];
		// Left-aligned sleek glass pill anchored next to watermark
		ImVec2 pa(IM_ROUND(ka.x), IM_ROUND(ry));
		ImVec2 pb(IM_ROUND(ka.x + pw + g * 4.f), IM_ROUND(ry + pill_h));

		fg->AddRectFilled(pa, pb, IM_COL32(4, 4, 6, 238), 8.f);
		fg->AddRectFilledMultiColor(ImVec2(pa.x + 1.f, pa.y + 1.f), ImVec2(pb.x - 1.f, pa.y + 12.f),
			IM_COL32(255, 255, 255, 12), IM_COL32(255, 255, 255, 12),
			IM_COL32(255, 255, 255, 0), IM_COL32(255, 255, 255, 0));
		if (g > 0.02f) {
			fg->AddRectFilled(pa, pb, IM_COL32(252, 213, 1, (int)(26.f * g)), 8.f);
		}
		fg->AddRect(pa, pb, rows[i].hot ? IM_COL32(252, 213, 1, 145) : IM_COL32(255, 255, 255, 24), 8.f, 0, 1.0f);
		// Sleek top gold accent line on active pill (matching watermark)
		if (rows[i].hot)
			fg->AddRectFilled(ImVec2(pa.x + 10.f, pa.y), ImVec2(pb.x - 10.f, pa.y + 1.5f), accent, 1.f);
		else
			fg->AddRectFilled(ImVec2(pa.x, pa.y + 7.f), ImVec2(pa.x + 2.5f, pb.y - 7.f), IM_COL32(252, 213, 1, 175), 1.f);

		float cy = pa.y + pill_h * 0.5f;
		float nw = gf->CalcTextSizeA(row_sz, FLT_MAX, 0.f, rows[i].name).x;
		float cx = pa.x + pad_x + 4.f;

		fg->AddText(gf, row_sz, ImVec2(IM_ROUND(cx), IM_ROUND(cy - 6.5f)),
			rows[i].hot ? IM_COL32(255, 255, 255, 255) : IM_COL32(225, 228, 238, 255), rows[i].name);
		cx += nw + sep_gap;
		fg->AddLine(ImVec2(IM_ROUND(cx), pa.y + 6.f), ImVec2(IM_ROUND(cx), pb.y - 6.f), IM_COL32(87, 97, 107, 85));
		cx += 1.f + sep_gap;
		fg->AddText(gf, key_sz, ImVec2(IM_ROUND(cx), IM_ROUND(cy - 6.5f)),
			rows[i].hot ? accent : IM_COL32(150, 155, 175, 255), rows[i].kb);

		ry += pill_h + pill_gap;
	}
}

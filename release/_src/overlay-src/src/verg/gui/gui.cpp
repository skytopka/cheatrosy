#include "gui/gui.h"
#include "gui/preview.h"
#include "imgui.h"
#include "imgui_internal.h"

#include "gui/lazy/lazy.h"
#include "font/load-font/load_font.h"
#include "gui/state/state.h"
#include "gui/drag/layout/drag-layout/drag_layout.h"
#include "gui/drag/anim-x/drag_anim_x.h"
#include "gui/drag/anim-y/drag_anim_y.h"
#include "gui/drag/order/drag_order.h"
#include "gui/drag/mouse/drag_mouse.h"
#include "gui/drag/apply-link/apply_link.h"
#include "gui/widgets/child/child-fn/child_fn.h"
#include "gui/widgets/child/row/row.h"
#include "gui/widgets/tween/tween.h"
#include "gui/widgets/fade/fade_vtx.h"
#include "gui/widgets/checkbox/checkbox.h"
#include "gui/widgets/fill/fill-fn/fill_fn.h"
#include "gui/widgets/block/block.h"
#include "gui/widgets/drop/drop2.h"
#include "gui/widgets/outlined/outlined.h"
#include "gui/esp-window/esp_window.h"
#include "gui/widgets/tabs/tabs.h"
#include "gui/pages/esp-players/esp_players.h"
#include "gui/pages/world-objects/world_objects.h"
#include "gui/pages/world-filters/world_filters.h"
#include "gui/pages/world-display/world_display.h"
#include "gui/pages/aim-tab/aim_tab.h"
#include "gui/pages/cfg-page/cfg_page.h"
#include "gui/pages/screen-page/screen_page.h"
#include "esp-cache/esp_cache.h"
#include "esp-snap-get/esp_snap_get.h"
#include "flag-read/flag_read.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <Windows.h>

extern "C" int weapon_lookup(const char* raw_id, const char** name_out, const char** kind_out, int* tier_out);
#include "world-cfg/world_cfg.h"
#include "world-cfg-def/world_cfg_def.h"
#include "world-cfg-put/world_cfg_put.h"
#include "gui/drag/resize/resize.h"
#include <windows.h>

/* sng: his font loader (font/load-font) is skipped — point all his ImFont*
   globals at ImGui's default font so PushFont(g_font_X, size) doesn't assert
   on null. One-shot at first menu frame, after the atlas is built. */
extern ImFont* g_font_ui;
extern ImFont* g_font_esp;
extern ImFont* g_font_geist;
extern ImFont* g_font_icons;
extern ImFont* g_font_flag;

int sng_merge_rr_players(esp_frame& pfr);
extern "C" void sng_sync_friends_to_cfg(void);
void sng_render_skins_page(ImDrawList* draw, ImVec2 pa, float pw, float ph, ImU32 accent, ImU32 black);

static void sng_ensure_fonts()
{
    if (g_font_geist) return;
    ImFont* def = ImGui::GetFont();
    if (!def) return;
    g_font_ui    = def;
    g_font_esp   = def;
    g_font_geist = def;
    g_font_icons = def;
    g_font_flag  = def;
}

void gui()
{
	sng_ensure_fonts();
	ImGui::PushStyleColor(ImGuiCol_ResizeGrip, ImVec4(0.f, 0.f, 0.f, 0.f));
	ImGui::PushStyleColor(ImGuiCol_ResizeGripHovered, ImVec4(0.f, 0.f, 0.f, 0.f));
	ImGui::PushStyleColor(ImGuiCol_ResizeGripActive, ImVec4(0.f, 0.f, 0.f, 0.f));
	ImGui::PushStyleColor(ImGuiCol_SeparatorHovered, ImVec4(0.f, 0.f, 0.f, 0.f));
	ImGui::PushStyleColor(ImGuiCol_SeparatorActive, ImVec4(0.f, 0.f, 0.f, 0.f));

	static bool wcfg_set = false;
	if (!wcfg_set) {
		world_cfg_def(g_wcfg_ui);
		wcfg_set = true;
	}
	ImGuiIO& io = ImGui::GetIO();
	int ni = g_self_nick_i.load(std::memory_order_acquire);
	const char* nick = g_self_nick[ni];
	char title[96];
	if (nick[0])
		ImFormatString(title, 96, "sng - %s", nick);
	else
		ImFormatString(title, 96, "sng");
	const char* name = title;
	ImVec2 ts = ImGui::CalcTextSize(name);
	float h = 510.f;
	float w = 675.f;
	if (w > io.DisplaySize.x)
		w = io.DisplaySize.x;
	if (h > io.DisplaySize.y)
		h = io.DisplaySize.y;
	ImVec2 def(w, h);
	static bool set = false;
	ImGui::SetNextWindowSize(def, ImGuiCond_Always);
	set = true;
	ImVec2 mn(580.f, 400.f);
	ImGui::SetNextWindowSizeConstraints(mn, io.DisplaySize);
	ImGui::Begin("##w", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoMove);

	ImVec2 pos = ImGui::GetWindowPos();
	ImVec2 size = ImGui::GetWindowSize();
	static bool win_drag = false;
	static ImVec2 win_grab;
	ImVec2 mp = io.MousePos;
	if (win_drag) {
		if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
			ImGui::SetWindowPos(ImVec2(mp.x - win_grab.x, mp.y - win_grab.y), ImGuiCond_Always);
		else
			win_drag = false;
	} else if (drag < 0 && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && mp.x >= pos.x && mp.x <= pos.x + size.x && mp.y >= pos.y && mp.y < pos.y + 32.f) {
		win_drag = true;
		win_grab = ImVec2(mp.x - pos.x, mp.y - pos.y);
	}
	pos = ImGui::GetWindowPos();
	ImDrawList* draw = ImGui::GetWindowDrawList();
	draw->Flags |= ImDrawListFlags_AntiAliasedLines | ImDrawListFlags_AntiAliasedLinesUseTex | ImDrawListFlags_AntiAliasedFill;

	ui_set(style_i);
	ui_plain = 1;
	bool font_pushed = g_font_geist != nullptr;
	if (font_pushed)
		ImGui::PushFont(g_font_geist);
	ImU32 top = ui_top;
	ImU32 bot = ui_bot;
	ImU32 accent = ui_accent;
	ImU32 inset = ui_face;
	ImU32 black = ImColor(0, 0, 0, 255);

	lazy_frame(draw, pos, size);
	ImU32 col = ui_text;

	static int active = 0;
	float row_h = ImGui::GetFontSize() * 2.f + 6.f;
	float x0 = pos.x + 7.f;
	float y0 = pos.y + 32.f;
	float row_w = size.x - 14.f;

	static const char* tab_titles[5][4] = {
		{ "Silent aim", "Aimbot", "", "" },   /* sng: triggerbot removed */
		{ "Players", "Preview", "Skins", "" }, /* sng: added Skins sub-tab */
		{ "Objects", "Filters", "Display", "Player List" },
		{ "Movement", "Radar", "Arrows", "SNG" },   /* sng: new tab for our features */
		{ "Menu", "", "", "" },
	};
	static const int tab_icons[5][4] = {
		{ LI_CROSSHAIR, LI_TARGET, LI_CROSSHAIR, 0 },
		{ LI_EYE, LI_MONITOR, LI_GRID, 0 },
		{ LI_WORLD, LI_GRID, LI_EYE, LI_USER },
		{ LI_KEYBOARD, LI_WORLD, LI_TARGET, LI_GEAR },   /* sng: added gear icon */
		{ LI_GEAR, 0, 0, 0 },
	};
	int list_n = active == 0 ? 2 : active == 1 ? 3 : active == 2 ? 4 : active == 3 ? 4 : active == 4 ? 1 : 2;
	static int list_sel[5] = {};
	static int list_jump = -1;
	if (active >= 0 && active < 5 && list_sel[active] >= list_n)
		list_sel[active] = 0;

	float rail_w = 62.f;
	float list_w = size.x >= 540.f ? 158.f : 0.f;
	active = lazy_rail(draw, pos, rail_w, size.y, active);
	list_n = active == 0 ? 2 : active == 1 ? 3 : active == 2 ? 4 : active == 3 ? 4 : active == 4 ? 1 : 2;
	if (active >= 0 && active < 5 && list_sel[active] >= list_n)
		list_sel[active] = 0;
	if (list_w > 0.f) {
		ImVec2 lp(pos.x + rail_w, pos.y);
		int sel = lazy_list(draw, lp, list_w, size.y, tab_titles[active], tab_icons[active], list_n, list_sel[active]);
		if (sel != list_sel[active]) {
			list_sel[active] = sel;
			list_jump = sel;
		}
		lazy_profile(draw, ImVec2(pos.x + 10.f, pos.y + size.y - 54.f), rail_w + list_w - 20.f, 44.f, nick);
	}

	ImVec2 in(pos.x + rail_w + list_w + 4.f, pos.y + 6.f);
	ImVec2 ins(pos.x + size.x - 8.f - in.x, pos.y + size.y - 8.f - in.y);

	float pad = 10.f;
	float gap = 10.f;
	static int secs_lay = 2;
	bool esp_here = (active == 1 && list_sel[1] == 1 && esp_page == 1);
	esp_i = esp_here ? 0 : 1;
	ImGuiID secs_id = ImGui::GetCurrentWindow()->GetID("##secs");
	if (ImGui::GetCurrentContext()->ActiveId != secs_id)
		secs_lay = secs;
	float cw = (ins.x - pad * 2.f - gap) * 0.5f;
	if (cw < 1.f) cw = 1.f;
	cw = (float)(int)cw;
	int lay_n = 2;
	int inner_w = (int)(ins.x - pad * 2.f);
	int gaps = (int)gap * (lay_n - 1);
	if (gaps < 0) gaps = 0;
	resize_drag(active, secs_lay, inner_w, gaps, col_of[active]);
	int colw[4];
	for (int c = 0; c < 4; c++)
		colw[c] = resize_width(active, c, (int)cw);
	float ww[6];
	for (int i = 0; i < 6; i++) {
		int c = col_of[active][i];
		if (c < 0) c = 0;
		if (c > 3) c = 3;
		ww[i] = (float)colw[c];
	}
	ImGuiWindow* window = ImGui::GetCurrentWindow();
	ImFontBaked* baked = ImGui::GetFontBaked();
	ImFontGlyph* asc = baked->FindGlyph((ImWchar)'l');
	ImFontGlyph* desc = baked->FindGlyph((ImWchar)'y');
	float line_top = asc ? asc->Y0 : 0.f;
	float line_bot = desc ? desc->Y1 : ImGui::GetFontSize();
	float span = line_bot - line_top;
	if (span < 1.f)
		span = 1.f;
	float fs = ImGui::GetFontSize();
	float box_h = 20.f;
	float text_base = 13.f;
	if (g_font_geist)
		ImGui::PushFont(g_font_geist, text_base);
	else
		ImGui::PushFont(nullptr, text_base);
	float dots = ImGui::CalcTextSize("...").x;
	resize_mins(dots);
	for (int c = 0; c < 4; c++)
		colw[c] = resize_width(active, c, (int)cw);
	for (int i = 0; i < 6; i++) {
		int c = col_of[active][i];
		if (c < 0) c = 0;
		if (c > 3) c = 3;
		ww[i] = (float)colw[c];
	}
	float step = box_h + 6.f;
	char num[16];
	ImFormatString(num, 16, "%d", slider_v);
	float hang = 4.f;
	float drop_h = 24.f;
	float font_y = ImGui::GetFontSize() + ImGui::GetStyle().ItemInnerSpacing.y;
	float yb = 12.f;
	yb += step * 2.f;
	yb += font_y;
	yb += box_h + hang + 6.f;
	yb += box_h + 6.f;
	yb += drop_h + 6.f;
	yb += font_y;
	yb += drop_h + 6.f;
	yb += font_y;
	yb += drop_h + 6.f + drop_h;
	const char* junk = "this is just a bunch of wurds that dont mean any thing at all i am typng random stuf so the line can rap around the box and look like a real paragraf of text in the menu without any reaon or sence watsoever";
	const char* cut = "you can cut lines like that\nor that";
	float wrap0 = ww[0] - 16.f;
	if (wrap0 < 1.f) wrap0 = 1.f;
	float wrap1 = ww[1] - 16.f;
	if (wrap1 < 1.f) wrap1 = 1.f;
	float wrap_w = wrap0;
	float lab_w = wrap_w - box_h - 6.f;
	if (lab_w < 1.f) lab_w = 1.f;
	float lab1 = wrap1 - box_h - 6.f;
	if (lab1 < 1.f) lab1 = 1.f;
	float sw_w = lab_w - box_h * 2.f - 6.f;
	if (sw_w < 1.f) sw_w = 1.f;
	ImVec2 js = ImGui::CalcTextSize(junk, NULL, false, wrap1);
	ImVec2 cs = ImGui::CalcTextSize(cut, NULL, false, wrap0);
	ImVec2 cs1 = ImGui::CalcTextSize(cut, NULL, false, wrap1);
	int hs[6];
	hs[0] = (int)(yb + 12.f + 0.5f);
	hs[1] = (int)(12.f + step + box_h + 6.f + js.y + 6.f + cs1.y + 1.f + box_h + 6.f + 12.f + 0.5f);
	hs[2] = 0;
	hs[3] = 0;
	hs[4] = 0;
	hs[5] = 0;
	int seg_w = (int)cw;
	int sub = (active >= 0 && active < 5) ? list_sel[active] : 0;
	if (active == 0) {
		if (sub == 0) {
			hs[0] = (int)(10.f + step * 12.f + (drop_h + 6.f) * 2.f + 78.f + 12.f + 0.5f);
			hs[1] = (int)(10.f + step * 4.f + (drop_h + 6.f) * 2.f + 12.f + 0.5f);
		} else if (sub == 1) {
			hs[0] = (int)(10.f + step * 9.f + (drop_h + 6.f) * 1.f + 32.f + 12.f + 0.5f);
			hs[1] = (int)(10.f + step * 4.f + (drop_h + 6.f) * 2.f + 12.f + 0.5f);
		} else {
			hs[0] = (int)(10.f + step * 6.f + (drop_h + 6.f) * 3.f + 12.f + 0.5f);
			hs[1] = (int)(10.f + step * 5.f + 12.f + 0.5f);
		}
	} else if (active == 1) {
		if (sub == 0) {
			hs[0] = (int)(10.f + step * 12.f + (drop_h + 6.f) * 2.f + 12.f + 0.5f);
			hs[1] = (int)(10.f + step * 6.f + (drop_h + 6.f) * 5.f + 12.f + 0.5f);
		} else {
			hs[0] = (int)(ins.y - pad * 2.f - 20.f);
			if (hs[0] < 120) hs[0] = 120;
		}
	} else if (active == 2) {
		if (sub == 0) {
			hs[0] = (int)(10.f + step * 6.f + (drop_h + 6.f) * 5.f + 12.f + 0.5f);
			hs[1] = (int)(10.f + step * 7.f + (drop_h + 6.f) * 5.f + 12.f + 0.5f);
		} else if (sub == 1) {
			hs[0] = (int)(10.f + step * 2.f + 12.f + 0.5f);
		} else if (sub == 2) {
			hs[0] = (int)(10.f + step * 9.f + 12.f + 0.5f);
			hs[1] = (int)(10.f + step * 5.f + 12.f + 0.5f);
		} else {
			hs[0] = (int)(ins.y - pad * 2.f - 18.f);
			if (hs[0] < 120) hs[0] = 120;
		}
	} else if (active == 3) {
		if (sub == 0) {
			hs[0] = (int)(10.f + step * 3.f + 12.f + 0.5f);
			hs[1] = (int)(10.f + step * 4.f + (drop_h + 6.f) * 2.f + 22.f + 12.f + 0.5f);
		} else if (sub == 1) {
			hs[0] = (int)(10.f + step * 3.f + (drop_h + 6.f) * 2.f + 12.f + 0.5f);
		} else if (sub == 2) {
			hs[0] = (int)(10.f + step * 3.f + (drop_h + 6.f) * 2.f + 12.f + 0.5f);
		} else {
			hs[0] = (int)(10.f + step * 4.f + (drop_h + 6.f) * 2.f + 28.f + 0.5f);
		}
	} else if (active == 4) {
		hs[0] = (int)(10.f + drop_h + 6.f + box_h + 6.f + box_h + 6.f + box_h + 12.f + 0.5f);
		hs[1] = (int)(10.f + drop_h + 6.f + box_h + 8.f + box_h + 8.f + box_h + 16.f + 0.5f);
	}
	bool block_drag = false;
	if (active < 5) {
	resize_column_count(active, secs_lay, (!esp_out && esp_here) ? 1 : 0, esp_i);
	for (int c = 0; c < 4; c++)
		colw[c] = resize_width(active, c, (int)cw);
	int nch = 1;
	if (active == 0)
		nch = 2;
	else if (active == 1)
		nch = sub == 0 ? 2 : 1;
	else if (active == 2)
		nch = (sub == 0 || sub == 2) ? 2 : 1;
	else if (active == 3)
		nch = (sub == 0) ? 2 : 1;
	else if (active == 4)
		nch = 2;
	if (nch == 1) {
		col_of[active][0] = 0; row_of[active][0] = 0;
		col_of[active][1] = 1; row_of[active][1] = 0;
	} else if (nch == 2) {
		row_of[active][0] = 0;
		row_of[active][1] = 0;
		if (col_of[active][0] < 0 || col_of[active][0] > 1) col_of[active][0] = 0;
		if (col_of[active][1] < 0 || col_of[active][1] > 1) col_of[active][1] = 1;
		if (col_of[active][0] == col_of[active][1]) {
			col_of[active][0] = 0;
			col_of[active][1] = 1;
		}
	}
	for (int i = 0; i < 6; i++)
		hs[i] = resize_height(active, i, hs[i]);
	for (int i = 0; i < 6; i++) {
		int c = col_of[active][i];
		if (c < 0) c = 0;
		if (c > 3) c = 3;
		ww[i] = (float)colw[c];
	}
	if (!esp_out && esp_here) {
		colw[0] = inner_w;
		ww[0] = (float)inner_w;
		float room = ins.y - pad * 2.f - 18.f;
		if (room < 120.f) room = 120.f;
		hs[esp_i] = (int)room;
	}
	if ((active == 2 && sub == 3) || (active == 1 && sub == 2)) {
		colw[0] = inner_w;
		ww[0] = (float)inner_w;
		float room = ins.y - pad * 2.f - 18.f;
		if (room < 120.f) room = 120.f;
		hs[0] = (int)room;
	}
	int content = 0;
	int col_h[4] = {};
	int col_n[4] = {};
	for (int i = 0; i < nch; i++) {
		int c = col_of[active][i];
		if (c < 0) c = 0;
		if (c > 3) c = 3;
		if (col_n[c]) col_h[c] += (int)gap + 14;
		col_h[c] += hs[i];
		col_n[c]++;
	}
	for (int c = 0; c < 4; c++)
		if (col_h[c] > content) content = col_h[c];
	content += 18;
	float view_h = ins.y - pad * 2.f;
	float max_s = (float)content - view_h;
	if (max_s < 0.f) max_s = 0.f;
	static float pane_scroll[5] = {};
	if (list_jump >= 0) {
		pane_scroll[active] = 0.f;
	}
	list_jump = -1;
	static bool pane_hold = false;
	static float pane_grab = 0.f;
	float old_s = pane_scroll[active];
	ImVec2 pmp = io.MousePos;
	float bar_x0 = in.x + ins.x - 8.f;
	float bar_x1 = in.x + ins.x - 3.f;
	float bar_y0 = in.y + 4.f;
	float bar_y1 = in.y + ins.y - 4.f;
	float track_h = bar_y1 - bar_y0;
	float thumb_h = 16.f;
	if (content > 0) {
		thumb_h = track_h * (view_h / (float)content);
		if (thumb_h < 16.f) thumb_h = 16.f;
		if (thumb_h > track_h) thumb_h = track_h;
	}
	float thumb_y = bar_y0;
	if (max_s > 0.f)
		thumb_y = bar_y0 + (track_h - thumb_h) * (pane_scroll[active] / max_s);
	bool in_pane = pmp.x >= in.x && pmp.x <= in.x + ins.x && pmp.y >= in.y && pmp.y <= in.y + ins.y;
	bool on_thumb = pmp.x >= bar_x0 && pmp.x <= bar_x1 && pmp.y >= thumb_y && pmp.y <= thumb_y + thumb_h;
	if (pane_hold) {
		if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
			float span = track_h - thumb_h;
			if (span < 1.f) span = 1.f;
			pane_scroll[active] = (pmp.y - pane_grab - bar_y0) / span * max_s;
		} else
			pane_hold = false;
	} else if (max_s > 0.f && drag < 0 && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && on_thumb) {
		pane_hold = true;
		pane_grab = pmp.y - thumb_y;
	}
	if (drag < 0 && in_pane && io.MouseWheel != 0.f && max_s > 0.f) {
		pane_scroll[active] -= io.MouseWheel * 48.f;
		io.MouseWheel = 0.f;
	}
	if (pane_scroll[active] < 0.f) pane_scroll[active] = 0.f;
	if (pane_scroll[active] > max_s) pane_scroll[active] = max_s;
	float ds = pane_scroll[active] - old_s;
	if (ds != 0.f) {
		for (int i = 0; i < nch; i++)
			if (drag != i)
				ay[i] -= ds;
	}
	drag_layout(nch, (int)gap, (int)(in.x + pad - pos.x), seg_w, hs, (int)(in.y + pad + 16.f - pos.y - pane_scroll[active]), active, colw);
	s_count = resize_column_count(active, secs_lay, (!esp_out && esp_here) ? 1 : 0, esp_i);
	ImVec2 wp = ImGui::GetWindowPos();
	ImVec2 o0(wp.x + drag_anim_x(0), wp.y + drag_anim_y(0));
	ImVec2 o1(wp.x + drag_anim_x(1), wp.y + drag_anim_y(1));
	ImVec2 o2(0.f, 0.f);
	if (nch > 2)
		o2 = ImVec2(wp.x + drag_anim_x(2), wp.y + drag_anim_y(2));
	ImVec2 o3(0.f, 0.f);
	if (nch > 3)
		o3 = ImVec2(wp.x + drag_anim_x(3), wp.y + drag_anim_y(3));
	ImVec2 o4(0.f, 0.f);
	if (nch > 4)
		o4 = ImVec2(wp.x + drag_anim_x(4), wp.y + drag_anim_y(4));
	ImVec2 c0(o0.x + 8.f, o0.y + 12.f);
	ImVec2 r0(o1.x + 8.f, o1.y + 12.f);
	draw->ChannelsSplit(2);
	ImGui::PushClipRect(ImVec2(in.x + 2.f, in.y + 2.f), ImVec2(in.x + ins.x - 2.f, in.y + ins.y - 2.f), true);
	ImVec2 os[6] = { o0, o1, o2, o3, o4, o0 };
	static const char* aim_sa_titles[3] = { "Silent Aim Options", "Silent Aim Settings", "" };
	static const char* aim_ab_titles[3] = { "Aimbot Options", "Aimbot Settings", "" };
	static const char* aim_tb_titles[3] = { "Triggerbot Options", "Triggerbot Settings", "" };
	static const char* esp_pl_titles[3] = { "Player Visuals", "Factions & Flags", "" };
	static const char* esp_pr_titles[3] = { "ESP Preview", "", "" };
	static const char* esp_sk_titles[3] = { "Skin Changer", "", "" };
	static const char* wo_obj_titles[3] = { "World Objects", "Object Settings", "" };
	static const char* wo_flt_titles[3] = { "World Filters", "", "" };
	static const char* wo_dsp_titles[3] = { "Display Elements", "Display Settings", "" };
	static const char* wo_pl_titles[3] = { "Player List", "", "" };
	static const char* scr_mov_titles[3] = { "Movement", "Camera", "" };
	static const char* scr_rad_titles[3] = { "Radar", "", "" };
	static const char* scr_arr_titles[3] = { "Offscreen Arrows", "", "" };
	static const char* scr_sng_titles[3] = { "SNG Features", "", "" };
	static const char* cfg_mnu_titles[3] = { "Config", "Menu", "" };
	const char* const* titles = tab_titles[active];
	if (active == 0)
		titles = sub == 0 ? aim_sa_titles : (sub == 1 ? aim_ab_titles : aim_tb_titles);
	else if (active == 1)
		titles = sub == 0 ? esp_pl_titles : (sub == 1 ? esp_pr_titles : esp_sk_titles);
	else if (active == 2)
		titles = sub == 0 ? wo_obj_titles : (sub == 1 ? wo_flt_titles : (sub == 2 ? wo_dsp_titles : wo_pl_titles));
	else if (active == 3)
		titles = sub == 0 ? scr_mov_titles : (sub == 1 ? scr_rad_titles : (sub == 2 ? scr_arr_titles : scr_sng_titles));
	else if (active == 4)
		titles = cfg_mnu_titles;
	if (esp_here && !esp_out) {
		float want = 0.f;
		if (drag == esp_i) {
			float x0 = os[esp_i].x;
			float y0 = os[esp_i].y;
			float x1 = x0 + ww[esp_i];
			float y1 = y0 + (float)hs[esp_i];
			float a0 = x0 > pos.x ? x0 : pos.x;
			float b0 = y0 > pos.y ? y0 : pos.y;
			float a1 = x1 < pos.x + size.x ? x1 : pos.x + size.x;
			float b1 = y1 < pos.y + size.y ? y1 : pos.y + size.y;
			float iw = a1 - a0;
			float ih = b1 - b0;
			if (iw < 0.f) iw = 0.f;
			if (ih < 0.f) ih = 0.f;
			float area = ww[esp_i] * (float)hs[esp_i];
			want = area > 1.f ? 1.f - (iw * ih) / area : 0.f;
		}
		esp_k = tween(esp_k, want, 14.f);
	}
	bool esp_morph = esp_here && !esp_out && (drag == esp_i || esp_k > 0.02f);
	if (esp_here && !esp_out && drag == esp_i && ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
		ImVec2 rel = io.MousePos;
		if (rel.x < pos.x || rel.x > pos.x + size.x || rel.y < pos.y || rel.y > pos.y + size.y) {
			esp_cw = ww[esp_i];
			esp_ch = (float)hs[esp_i];
			esp_anchor = os[esp_i];
			esp_out = true;
			if (active != 1) esp_k = 1.f;
			drag = -1;
			link_to = -1;
			link_col = -1;
			esp_morph = false;
		}
	}
	int order[6];
	int norder = 0;
	drag_order(nch, order, &norder);
	for (int k = 0; k < norder; ++k) {
		if (esp_here && order[k] == esp_i && (esp_out || esp_morph))
			continue;
		draw->ChannelsSetCurrent(drag == order[k] ? 1 : 0);
		child(ww[order[k]], draw, black, inset, pos, size, top, bot, os[order[k]], titles[order[k]], (float)hs[order[k]]);
	}
	if (active == 0 && nch > 1) {
		int s0 = sub == 0 ? 0 : (sub == 1 ? 1 : 4);
		draw->ChannelsSetCurrent(drag == 0 ? 1 : 0);
		draw->PushClipRect(ImVec2(os[0].x + 2.f, os[0].y + 2.f), ImVec2(os[0].x + ww[0] - 2.f, os[0].y + (float)hs[0] - 2.f), true);
		aim_tab(window, draw, accent, black, inset, box_h, drop_h, ImVec2(os[0].x + 10.f, os[0].y + 10.f), ww[0] - 20.f, s0);
		draw->PopClipRect();
		draw->ChannelsSetCurrent(drag == 1 ? 1 : 0);
		draw->PushClipRect(ImVec2(os[1].x + 2.f, os[1].y + 2.f), ImVec2(os[1].x + ww[1] - 2.f, os[1].y + (float)hs[1] - 2.f), true);
		aim_tab(window, draw, accent, black, inset, box_h, drop_h, ImVec2(os[1].x + 10.f, os[1].y + 10.f), ww[1] - 20.f, s0 | 2);
		draw->PopClipRect();
	}
	if (active == 1 && sub == 0) {
		draw->ChannelsSetCurrent(drag == 0 ? 1 : 0);
		draw->PushClipRect(ImVec2(os[0].x + 2.f, os[0].y + 2.f), ImVec2(os[0].x + ww[0] - 2.f, os[0].y + (float)hs[0] - 2.f), true);
		esp_players(window, draw, accent, black, inset, box_h, drop_h, ImVec2(os[0].x + 10.f, os[0].y + 10.f), ww[0] - 20.f, 0);
		draw->PopClipRect();
		if (nch > 1) {
			draw->ChannelsSetCurrent(drag == 1 ? 1 : 0);
			draw->PushClipRect(ImVec2(os[1].x + 2.f, os[1].y + 2.f), ImVec2(os[1].x + ww[1] - 2.f, os[1].y + (float)hs[1] - 2.f), true);
			esp_players(window, draw, accent, black, inset, box_h, drop_h, ImVec2(os[1].x + 10.f, os[1].y + 10.f), ww[1] - 20.f, 1);
			draw->PopClipRect();
		}
	} else if (active == 1 && sub == 2) {
		draw->ChannelsSetCurrent(drag == 0 ? 1 : 0);
		draw->PushClipRect(ImVec2(os[0].x + 2.f, os[0].y + 2.f), ImVec2(os[0].x + ww[0] - 2.f, os[0].y + (float)hs[0] - 2.f), true);
		sng_render_skins_page(draw, ImVec2(os[0].x + 10.f, os[0].y + 10.f), ww[0] - 20.f, (float)hs[0] - 20.f, accent, black);
		draw->PopClipRect();
	}
	g_pl_open.store((active == 2 && sub == 3) ? 1 : 0);
	if (active == 2) {
		if (sub == 0) {
			for (int i = 0; i < nch; i++) {
				draw->ChannelsSetCurrent(drag == i ? 1 : 0);
				draw->PushClipRect(ImVec2(os[i].x + 2.f, os[i].y + 2.f), ImVec2(os[i].x + ww[i] - 2.f, os[i].y + (float)hs[i] - 2.f), true);
				world_objects(window, draw, accent, black, inset, box_h, drop_h, ImVec2(os[i].x + 10.f, os[i].y + 10.f), ww[i] - 20.f, i);
				draw->PopClipRect();
			}
		} else if (sub == 1) {
			draw->ChannelsSetCurrent(drag == 0 ? 1 : 0);
			draw->PushClipRect(ImVec2(os[0].x + 2.f, os[0].y + 2.f), ImVec2(os[0].x + ww[0] - 2.f, os[0].y + (float)hs[0] - 2.f), true);
			world_filters(window, draw, accent, black, inset, box_h, drop_h, ImVec2(os[0].x + 10.f, os[0].y + 10.f), ww[0] - 20.f);
			draw->PopClipRect();
		} else if (sub == 2) {
			for (int i = 0; i < nch; i++) {
				draw->ChannelsSetCurrent(drag == i ? 1 : 0);
				draw->PushClipRect(ImVec2(os[i].x + 2.f, os[i].y + 2.f), ImVec2(os[i].x + ww[i] - 2.f, os[i].y + (float)hs[i] - 2.f), true);
				world_display(window, draw, accent, black, inset, box_h, ImVec2(os[i].x + 10.f, os[i].y + 10.f), ww[i] - 20.f, i);
				draw->PopClipRect();
			}
		} else {
			draw->ChannelsSetCurrent(drag == 0 ? 1 : 0);
			ImVec2 pa(os[0].x + 10.f, os[0].y + 10.f);
			float pw = ww[0] - 20.f;
			float ph = (float)hs[0] - 20.f;
			draw->PushClipRect(ImVec2(os[0].x + 2.f, os[0].y + 2.f), ImVec2(os[0].x + ww[0] - 2.f, os[0].y + (float)hs[0] - 2.f), true);
			static char pl_query[64] = {};
			static int pl_filter = 0;
			static int pl_sort = 0;
			static int pl_sel_id = -1;
			static char pl_sel_name[40] = {};
			static float pl_scroll = 0.f;
			static bool pl_bar_hold = false;
			static float pl_bar_grab = 0.f;
			static char pl_add_nick[40] = {};
			esp_frame pfr{};
			esp_snap_get(pfr);
			/* sng: also merge our RR_PLAYER roster from rr_game.c + saved offline friends */
			sng_merge_rr_players(pfr);
			{
				char saved_fr[64][40]{};
				int saved_n = esp_friend_list(saved_fr, 64);
				for (int sfi = 0; sfi < saved_n && pfr.n < 48; ++sfi) {
					bool present = false;
					for (int j = 0; j < pfr.n; ++j) {
						if (pfr.e[j].name[0] && _stricmp(pfr.e[j].name, saved_fr[sfi]) == 0) {
							present = true;
							break;
						}
					}
					if (!present) {
						esp_ent& dst = pfr.e[pfr.n++];
						std::memset(&dst, 0, sizeof(dst));
						dst.id = 0;
						std::snprintf(dst.name, sizeof(dst.name), "%s", saved_fr[sfi]);
						std::snprintf(dst.item, sizeof(dst.item), "Saved Friend");
					}
				}
			}
			bool have = pfr.n > 0;
			float bar_h = 24.f;
			float sw_w = pw > 380.f ? 168.f : (pw * 0.36f);
			if (sw_w < 96.f) sw_w = 96.f;
			ImVec2 sb_a(pa.x, pa.y);
			ImVec2 sb_b(pa.x + sw_w, pa.y + bar_h);
			draw->AddRectFilled(sb_a, sb_b, IM_COL32(10, 11, 14, 255), 6.f);
			draw->AddRect(sb_a, sb_b, IM_COL32(87, 97, 107, 56), 5.5f);
			lazy_icon(draw, LI_SEARCH, ImVec2(sb_a.x + 12.f, sb_a.y + 12.f), 5.2f, IM_COL32(87, 97, 107, 255));
			ImGui::SetCursorScreenPos(ImVec2(sb_a.x + 24.f, sb_a.y + 1.f));
			ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.f, 0.f, 0.f, 0.f));
			ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.88f, 0.90f, 0.93f, 1.f));
			ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.f, 4.f));
			ImGui::PushItemWidth(sw_w - 30.f);
			ImGui::InputText("##pl_search", pl_query, sizeof pl_query);
			ImGui::PopItemWidth();
			ImGui::PopStyleVar();
			ImGui::PopStyleColor(2);
			if (!pl_query[0]) {
				ImVec2 ts = ImGui::CalcTextSize("Search players...");
				draw->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(IM_ROUND(sb_a.x + 24.f), IM_ROUND(sb_a.y + (bar_h - ts.y) * 0.5f)), IM_COL32(87, 97, 107, 255), "Search players...");
			}
			const char* flt_labels[4] = { "All", "Cop", "Rob", "Frd" };
			float fx = sb_b.x + 6.f;
			float fy = pa.y;
			for (int f = 0; f < 4; f++) {
				ImVec2 fts = ImGui::CalcTextSize(flt_labels[f]);
				float fw = fts.x + 14.f;
				if (fx + fw > pa.x + pw - 56.f) {
					fx = pa.x;
					fy += bar_h + 6.f;
				}
				ImVec2 fa(fx, fy);
				ImVec2 fb(fx + fw, fy + bar_h);
				ImGui::SetCursorScreenPos(fa);
				char fid[20];
				ImFormatString(fid, sizeof fid, "##plf%d", f);
				if (ImGui::InvisibleButton(fid, ImVec2(fw, bar_h)))
					pl_filter = f;
				bool fhot = ImGui::IsItemHovered();
				if (fhot)
					ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
				bool fon = pl_filter == f;
				ImU32 fbg = fon ? (f == 3 ? IM_COL32(18, 46, 26, 255) : IM_COL32(34, 30, 12, 255)) : fhot ? IM_COL32(22, 24, 30, 255) : IM_COL32(12, 13, 17, 255);
				ImU32 fbd = fon ? (f == 3 ? IM_COL32(72, 235, 110, 195) : IM_COL32(252, 213, 1, 175)) : IM_COL32(87, 97, 107, 56);
				ImU32 ftc = fon ? (f == 3 ? IM_COL32(72, 235, 110, 255) : accent) : fhot ? IM_COL32(225, 228, 235, 255) : ui_muted;
				draw->AddRectFilled(fa, fb, fbg, 6.f);
				draw->AddRect(fa, fb, fbd, 5.5f);
				outlined(draw, black, ImVec2(IM_ROUND(fa.x + 7.f), IM_ROUND(fa.y + (bar_h - fts.y) * 0.5f)), ftc, flt_labels[f]);
				fx += fw + 4.f;
			}
			const char* sort_lbl = pl_sort ? "A-Z" : "Dist";
			ImVec2 sts = ImGui::CalcTextSize(sort_lbl);
			float sbtn_w = sts.x + 14.f;
			ImVec2 sbtn_a(pa.x + pw - sbtn_w, pa.y);
			ImVec2 sbtn_b(pa.x + pw, pa.y + bar_h);
			ImGui::SetCursorScreenPos(sbtn_a);
			if (ImGui::InvisibleButton("##pl_sort", ImVec2(sbtn_w, bar_h)))
				pl_sort = !pl_sort;
			bool shot = ImGui::IsItemHovered();
			if (shot)
				ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
			draw->AddRectFilled(sbtn_a, sbtn_b, shot ? IM_COL32(24, 26, 33, 255) : IM_COL32(14, 15, 20, 255), 6.f);
			draw->AddRect(sbtn_a, sbtn_b, shot ? IM_COL32(252, 213, 1, 145) : IM_COL32(87, 97, 107, 56), 5.5f);
			outlined(draw, black, ImVec2(IM_ROUND(sbtn_a.x + 7.f), IM_ROUND(sbtn_a.y + (bar_h - sts.y) * 0.5f)), shot ? accent : ui_muted, sort_lbl);

			auto str_ci = [](const char* hay, const char* needle) -> bool {
				if (!needle || !needle[0]) return true;
				if (!hay || !hay[0]) return false;
				for (const char* s = hay; *s; s++) {
					const char* a = s;
					const char* b = needle;
					while (*a && *b) {
						char ca = (*a >= 'A' && *a <= 'Z') ? (char)(*a + 32) : *a;
						char cb = (*b >= 'A' && *b <= 'Z') ? (char)(*b + 32) : *b;
						if (ca != cb) break;
						a++; b++;
					}
					if (!*b) return true;
				}
				return false;
			};

			int ord[48]{};
			float dist[48]{};
			int nf = 0;
			int sel_idx = -1;
			if (have) {
				for (int i = 0; i < pfr.n; i++) {
					const esp_ent& e = pfr.e[i];
					if (e.src & 8)
						continue;
					if (pl_sel_id > 0 && e.id == pl_sel_id) {
						sel_idx = i;
						if (e.name[0])
							std::snprintf(pl_sel_name, sizeof pl_sel_name, "%s", e.name);
					} else if (sel_idx < 0 && pl_sel_name[0] && e.name[0] && std::strcmp(e.name, pl_sel_name) == 0) {
						sel_idx = i;
						pl_sel_id = e.id;
					}
					bool is_fr = esp_friend_has(e.id, e.name);
					if (pl_filter == 1 && e.role != 1)
						continue;
					if (pl_filter == 2 && e.role != 2)
						continue;
					if (pl_filter == 3 && !is_fr)
						continue;
					const char* rname = e.role == 1 ? "Cop" : e.role == 2 ? "Robber" : "Citizen";
					char idbuf[20];
					ImFormatString(idbuf, sizeof idbuf, "%d", e.id);
					if (pl_query[0] && !str_ci(e.name, pl_query) && !str_ci(rname, pl_query) && !str_ci(idbuf, pl_query) && !str_ci(e.item, pl_query))
						continue;
					float dx = e.fx - pfr.cam[0];
					float dy = e.fy - pfr.cam[1];
					float dz = e.fz - pfr.cam[2];
					float d = sqrtf(dx * dx + dy * dy + dz * dz);
					int j = nf;
					while (j > 0) {
						const esp_ent& prev = pfr.e[ord[j - 1]];
						bool swap = false;
						if (pl_sort == 1) {
							const char* na = e.name[0] ? e.name : "~";
							const char* nb = prev.name[0] ? prev.name : "~";
							int cmp = 0;
							for (int k = 0; na[k] || nb[k]; k++) {
								unsigned char ca = (unsigned char)na[k];
								unsigned char cb = (unsigned char)nb[k];
								if (ca >= 'A' && ca <= 'Z') ca += 32;
								if (cb >= 'A' && cb <= 'Z') cb += 32;
								if (ca != cb) { cmp = (int)ca - (int)cb; break; }
							}
							swap = cmp < 0;
						} else {
							swap = dist[j - 1] > d;
						}
						if (!swap) break;
						dist[j] = dist[j - 1];
						ord[j] = ord[j - 1];
						j--;
					}
					dist[j] = d;
					ord[j] = i;
					nf++;
				}
			}

			char stat_hdr[64];
			ImFormatString(stat_hdr, sizeof stat_hdr, "Lobby: %d   |   Showing: %d   |   Friends: %d", have ? pfr.n : 0, nf, esp_friend_count());
			float hdr_y = fy + bar_h + 6.f;
			outlined(draw, black, ImVec2(pa.x, hdr_y), IM_COL32(123, 129, 161, 255), stat_hdr);

			bool has_sel = (pl_sel_id > 0 || pl_sel_name[0] != 0);
			float act_h = has_sel ? 56.f : 28.f;
			float list_y0 = hdr_y + 18.f;
			float list_bot = pa.y + ph - act_h - 6.f;
			float list_h = list_bot - list_y0;
			if (list_h < 24.f) list_h = 24.f;
			float row_h_pl = 28.f;
			float row_step = row_h_pl + 4.f;
			float total_h = (float)nf * row_step;
			float max_ps = total_h - list_h;
			if (max_ps < 0.f) max_ps = 0.f;
			if (pl_scroll > max_ps) pl_scroll = max_ps;
			if (pl_scroll < 0.f) pl_scroll = 0.f;

			if (!have) {
				outlined(draw, black, ImVec2(pa.x, list_y0 + 8.f), IM_COL32(123, 129, 161, 255), "No players detected yet.");
			} else if (nf == 0) {
				outlined(draw, black, ImVec2(pa.x, list_y0 + 8.f), IM_COL32(123, 129, 161, 255), "No players match the current filter.");
			} else {
				float row_w = max_ps > 0.f ? (pw - 9.f) : pw;
				if (max_ps > 0.f && mp.x >= pa.x && mp.x <= pa.x + pw && mp.y >= list_y0 && mp.y <= list_y0 + list_h && io.MouseWheel != 0.f) {
					pl_scroll -= io.MouseWheel * 38.f;
					io.MouseWheel = 0.f;
				}
				if (pl_scroll < 0.f) pl_scroll = 0.f;
				if (pl_scroll > max_ps) pl_scroll = max_ps;

				draw->PushClipRect(ImVec2(pa.x, list_y0), ImVec2(pa.x + row_w, list_y0 + list_h), true);
				float ry = list_y0 - pl_scroll;
				for (int oi = 0; oi < nf; oi++) {
					const esp_ent& e = pfr.e[ord[oi]];
					if (ry + row_h_pl >= list_y0 && ry <= list_y0 + list_h) {
						ImVec2 ra(pa.x, ry);
						ImVec2 rb(pa.x + row_w, ry + row_h_pl);
						ImGui::SetCursorScreenPos(ra);
						char rid_str[24];
						ImFormatString(rid_str, sizeof rid_str, "##plr_%d_%d", e.id, oi);
						if (ImGui::InvisibleButton(rid_str, ImVec2(row_w, row_h_pl))) {
							pl_sel_id = e.id;
							if (e.name[0])
								std::snprintf(pl_sel_name, sizeof pl_sel_name, "%s", e.name);
							else
								pl_sel_name[0] = 0;
						}
						bool rhot = ImGui::IsItemHovered();
						if (rhot)
							ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
						bool is_sel = (pl_sel_id > 0 && e.id == pl_sel_id) || (pl_sel_id <= 0 && pl_sel_name[0] && e.name[0] && std::strcmp(e.name, pl_sel_name) == 0);
						bool is_fr = esp_friend_has(e.id, e.name);
						ImU32 rbg = is_sel ? IM_COL32(28, 26, 15, 255) : is_fr ? IM_COL32(12, 22, 16, 255) : rhot ? IM_COL32(20, 22, 28, 255) : IM_COL32(12, 13, 17, 255);
						ImU32 rbd = is_sel ? IM_COL32(252, 213, 1, 175) : is_fr ? IM_COL32(72, 235, 110, 105) : rhot ? IM_COL32(120, 130, 145, 95) : IM_COL32(87, 97, 107, 45);
						draw->AddRectFilled(ra, rb, rbg, 6.f);
						draw->AddRect(ra, rb, rbd, 5.5f);

						ImU32 rc = e.role == 1 ? IM_COL32(64, 140, 255, 255) : e.role == 2 ? IM_COL32(255, 150, 30, 255) : IM_COL32(228, 230, 235, 255);
						ImU32 stripe = is_fr ? IM_COL32(72, 235, 110, 255) : rc;
						draw->AddRectFilled(ImVec2(ra.x + 1.f, ra.y + 4.f), ImVec2(ra.x + 4.f, rb.y - 4.f), stripe, 1.5f);

						char right[64];
						if (e.item[0]) {
							const char* wname = e.item;
							weapon_lookup(e.item, &wname, nullptr, nullptr);
							ImFormatString(right, sizeof right, "%s  |  %dm", wname, (int)(dist[oi] + 0.5f));
						} else
							ImFormatString(right, sizeof right, "%dm", (int)(dist[oi] + 0.5f));
						ImVec2 rsz = ImGui::CalcTextSize(right);
						float rx = rb.x - rsz.x - 10.f;
						outlined(draw, black, ImVec2(rx, ra.y + (row_h_pl - rsz.y) * 0.5f), ui_muted, right);

						float bx = rx - 6.f;
						auto draw_tag = [&](const char* txt, ImU32 tbg, ImU32 tbd, ImU32 ttc) {
							ImVec2 tts = ImGui::CalcTextSize(txt);
							float tw = tts.x + 10.f;
							float th = 16.f;
							if (bx - tw < ra.x + 90.f)
								return;
							ImVec2 ta(bx - tw, ra.y + (row_h_pl - th) * 0.5f);
							ImVec2 tb(bx, ta.y + th);
							draw->AddRectFilled(ta, tb, tbg, 4.f);
							draw->AddRect(ta, tb, tbd, 3.5f);
							outlined(draw, black, ImVec2(ta.x + 5.f, ta.y + (th - tts.y) * 0.5f), ttc, txt);
							bx -= tw + 4.f;
						};
						if (e.flags & fl_knocked)
							draw_tag("KO", IM_COL32(52, 16, 20, 255), IM_COL32(235, 75, 85, 180), IM_COL32(255, 110, 120, 255));
						if (is_fr)
							draw_tag("FRIEND", IM_COL32(16, 48, 24, 255), IM_COL32(72, 235, 110, 200), IM_COL32(72, 235, 110, 255));
						else if (e.mate)
							draw_tag("TEAM", IM_COL32(18, 34, 46, 255), IM_COL32(90, 195, 245, 160), IM_COL32(130, 215, 255, 255));

						const char* rname = e.role == 1 ? "Cop" : e.role == 2 ? "Robber" : "Citizen";
						char full_left[96];
						ImFormatString(full_left, sizeof full_left, "%s [%d] - %s", e.name[0] ? e.name : "Unknown", e.id, rname);
						char clip_left[96];
						float max_lw = (bx - 6.f) - (ra.x + 10.f);
						if (max_lw < 20.f) max_lw = 20.f;
						ellipsis(clip_left, sizeof clip_left, full_left, max_lw);
						outlined(draw, black, ImVec2(ra.x + 10.f, ra.y + (row_h_pl - ImGui::GetFontSize()) * 0.5f), is_fr ? IM_COL32(125, 245, 155, 255) : rc, clip_left);
					}
					ry += row_step;
				}
				draw->PopClipRect();

				if (max_ps > 0.f) {
					float sb_x0 = pa.x + pw - 5.f;
					float sb_x1 = pa.x + pw - 1.f;
					float th_h = list_h * (list_h / total_h);
					if (th_h < 18.f) th_h = 18.f;
					if (th_h > list_h) th_h = list_h;
					float th_y = list_y0 + (list_h - th_h) * (pl_scroll / max_ps);
					bool on_sb = mp.x >= sb_x0 - 2.f && mp.x <= sb_x1 + 2.f && mp.y >= list_y0 && mp.y <= list_y0 + list_h;
					if (pl_bar_hold) {
						if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
							float span = list_h - th_h;
							if (span < 1.f) span = 1.f;
							pl_scroll = (mp.y - pl_bar_grab - list_y0) / span * max_ps;
							if (pl_scroll < 0.f) pl_scroll = 0.f;
							if (pl_scroll > max_ps) pl_scroll = max_ps;
						} else {
							pl_bar_hold = false;
						}
					} else if (on_sb && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
						pl_bar_hold = true;
						pl_bar_grab = mp.y - th_y;
					}
					th_y = list_y0 + (list_h - th_h) * (pl_scroll / max_ps);
					draw->AddRectFilled(ImVec2(sb_x0, list_y0), ImVec2(sb_x1, list_y0 + list_h), ui_face, 2.f);
					draw->AddRectFilled(ImVec2(sb_x0, th_y), ImVec2(sb_x1, th_y + th_h), (pl_bar_hold || on_sb) ? accent : ui_held, 2.f);
				}
			}

			ImVec2 ac_a(pa.x, pa.y + ph - act_h);
			ImVec2 ac_b(pa.x + pw, pa.y + ph);
			if (!has_sel) {
				draw->AddRectFilled(ac_a, ac_b, IM_COL32(10, 11, 15, 255), 8.f);
				draw->AddRect(ac_a, ac_b, IM_COL32(87, 97, 107, 45), 7.5f);
				float add_w = 82.f;
				float inp_w = 180.f;
				if (inp_w + add_w + 24.f > pw) inp_w = pw - add_w - 24.f;
				ImVec2 in_a(ac_a.x + 8.f, ac_a.y + 3.f);
				ImVec2 in_b(in_a.x + inp_w, ac_b.y - 3.f);
				draw->AddRectFilled(in_a, in_b, IM_COL32(14, 15, 20, 255), 5.f);
				draw->AddRect(in_a, in_b, IM_COL32(87, 97, 107, 65), 5.f);
				ImGui::SetCursorScreenPos(ImVec2(in_a.x + 8.f, in_a.y + 1.f));
				ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.f, 0.f, 0.f, 0.f));
				ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.88f, 0.90f, 0.93f, 1.f));
				ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.f, 3.f));
				ImGui::PushItemWidth(inp_w - 16.f);
				bool enter_add = ImGui::InputText("##pl_add_nick", pl_add_nick, sizeof(pl_add_nick), ImGuiInputTextFlags_EnterReturnsTrue);
				ImGui::PopItemWidth();
				ImGui::PopStyleVar();
				ImGui::PopStyleColor(2);
				if (!pl_add_nick[0]) {
					ImVec2 ph_ts = ImGui::CalcTextSize("Add friend nickname...");
					draw->AddText(ImGui::GetFont(), ImGui::GetFontSize(),
								  ImVec2(IM_ROUND(in_a.x + 8.f), IM_ROUND(in_a.y + ((in_b.y - in_a.y) - ph_ts.y) * 0.5f)),
								  IM_COL32(87, 97, 107, 255), "Add friend nickname...");
				}
				ImVec2 ab_a(in_b.x + 6.f, in_a.y);
				ImVec2 ab_b(ab_a.x + add_w, in_b.y);
				ImGui::SetCursorScreenPos(ab_a);
				bool click_add = ImGui::InvisibleButton("##pl_add_btn", ImVec2(add_w, in_b.y - in_a.y));
				bool ahot = ImGui::IsItemHovered();
				if (ahot) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
				draw->AddRectFilled(ab_a, ab_b, ahot ? IM_COL32(26, 70, 36, 255) : IM_COL32(18, 52, 28, 255), 5.f);
				draw->AddRect(ab_a, ab_b, IM_COL32(72, 235, 110, 200), 5.f);
				ImVec2 ats = ImGui::CalcTextSize("+ Friend");
				outlined(draw, black, ImVec2(IM_ROUND(ab_a.x + (add_w - ats.x) * 0.5f), IM_ROUND(ab_a.y + ((ab_b.y - ab_a.y) - ats.y) * 0.5f)),
						 IM_COL32(95, 245, 130, 255), "+ Friend");
				if ((click_add || enter_add) && pl_add_nick[0]) {
					esp_friend_set(0, pl_add_nick, true);
					sng_sync_friends_to_cfg();
					pl_add_nick[0] = 0;
				}
				const char* hint = "or click a player above";
				ImVec2 hts = ImGui::CalcTextSize(hint);
				if (ab_b.x + 12.f + hts.x < ac_b.x - 8.f) {
					outlined(draw, black, ImVec2(IM_ROUND(ab_b.x + 10.f), IM_ROUND(ac_a.y + (act_h - hts.y) * 0.5f)), IM_COL32(123, 129, 161, 255), hint);
				}
			} else {
				const esp_ent* se = (sel_idx >= 0 && sel_idx < pfr.n) ? &pfr.e[sel_idx] : nullptr;
				bool sel_fr = esp_friend_has(pl_sel_id, pl_sel_name);
				draw->AddRectFilled(ac_a, ac_b, IM_COL32(10, 11, 15, 255), 8.f);
				draw->AddRect(ac_a, ac_b, sel_fr ? IM_COL32(72, 235, 110, 165) : IM_COL32(252, 213, 1, 110), 7.5f);

				float clr_w = 26.f;
				float fr_w = 88.f;
				float btn_h = 26.f;
				float btn_y = ac_a.y + (act_h - btn_h) * 0.5f;
				ImVec2 clr_a(ac_b.x - 10.f - clr_w, btn_y);
				ImVec2 clr_b(ac_b.x - 10.f, btn_y + btn_h);
				ImVec2 fr_a(clr_a.x - 6.f - fr_w, btn_y);
				ImVec2 fr_b(clr_a.x - 6.f, btn_y + btn_h);

				ImGui::SetCursorScreenPos(fr_a);
				if (ImGui::InvisibleButton("##pl_friend_btn", ImVec2(fr_w, btn_h))) {
					esp_friend_set(pl_sel_id, pl_sel_name, !sel_fr);
					sng_sync_friends_to_cfg();
				}
				bool fr_hot = ImGui::IsItemHovered();
				if (fr_hot)
					ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
				ImU32 fr_bg = sel_fr ? (fr_hot ? IM_COL32(26, 70, 36, 255) : IM_COL32(18, 52, 28, 255)) : (fr_hot ? IM_COL32(24, 30, 28, 255) : IM_COL32(18, 19, 25, 255));
				ImU32 fr_bd = sel_fr ? IM_COL32(72, 235, 110, 220) : (fr_hot ? IM_COL32(72, 235, 110, 165) : IM_COL32(87, 97, 107, 90));
				ImU32 fr_tc = sel_fr ? IM_COL32(95, 245, 130, 255) : (fr_hot ? IM_COL32(230, 240, 235, 255) : ui_text);
				draw->AddRectFilled(fr_a, fr_b, fr_bg, 6.f);
				draw->AddRect(fr_a, fr_b, fr_bd, 5.5f);
				if (sel_fr) {
					lazy_icon(draw, LI_CHECK, ImVec2(IM_ROUND(fr_a.x + 15.f), IM_ROUND(btn_y + btn_h * 0.5f)), 5.5f, IM_COL32(72, 235, 110, 255));
					ImVec2 fts = ImGui::CalcTextSize("Friend");
					outlined(draw, black, ImVec2(IM_ROUND(fr_a.x + 27.f), IM_ROUND(btn_y + (btn_h - fts.y) * 0.5f)), fr_tc, "Friend");
				} else {
					ImVec2 fts = ImGui::CalcTextSize("Friend");
					outlined(draw, black, ImVec2(IM_ROUND(fr_a.x + (fr_w - fts.x) * 0.5f), IM_ROUND(btn_y + (btn_h - fts.y) * 0.5f)), fr_tc, "Friend");
				}

				ImGui::SetCursorScreenPos(clr_a);
				if (ImGui::InvisibleButton("##pl_clear_btn", ImVec2(clr_w, btn_h))) {
					pl_sel_id = -1;
					pl_sel_name[0] = 0;
				}
				bool clr_hot = ImGui::IsItemHovered();
				if (clr_hot)
					ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
				draw->AddRectFilled(clr_a, clr_b, clr_hot ? IM_COL32(34, 20, 24, 255) : IM_COL32(18, 19, 25, 255), 6.f);
				draw->AddRect(clr_a, clr_b, clr_hot ? IM_COL32(230, 72, 82, 180) : IM_COL32(87, 97, 107, 90), 5.5f);
				ImVec2 xts = ImGui::CalcTextSize("x");
				outlined(draw, black, ImVec2(IM_ROUND(clr_a.x + (clr_w - xts.x) * 0.5f), IM_ROUND(btn_y + (btn_h - xts.y) * 0.5f - 1.f)), clr_hot ? IM_COL32(255, 110, 120, 255) : ui_muted, "x");

				float info_max_w = fr_a.x - 10.f - (ac_a.x + 12.f);
				if (info_max_w < 40.f) info_max_w = 40.f;
				char top_s[96], bot_s[96], top_c[96], bot_c[96];
				const char* dname = (se && se->name[0]) ? se->name : (pl_sel_name[0] ? pl_sel_name : "Unknown");
				if (se) {
					const char* rname = se->role == 1 ? "Cop" : se->role == 2 ? "Robber" : "Citizen";
					float ddx = se->fx - pfr.cam[0], ddy = se->fy - pfr.cam[1], ddz = se->fz - pfr.cam[2];
					int dm = (int)(sqrtf(ddx * ddx + ddy * ddy + ddz * ddz) + 0.5f);
					const char* st = (se->flags & fl_knocked) ? "Downed" : (se->flags & fl_vehicle) ? "In Vehicle" : "Alive";
					const char* wname = "Unarmed";
					if (se->item[0]) {
						wname = se->item;
						weapon_lookup(se->item, &wname, nullptr, nullptr);
					}
					ImFormatString(top_s, sizeof top_s, "%s [%d]%s", dname, se->id, sel_fr ? "  (Friend - Green ESP)" : "");
					ImFormatString(bot_s, sizeof bot_s, "%s  |  %dm  |  %s  |  %s", rname, dm, wname, st);
				} else {
					ImFormatString(top_s, sizeof top_s, "%s [%d]%s", dname, pl_sel_id, sel_fr ? "  (Friend - Green ESP)" : "");
					ImFormatString(bot_s, sizeof bot_s, "Not in current snapshot");
				}
				ellipsis(top_c, sizeof top_c, top_s, info_max_w);
				ellipsis(bot_c, sizeof bot_c, bot_s, info_max_w);
				outlined(draw, black, ImVec2(ac_a.x + 12.f, ac_a.y + 10.f), sel_fr ? IM_COL32(95, 245, 130, 255) : IM_COL32(255, 255, 255, 255), top_c);
				outlined(draw, black, ImVec2(ac_a.x + 12.f, ac_a.y + 30.f), ui_muted, bot_c);
			}
			draw->PopClipRect();
		}
	}
	if (active == 3 && nch > 0) {
		for (int i = 0; i < nch; i++) {
			int side_id = (sub == 0 && i == 1) ? 4 : sub;
			draw->ChannelsSetCurrent(drag == i ? 1 : 0);
			draw->PushClipRect(ImVec2(os[i].x + 2.f, os[i].y + 2.f), ImVec2(os[i].x + ww[i] - 2.f, os[i].y + (float)hs[i] - 2.f), true);
			screen_page(window, draw, accent, black, inset, box_h, drop_h, ImVec2(os[i].x + 10.f, os[i].y + 10.f), ww[i] - 20.f, side_id);
			draw->PopClipRect();
		}
	}
	if (active == 4 && nch > 0) {
		draw->ChannelsSetCurrent(drag == 0 ? 1 : 0);
		draw->PushClipRect(ImVec2(os[0].x + 2.f, os[0].y + 2.f), ImVec2(os[0].x + ww[0] - 2.f, os[0].y + (float)hs[0] - 2.f), true);
		cfg_page(window, draw, accent, black, inset, box_h, drop_h, ImVec2(os[0].x + 10.f, os[0].y + 10.f), ww[0] - 20.f);
		draw->PopClipRect();
		if (nch > 1) {
			draw->ChannelsSetCurrent(drag == 1 ? 1 : 0);
			draw->PushClipRect(ImVec2(os[1].x + 2.f, os[1].y + 2.f), ImVec2(os[1].x + ww[1] - 2.f, os[1].y + (float)hs[1] - 2.f), true);
			ImVec2 mo(os[1].x + 10.f, os[1].y + 10.f);
			float mw = ww[1] - 20.f;
			static const char* themes[] = { "sng Gold", "Lazy Lime", "Blue", "Dracula", "Lavender", "Olive", "Navy", "Rust", "Blood" };
			if (style_i < 0) style_i = 0;
			if (style_i > 8) style_i = 0;
			drop2(drop_h, window, box_h, draw, black, inset, accent, "##theme", mo, mw, themes, 9, nullptr, &style_i);
			float yk = mo.y + drop_h + 6.f;
			static int menu_listen = 0;
			static int menu_arm = 0;
			if (menu_listen) {
				if (menu_arm) {
					if (!(GetAsyncKeyState(VK_LBUTTON) & 0x8000))
						menu_arm = 0;
				} else {
					for (int vk = 1; vk < 256; vk++) {
						if (!(GetAsyncKeyState(vk) & 0x8000))
							continue;
						if (vk == VK_LBUTTON)
							continue;
						menu_listen = 0;
						g_menu_key = vk == VK_ESCAPE ? VK_DELETE : vk;
						break;
					}
				}
			}
			const char* kn = "del";
			char kb[8];
			if (menu_listen)
				kn = "...";
			else if (g_menu_key == VK_INSERT)
				kn = "ins";
			else if (g_menu_key == VK_HOME)
				kn = "home";
			else if (g_menu_key == VK_END)
				kn = "end";
			else if (g_menu_key == VK_PRIOR)
				kn = "pgup";
			else if (g_menu_key == VK_NEXT)
				kn = "pgdn";
			else if (g_menu_key == VK_RBUTTON)
				kn = "mouse2";
			else if (g_menu_key == VK_MBUTTON)
				kn = "mouse3";
			else if (g_menu_key == VK_XBUTTON1)
				kn = "mouse4";
			else if (g_menu_key == VK_XBUTTON2)
				kn = "mouse5";
			else if (g_menu_key == VK_SHIFT || g_menu_key == VK_LSHIFT || g_menu_key == VK_RSHIFT)
				kn = "shift";
			else if (g_menu_key == VK_CONTROL || g_menu_key == VK_LCONTROL || g_menu_key == VK_RCONTROL)
				kn = "ctrl";
			else if (g_menu_key == VK_MENU || g_menu_key == VK_LMENU || g_menu_key == VK_RMENU)
				kn = "alt";
			else if (g_menu_key == VK_CAPITAL)
				kn = "caps";
			else if (g_menu_key == VK_TAB)
				kn = "tab";
			else if (g_menu_key == VK_SPACE)
				kn = "space";
			else if (g_menu_key == VK_BACK)
				kn = "back";
			else if (g_menu_key == VK_RETURN)
				kn = "enter";
			else if (g_menu_key >= VK_F1 && g_menu_key <= VK_F12) {
				ImFormatString(kb, 8, "f%d", g_menu_key - VK_F1 + 1);
				kn = kb;
			} else if (g_menu_key >= 'A' && g_menu_key <= 'Z') {
				kb[0] = (char)(g_menu_key - 'A' + 'a');
				kb[1] = 0;
				kn = kb;
			} else if (g_menu_key >= '0' && g_menu_key <= '9') {
				kb[0] = (char)g_menu_key;
				kb[1] = 0;
				kn = kb;
			} else if (g_menu_key != VK_DELETE) {
				ImFormatString(kb, 8, "vk%d", g_menu_key);
				kn = kb;
			}
			float lab_x = mo.x + 6.f;
			ImVec2 ls = ImGui::CalcTextSize("Menu");
			outlined(draw, black, ImVec2(lab_x, yk + (box_h - ls.y) * 0.5f), ui_text, "Menu");
			float bw = ImGui::CalcTextSize(kn).x + 16.f;
			if (bw < box_h + 10.f) bw = box_h + 10.f;
			ImVec2 ba(IM_ROUND(mo.x + mw - bw), IM_ROUND(yk));
			ImVec2 bb(ba.x + bw, ba.y + box_h);
			ImGui::SetCursorScreenPos(ba);
			ImGuiID mid = window->GetID("##menu_key");
			ImRect br(ba, bb);
			ImGui::ItemSize(br);
			if (ImGui::ItemAdd(br, mid)) {
				bool hot = false;
				bool held = false;
				if (ImGui::ButtonBehavior(br, mid, &hot, &held)) {
					if (menu_listen) {
						menu_listen = 0;
						menu_arm = 0;
					} else {
						menu_listen = 1;
						menu_arm = 1;
					}
				}
				if (hot)
					ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
				draw->AddRectFilled(ba, bb, hot || menu_listen ? IM_COL32(28, 30, 38, 255) : IM_COL32(18, 19, 25, 255), 5.f);
				draw->AddRect(ba, bb, menu_listen ? accent : IM_COL32(87, 97, 107, 90), 5.f);
				ImVec2 ts = ImGui::CalcTextSize(kn);
				outlined(draw, black, ImVec2(ba.x + (bw - ts.x) * 0.5f, ba.y + (box_h - ts.y) * 0.5f), menu_listen ? accent : IM_COL32(163, 168, 174, 255), kn);
			}
			float yu = yk + box_h + 8.f;
			ImVec2 ua(IM_ROUND(mo.x), IM_ROUND(yu));
			ImVec2 ub(IM_ROUND(mo.x + mw), IM_ROUND(yu + box_h));
			ImGui::SetCursorScreenPos(ua);
			ImGuiID uid = window->GetID("##unload_menu");
			ImRect ur(ua, ub);
			ImGui::ItemSize(ur);
			if (ImGui::ItemAdd(ur, uid)) {
				bool uhot = false;
				bool uheld = false;
				if (ImGui::ButtonBehavior(ur, uid, &uhot, &uheld))
					PostQuitMessage(0);
				if (uhot)
					ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
				draw->AddRectFilled(ua, ub, uheld ? IM_COL32(160, 42, 48, 255) : (uhot ? IM_COL32(36, 20, 24, 255) : IM_COL32(18, 19, 25, 255)), 5.f);
				draw->AddRect(ua, ub, uhot ? IM_COL32(230, 72, 82, 180) : IM_COL32(87, 97, 107, 90), 5.f);
				ImVec2 uts = ImGui::CalcTextSize("Unload menu");
				outlined(draw, black, ImVec2(ua.x + (mw - uts.x) * 0.5f, ua.y + (box_h - uts.y) * 0.5f), uhot ? IM_COL32(255, 110, 118, 255) : ui_text, "Unload menu");
			}
			float ykb = yu + box_h + 8.f;
			ImGui::SetCursorScreenPos(ImVec2(mo.x, ykb));
			bool kb_on = g_kb_on != 0;
			checkbox(window, box_h, draw, accent, black, "Keybinds HUD", &kb_on, mw - box_h - 6.f);
			g_kb_on = kb_on ? 1 : 0;
			draw->PopClipRect();
		}
	}
	draw->ChannelsMerge();
	if (esp_morph) {
		esp_cw = ww[esp_i];
		esp_ch = (float)hs[esp_i];
		esp_anchor = os[esp_i];
	}
	esp_fly = esp_morph;
	if (esp_here && !esp_out && !esp_morph) {
		ImGui::SetCursorScreenPos(ImVec2(os[esp_i].x + 8.f, os[esp_i].y + 12.f));
		ImGui::BeginChild("##esp", ImVec2(ww[esp_i] - 16.f, (float)hs[esp_i] - 24.f), 0, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBackground);
		ImGui::PushClipRect(ImVec2(in.x + 2.f, in.y + 2.f), ImVec2(in.x + ins.x - 2.f, in.y + ins.y - 2.f), true);
		preview_show();
		ImGui::PopClipRect();
		ImGui::EndChild();
	}
	ImVec2 fr0[6], fr1[6];
	int title_bot[6];
	for (int i = 0; i < nch; ++i) {
		fr0[i] = os[i];
		fr1[i] = ImVec2(os[i].x + ww[i], os[i].y + (float)hs[i]);
		title_bot[i] = (int)(os[i].y + 10.f);
	}
	if (esp_out && esp_here) {
		fr0[0] = ImVec2(-100000.f, -100000.f);
		fr1[0] = fr0[0];
	}
	for (int i = 0; i < nch; ++i)
		if (mp.x >= fr0[i].x && mp.x < fr1[i].x && mp.y >= fr0[i].y && mp.y < fr1[i].y)
			block_drag = true;
	if (max_s > 0.f && mp.x >= bar_x0 && mp.x <= bar_x1 && mp.y >= bar_y0 && mp.y <= bar_y1)
		block_drag = true;
	if (pane_hold)
		block_drag = true;
	int skip = (esp_out && esp_here) ? esp_i : -1;
	resize_hit(active, secs_lay, nch, pane_hold, skip, fr0, fr1, colw, hs, &block_drag);
	if (move_childs && !pane_hold && !resize_held())
		drag_mouse(nch, seg_w, hs, fr0, fr1, title_bot);
	else if (!move_childs)
		drag = -1;
	ImGui::PopClipRect();
	if (max_s > 0.f) {
		thumb_y = bar_y0 + (track_h - thumb_h) * (pane_scroll[active] / max_s);
		draw->AddRectFilled(ImVec2(bar_x0, bar_y0), ImVec2(bar_x1, bar_y1), ui_face, 3.f);
		draw->AddRectFilled(ImVec2(bar_x0, thumb_y), ImVec2(bar_x1, thumb_y + thumb_h), ui_held, 3.f);
	}
	ImGui::PopFont();
	} else {
		ImGui::PopFont();
		drag = -1;
		if (!esp_out)
			esp_fly = false;
	}

	if (font_pushed)
		ImGui::PopFont();
	ui_plain = 0;

	bool in_win = mp.x >= pos.x && mp.x <= pos.x + size.x && mp.y >= pos.y && mp.y <= pos.y + size.y;
	if (!win_drag && drag < 0 && !block_drag && in_win && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !ImGui::IsAnyItemHovered() && ImGui::IsWindowHovered()) {
		win_drag = true;
		win_grab = ImVec2(mp.x - pos.x, mp.y - pos.y);
	}

	ImGui::End();
	esp_window(pos, size, in, ImVec2(in.x + ins.x, in.y + ins.y), black, inset, top, bot, gap, seg_w, active, secs_lay, hs, win_drag);
	menu_x = pos.x;
	menu_y = pos.y;
	menu_w = size.x;
	menu_h = size.y;
	world_cfg_put(g_wcfg_ui);
	ImGui::PopStyleColor(5);
}

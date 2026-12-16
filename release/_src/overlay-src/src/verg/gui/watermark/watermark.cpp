#include "gui/watermark/watermark.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "gui/state/state.h"
#include "gui/lazy/lazy.h"
#include "font/load-font/load_font.h"
#include "gui/widgets/outlined/outlined.h"
#include "gui/widgets/checkbox/checkbox.h"
#include "gui/widgets/drop/drop2.h"
#include "esp-cache/esp_cache.h"
#include <windows.h>
#include <cstdio>

static bool wm_on = true;
static bool wm_part[4] = { true, true, true, true };
static ImVec2 wm_pos(-1.f, 8.f);
static ImVec2 wm_right_anchor(-1.f, 8.f);
static bool wm_drag = false;
static ImVec2 wm_grab;
static int wm_behave = 0;

void watermark(ImGuiWindow* window, float box_h, ImDrawList* draw, ImU32 accent, ImU32 black, ImU32 inset, float drop_h, ImVec2 r0, float step, float ww, float wrap, float lab)
{
	ImGui::SetCursorScreenPos(r0);
	checkbox(window, box_h, draw, accent, black, "watermark", &wm_on, lab);
	static const char* wm_items[] = { "local time", "local zone", "pid", "username", "baseplayer id" };
	drop2(drop_h, window, box_h, draw, black, inset, accent, "##wm", ImVec2(r0.x, r0.y + step), ww - 16.f, wm_items, 5, wm_part, nullptr);
	float by = r0.y + step + drop_h + 6.f;
	char bl[32];
	ellipsis(bl, 32, "watermark behavior", wrap);
	ImVec2 bs = ImGui::CalcTextSize(bl);
	outlined(draw, black, ImVec2(r0.x, by + (box_h - bs.y) * 0.5f), ui_text, bl);
	static const char* behave_items[] = { "free", "top left", "top right", "bottom left", "bottom right", "upper ui", "down ui" };
	drop2(drop_h, window, box_h, draw, black, inset, accent, "##wmbeh", ImVec2(r0.x, by + step), ww - 16.f, behave_items, 7, nullptr, &wm_behave);
}

void watermark_bar(ImU32 black, ImU32 inset, ImVec2 pos, ImVec2 size)
{
	(void)black;
	(void)inset;
	(void)pos;
	(void)size;
	if (!wm_on)
		return;
	static ULONGLONG s_start = 0;
	if (!s_start)
		s_start = GetTickCount64();
	ULONGLONG elapsed = (GetTickCount64() - s_start) / 1000ULL;
	unsigned hrs = (unsigned)(elapsed / 3600ULL);
	unsigned mins = (unsigned)((elapsed % 3600ULL) / 60ULL);
	unsigned secs = (unsigned)(elapsed % 60ULL);
	char up_buf[32];
	std::snprintf(up_buf, sizeof up_buf, "%02u:%02u:%02u", hrs, mins, secs);

	static char win_user[64] = {};
	static bool win_user_ok = false;
	if (!win_user_ok) {
		DWORD un_sz = sizeof win_user;
		if (!GetUserNameA(win_user, &un_sz) || !win_user[0])
			std::snprintf(win_user, sizeof win_user, "user");
		win_user_ok = true;
	}

	int pid = g_self_id.load();
	char id_buf[96];
	if (pid > 0)
		std::snprintf(id_buf, sizeof id_buf, "%s (%d)", win_user, pid);
	else
		std::snprintf(id_buf, sizeof id_buf, "%s", win_user);

	ImGuiIO& io = ImGui::GetIO();
	ImFont* gf = g_font_geist ? g_font_geist : ImGui::GetFont();
	float fsz = 13.f;
	ImVec2 up_sz = gf->CalcTextSizeA(fsz, FLT_MAX, 0.f, up_buf);
	ImVec2 id_sz = gf->CalcTextSizeA(fsz, FLT_MAX, 0.f, id_buf);

	int lw_tex = 0, lh_tex = 0;
	void* logo = lazy_logo_tex(&lw_tex, &lh_tex);
	float logo_w = 34.f;
	float logo_h = (logo && lw_tex > 0) ? logo_w * ((float)lh_tex / (float)lw_tex) : 12.f;

	float row_h = 28.f;
	float pad_x = 10.f;
	float sep_gap = 10.f;
	float bw = pad_x + logo_w + sep_gap + 1.f + sep_gap + up_sz.x + sep_gap + 1.f + sep_gap + id_sz.x + pad_x;

	if (wm_pos.x < 0.f && io.DisplaySize.x > 0.f) {
		wm_pos.x = IM_ROUND((io.DisplaySize.x - bw) * 0.5f);
		wm_pos.y = 8.f;
	}
	ImVec2 wa(IM_ROUND(wm_pos.x), IM_ROUND(wm_pos.y));
	ImVec2 wb(wa.x + bw, wa.y + row_h);
	wm_right_anchor = ImVec2(wb.x + 8.f, wa.y);
	ImVec2 mp = io.MousePos;
	bool over = mp.x >= wa.x && mp.x <= wb.x && mp.y >= wa.y && mp.y <= wb.y;
	if (!menu_on)
		wm_drag = false;
	if (wm_drag) {
		if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
			wm_pos = ImVec2(mp.x - wm_grab.x, mp.y - wm_grab.y);
			if (wm_pos.x > io.DisplaySize.x - bw) wm_pos.x = io.DisplaySize.x - bw;
			if (wm_pos.y > io.DisplaySize.y - row_h) wm_pos.y = io.DisplaySize.y - row_h;
			if (wm_pos.x < 0.f) wm_pos.x = 0.f;
			if (wm_pos.y < 0.f) wm_pos.y = 0.f;
			wa = ImVec2(IM_ROUND(wm_pos.x), IM_ROUND(wm_pos.y));
			wb = ImVec2(wa.x + bw, wa.y + row_h);
		} else
			wm_drag = false;
	} else if (menu_on && over && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
		wm_drag = true;
		wm_grab = ImVec2(mp.x - wa.x, mp.y - wa.y);
	}

	ImDrawList* fg = ImGui::GetForegroundDrawList();
	fg->Flags |= ImDrawListFlags_AntiAliasedLines | ImDrawListFlags_AntiAliasedLinesUseTex | ImDrawListFlags_AntiAliasedFill;
	ImU32 accent = IM_COL32(252, 213, 1, 255);
	fg->AddRectFilled(wa, wb, IM_COL32(4, 4, 6, 238), 8.f);
	fg->AddRectFilledMultiColor(ImVec2(wa.x + 1.f, wa.y + 1.f), ImVec2(wb.x - 1.f, wa.y + 12.f),
		IM_COL32(255, 255, 255, 12), IM_COL32(255, 255, 255, 12),
		IM_COL32(255, 255, 255, 0), IM_COL32(255, 255, 255, 0));
	fg->AddRect(wa, wb, IM_COL32(255, 255, 255, 24), 8.f, 0, 1.0f);
	fg->AddRectFilled(ImVec2(wa.x + 10.f, wa.y), ImVec2(wb.x - 10.f, wa.y + 1.5f), accent, 1.f);

	float cx = wa.x + pad_x;
	float cy = wa.y + row_h * 0.5f;
	if (logo && lw_tex > 0 && lh_tex > 0) {
		ImVec2 la(IM_ROUND(cx), IM_ROUND(cy - logo_h * 0.5f));
		fg->AddImage((ImTextureID)logo, la, ImVec2(la.x + logo_w, la.y + logo_h));
	} else {
		fg->AddText(gf, fsz, ImVec2(IM_ROUND(cx), IM_ROUND(cy - up_sz.y * 0.5f)), accent, "sng");
	}
	cx += logo_w + sep_gap;
	fg->AddLine(ImVec2(IM_ROUND(cx), wa.y + 6.f), ImVec2(IM_ROUND(cx), wb.y - 6.f), IM_COL32(87, 97, 107, 90));
	cx += 1.f + sep_gap;
	fg->AddText(gf, fsz, ImVec2(IM_ROUND(cx), IM_ROUND(cy - up_sz.y * 0.5f)), IM_COL32(235, 237, 242, 255), up_buf);
	cx += up_sz.x + sep_gap;
	fg->AddLine(ImVec2(IM_ROUND(cx), wa.y + 6.f), ImVec2(IM_ROUND(cx), wb.y - 6.f), IM_COL32(87, 97, 107, 90));
	cx += 1.f + sep_gap;
	fg->AddText(gf, fsz, ImVec2(IM_ROUND(cx), IM_ROUND(cy - id_sz.y * 0.5f)), accent, id_buf);
}

ImVec2 watermark_right_anchor()
{
	return wm_right_anchor;
}

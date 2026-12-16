#include "gui/esp-window/esp_window.h"
#include "gui/preview.h"
#include "gui/state/state.h"
#include "gui/drag/apply-link/apply_link.h"
#include "gui/widgets/tween/tween.h"
#include "gui/widgets/child/child-fn/child_fn.h"
#include "gui/widgets/child/row/row.h"
#include "imgui_internal.h"

bool esp_out = false;
bool esp_fly = false;
ImVec2 esp_anchor;
float esp_cw = 200.f;
float esp_ch = 200.f;
float esp_k = 0.f;
int esp_page = 1;
int esp_i = 1;

static bool esp_drag = false;
static ImVec2 esp_grab;

void esp_window(ImVec2 pos, ImVec2 size, ImVec2 inner_min, ImVec2 inner_max, ImU32 black, ImU32 inset, ImU32 top, ImU32 bot, float gap, int seg_w, int active, int secs_lay, const int* hs, bool win_drag)
{
	if (esp_out || esp_fly) {
		ImGuiIO& io = ImGui::GetIO();
		const char* ename = "esp preview";
		ImVec2 emp = io.MousePos;
		bool over = emp.x >= pos.x && emp.x <= pos.x + size.x && emp.y >= pos.y && emp.y <= pos.y + size.y;
		if (esp_out) {
			float want = 1.f;
			if (esp_drag)
				want = over ? 0.f : 1.f;
			esp_k = tween(esp_k, want, 14.f);
		}
		float k = esp_k;
		float ww = esp_cw + 16.f * k;
		float hh = esp_ch + 40.f * k;
		int to = -1;
		int under = 1;
		int side = 0;
		int col = -1;
		int slot = active == 1 ? 1 : active == 3 ? 3 : 2;
		int ncol = active == 3 ? secs_lay : 2;
		bool can_drop = esp_drag && over && active < 2 && s_count > 0;
		if (can_drop) {
			int best = 1000000;
			float padg = gap * 0.5f;
			for (int i = 0; i < s_count; i++) {
				int ic = col_of[active][i];
				if (ic < 0) ic = 0;
				if (ic > 3) ic = 3;
				int iw = s_colw[ic] > 0 ? s_colw[ic] : seg_w;
				float x0 = pos.x + (float)pos_x[i];
				float y0 = pos.y + (float)pos_y[i];
				float x1 = x0 + (float)iw;
				float y1 = y0 + (float)hs[i];
				if (emp.x < x0 || emp.x > x1 || emp.y < y0 - padg || emp.y > y1 + padg) continue;
				float rx = (emp.x - x0) / (float)iw;
				int sd = 0;
				int un = 1;
				int d;
				if (ncol > 1 && rx >= 0.72f) { sd = 1; d = (int)(x1 - emp.x); }
				else if (ncol > 1 && rx <= 0.28f) { sd = -1; d = (int)(emp.x - x0); }
				else {
					un = emp.y >= (y0 + y1) * 0.5f ? 1 : 0;
					float edge = un ? y1 : y0;
					d = (int)(emp.y - edge);
					if (d < 0) d = -d;
				}
				if (sd > 0 && ic + 1 >= ncol) sd = 0;
				if (sd < 0 && ic <= 0) sd = 0;
				if (sd == 0 && (rx >= 0.72f || rx <= 0.28f)) {
					un = emp.y >= (y0 + y1) * 0.5f ? 1 : 0;
					float edge = un ? y1 : y0;
					d = (int)(emp.y - edge);
					if (d < 0) d = -d;
				}
				if (d < best) { best = d; to = i; under = un; side = sd; }
			}
			if (to < 0) {
				int bd = 1000000;
				float x = emp.x - pos.x;
				int colx = s_left;
				for (int c = 0; c < ncol; c++) {
					int w = s_colw[c] > 0 ? s_colw[c] : seg_w;
					int mid = colx + w / 2;
					int d = (int)x - mid;
					if (d < 0) d = -d;
					if (d < bd) { bd = d; col = c; }
					colx += w + (int)gap;
				}
			}
		}
		float gx = pos.x + (float)s_left;
		float gy = pos.y + (float)s_top;
		int gw = seg_w;
		if (col >= 0) {
			for (int c = 0; c < col; c++) {
				int w = s_colw[c] > 0 ? s_colw[c] : seg_w;
				gx += (float)w + gap;
			}
			gw = s_colw[col] > 0 ? s_colw[col] : seg_w;
		} else if (to >= 0) {
			int tc = col_of[active][to];
			if (tc < 0) tc = 0;
			if (tc > 3) tc = 3;
			gx = pos.x + (float)pos_x[to];
			gy = pos.y + (float)pos_y[to];
			gw = s_colw[tc] > 0 ? s_colw[tc] : seg_w;
			if (side > 0) {
				gx += (float)gw + gap;
				int nc = tc + 1;
				if (nc < ncol) gw = s_colw[nc] > 0 ? s_colw[nc] : seg_w;
			} else if (side < 0) {
				int pc = tc - 1;
				int pw = pc >= 0 && s_colw[pc] > 0 ? s_colw[pc] : seg_w;
				gx -= (float)pw + gap;
				gw = pw;
			} else if (under) gy += (float)hs[to] + gap;
			else gy -= esp_ch + gap;
		}
		ImVec2 wp(esp_anchor.x - 8.f * k, esp_anchor.y - 32.f * k);
		if (esp_drag && ImGui::IsMouseDown(ImGuiMouseButton_Left))
			wp = ImVec2(emp.x - esp_grab.x, emp.y - esp_grab.y);
		else if (esp_drag) {
			esp_drag = false;
			if (can_drop) {
				apply_link(col_of[active], row_of[active], ncol, slot, to, under, side, col);
				esp_page = active;
				esp_i = esp_page == 1 ? 1 : esp_page == 3 ? 3 : 2;
				esp_out = false;
				ax[slot] = gx;
				ay[slot] = gy;
				ax_seen |= 1 << slot;
			}
		} else if (!win_drag && drag < 0 && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && emp.x >= wp.x && emp.x <= wp.x + ww && emp.y >= wp.y && emp.y < wp.y + 32.f) {
			esp_drag = true;
			esp_grab = ImVec2(emp.x - wp.x, emp.y - wp.y);
		}
		if (esp_drag)
			esp_anchor = ImVec2(wp.x + 8.f * k, wp.y + 32.f * k);
		if (can_drop) {
			ImDrawList* fg = ImGui::GetForegroundDrawList();
			float gx1 = gx + (float)gw;
			float gy1 = gy + esp_ch;
			float px0 = inner_min.x + 2.f;
			float py0 = inner_min.y + 2.f;
			float px1 = inner_max.x - 2.f;
			float py1 = inner_max.y - 2.f;
			if (gx < px0) gx = px0;
			if (gy < py0) gy = py0;
			if (gx1 > px1) gx1 = px1;
			if (gy1 > py1) gy1 = py1;
			if (gx1 > gx && gy1 > gy) {
			ImU32 gfill = IM_COL32(252, 213, 1, 36);
			ImU32 gline = IM_COL32(252, 213, 1, 225);
			fg->Flags |= ImDrawListFlags_AntiAliasedLines | ImDrawListFlags_AntiAliasedLinesUseTex | ImDrawListFlags_AntiAliasedFill;
			fg->AddRectFilled(ImVec2(gx, gy), ImVec2(gx1, gy1), gfill, 10.f);
			fg->AddRect(ImVec2(gx, gy), ImVec2(gx1, gy1), gline, 9.5f, 0, 1.5f);
			}
		}
		ImGuiWindowFlags wf = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav;
		static int was_out = 0;
		int just = esp_out && !was_out;
		was_out = esp_out ? 1 : 0;
		bool lock_size = !esp_out || esp_fly || esp_drag || k < 0.98f || just;
		if (lock_size)
			wf |= ImGuiWindowFlags_NoResize;
		if (esp_fly && !esp_out)
			wf |= ImGuiWindowFlags_NoInputs;
		ImGui::SetNextWindowPos(wp, ImGuiCond_Always);
		ImGui::SetNextWindowSizeConstraints(ImVec2(140.f, 160.f), io.DisplaySize);
		if (lock_size)
			ImGui::SetNextWindowSize(ImVec2(ww, hh), ImGuiCond_Always);
		ImGui::Begin("##espwin", nullptr, wf);
		ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());
		ImVec2 ep = ImGui::GetWindowPos();
		ImVec2 es = ImGui::GetWindowSize();
		if (!lock_size) {
			esp_cw = es.x - 16.f * k;
			esp_ch = es.y - 40.f * k;
			if (esp_cw < 64.f) esp_cw = 64.f;
			if (esp_ch < 64.f) esp_ch = 64.f;
		}
		ImDrawList* ed = ImGui::GetWindowDrawList();
		ed->Flags |= ImDrawListFlags_AntiAliasedLines | ImDrawListFlags_AntiAliasedLinesUseTex | ImDrawListFlags_AntiAliasedFill;
		ed->AddRectFilled(ep, ImVec2(ep.x + es.x, ep.y + es.y), IM_COL32(2, 2, 3, 255), 14.f);
		ed->AddRect(ep, ImVec2(ep.x + es.x, ep.y + es.y), IM_COL32(87, 97, 107, 56), 13.5f);
		float cww = es.x - 16.f * k;
		float ch = es.y - 40.f * k;
		if (cww < 1.f) cww = 1.f;
		if (ch < 1.f) ch = 1.f;
		ImVec2 cp(ep.x + 8.f * k, ep.y + 32.f * k);
		const char* from_n = "preview";
		child(cww, ed, black, inset, ep, es, top, bot, cp, "", ch);
		ImVec2 from_sz = ImGui::CalcTextSize(from_n);
		ImVec2 to_sz = ImGui::CalcTextSize(ename);
		int tw = (int)from_sz.x;
		if (from_sz.x > (float)tw)
			tw++;
		float cut_x0 = (float)(int)(cp.x + cww * 0.1f);
		float cut_x1 = cut_x0 + 3.f + (float)tw + 3.f;
		float cut_a = 1.f - k;
		if (cut_a > 0.02f && es.y > 1.f) {
			float t0 = (cp.y - ep.y) / es.y;
			float t1 = (cp.y + 1.f - ep.y) / es.y;
			ImVec4 ga = ImGui::ColorConvertU32ToFloat4(top);
			ImVec4 gb = ImGui::ColorConvertU32ToFloat4(bot);
			ImVec4 ca = ImGui::ColorConvertU32ToFloat4(row(ga, gb, t0));
			ImVec4 cb = ImGui::ColorConvertU32ToFloat4(row(ga, gb, t1));
			ca.w = cut_a;
			cb.w = cut_a;
			ed->AddRectFilledMultiColor(ImVec2(cut_x0, cp.y), ImVec2(cut_x1, cp.y + 2.f), ImGui::ColorConvertFloat4ToU32(ca), ImGui::ColorConvertFloat4ToU32(ca), ImGui::ColorConvertFloat4ToU32(cb), ImGui::ColorConvertFloat4ToU32(cb));
		}
		float gy0 = 0.f;
		float gy1 = 0.f;
		bool ink = false;
		ImFontBaked* font = ImGui::GetFontBaked();
		for (const unsigned char* s = (const unsigned char*)from_n; *s; ++s) {
			ImFontGlyph* g = font->FindGlyph((ImWchar)*s);
			if (!g || g->Y0 == g->Y1)
				continue;
			if (!ink) {
				gy0 = g->Y0;
				gy1 = g->Y1;
				ink = true;
			} else {
				if (g->Y0 < gy0)
					gy0 = g->Y0;
				if (g->Y1 > gy1)
					gy1 = g->Y1;
			}
		}
		float mid = ink ? ((gy0 - 1.f) + (gy1 + 1.f)) * 0.5f : from_sz.y * 0.5f;
		float x_from = cut_x0 + 3.f;
		float y_from = cp.y + 1.f - mid;
		float x_to = ep.x + 10.f;
		float y_to = ep.y + 4.f + (24.f - to_sz.y) * 0.5f;
		float tx = x_from + (x_to - x_from) * k;
		float ty = y_from + (y_to - y_from) * k;
		const char* ns[2] = { from_n, ename };
		int as[2] = { (int)(cut_a * 255.f + 0.5f), (int)(k * 255.f + 0.5f) };
		ImDrawList* td = ImGui::GetForegroundDrawList();
		for (int i = 0; i < 2; i++) {
			if (as[i] <= 0)
				continue;
			ImU32 sh = IM_COL32(0, 0, 0, as[i]);
			ImU32 tc = IM_COL32(205, 214, 244, as[i]);
			ImVec2 p(tx, ty);
			td->AddText(ImVec2(p.x + 1.f, p.y), sh, ns[i]);
			td->AddText(ImVec2(p.x - 1.f, p.y), sh, ns[i]);
			td->AddText(ImVec2(p.x, p.y + 1.f), sh, ns[i]);
			td->AddText(ImVec2(p.x, p.y - 1.f), sh, ns[i]);
			td->AddText(ImVec2(p.x + 1.f, p.y + 1.f), sh, ns[i]);
			td->AddText(ImVec2(p.x - 1.f, p.y - 1.f), sh, ns[i]);
			td->AddText(ImVec2(p.x + 1.f, p.y - 1.f), sh, ns[i]);
			td->AddText(ImVec2(p.x - 1.f, p.y + 1.f), sh, ns[i]);
			td->AddText(p, tc, ns[i]);
		}
		ImGui::SetCursorScreenPos(ImVec2(cp.x + 8.f, cp.y + 12.f));
		ImGui::BeginChild("##esp", ImVec2(cww - 16.f, ch - 24.f), 0, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBackground);
		preview_show();
		ImGui::EndChild();
		ImGui::End();
	}
}

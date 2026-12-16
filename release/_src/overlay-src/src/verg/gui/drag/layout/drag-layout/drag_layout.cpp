#include "gui/drag/layout/drag-layout/drag_layout.h"
#include "gui/drag/layout/place/place.h"
#include "gui/drag/apply-link/apply_link.h"
#include "gui/state/state.h"
#include "imgui.h"

void drag_layout(int count, int gap, int left, int seg_w, const int* hs, int top, int page, const int* colw)
{
	if (page < 0) page = 0;
	if (page > 4) page = 4;
	s_page = page;
	s_left = left;
	s_gap = gap;
	s_w = seg_w;
	for (int c = 0; c < 4; c++) {
		int w = colw[c];
		if (w < 1) w = seg_w;
		s_colw[c] = w;
	}
	s_count = count;
	s_top = top;
	int col_p[6], row_p[6];
	for (int j = 0; j < 6; j++)
	{
		col_p[j] = col_of[page][j];
		row_p[j] = row_of[page][j];
	}
	bool have = drag >= 0 && drag < count && (link_col >= 0 || (link_to >= 0 && link_to != drag && link_to < count));
	if (have)
		apply_link(col_p, row_p, count, drag, link_to, link_under, link_side, link_col);
	place(count, left, seg_w, gap, hs, col_p, row_p, pos_x, pos_y, colw);
	ImVec2 wp = ImGui::GetWindowPos();
	ImVec2 mp0 = ImGui::GetIO().MousePos;
	static int wp_seen = 0;
	static float last_wx = 0.f;
	static float last_wy = 0.f;
	float wdx = 0.f;
	float wdy = 0.f;
	if (wp_seen) {
		wdx = wp.x - last_wx;
		wdy = wp.y - last_wy;
	}
	last_wx = wp.x;
	last_wy = wp.y;
	wp_seen = 1;
	float dt = ImGui::GetIO().DeltaTime * 14.f;
	if (dt > 1.f) dt = 1.f;
	float tw = (float)seg_w;
	if (!aw_seen)
	{
		aw = tw;
		aw_seen = 1;
	}
	else
		aw += (tw - aw) * dt;
	for (int i = 0; i < count; i++)
	{
		float tx = wp.x + (float)pos_x[i];
		float ty = wp.y + (float)pos_y[i];
		if (drag == i)
		{
			tx = mp0.x - grab_x;
			ty = mp0.y - grab_y;
		}
		if (!(ax_seen & (1 << i)))
		{
			ax[i] = tx;
			ay[i] = ty;
			ax_seen |= 1 << i;
		}
		else
		{
			if (drag != i) {
				ax[i] += wdx;
				ay[i] += wdy;
			}
			float k = drag == i ? 1.f : dt;
			ax[i] += (tx - ax[i]) * k;
			ay[i] += (ty - ay[i]) * k;
		}
	}
	if (have)
	{
		static float sx = 0.f;
		static float sy = 0.f;
		static int slot_key = -1;
		int key = link_col + 8 + link_to * 16 + link_under * 128 + (link_side + 1) * 256 + drag * 1024;
		float tx = (float)pos_x[drag];
		float ty = (float)pos_y[drag];
		if (slot_key != key)
		{
			sx = tx;
			sy = ty;
			slot_key = key;
		}
		else
		{
			sx += (tx - sx) * dt;
			sy += (ty - sy) * dt;
		}
		int ix = (int)(sx + 0.5f);
		int iy = (int)(sy + 0.5f);
		int gw = seg_w;
		if (drag >= 0 && drag < count) {
			int dc = col_p[drag];
			if (dc < 0) dc = 0;
			if (dc > 3) dc = 3;
			gw = s_colw[dc];
		}
		float x0 = wp.x + (float)ix;
		float y0 = wp.y + (float)iy;
		float x1 = x0 + (float)gw;
		float y1 = y0 + (float)hs[drag];
		ImDrawList* sdl = ImGui::GetWindowDrawList();
		ImU32 fill = IM_COL32(252, 213, 1, 36);
		ImU32 line = IM_COL32(252, 213, 1, 225);
		sdl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1), fill, 10.f);
		sdl->AddRect(ImVec2(x0, y0), ImVec2(x1, y1), line, 9.5f, 0, 1.5f);
	}
}

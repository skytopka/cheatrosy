#include "gui/drag/mouse/drag_mouse.h"
#include "gui/drag/apply-link/apply_link.h"
#include "gui/state/state.h"
#include "imgui.h"

void drag_mouse(int count, int seg_w, const int* hs, const ImVec2* r0, const ImVec2* r1, const int* title_bot)
{
	ImVec2 mp = ImGui::GetIO().MousePos;
	if (drag < 0 && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
	{
		for (int i = 0; i < count; i++)
			if (mp.x >= r0[i].x && mp.x <= r1[i].x && mp.y >= r0[i].y - 24.f && mp.y <= (float)title_bot[i] + 6.f)
			{
				drag = i;
				drag_x = mp.x;
				drag_y = mp.y;
				grab_x = mp.x - r0[i].x;
				grab_y = mp.y - r0[i].y;
				link_to = -1;
			}
	}
	if (drag >= 0 && ImGui::IsMouseReleased(ImGuiMouseButton_Left))
	{
		if (link_col >= 0 || (link_to >= 0 && link_to != drag && link_to < count))
			apply_link(col_of[s_page], row_of[s_page], count, drag, link_to, link_under, link_side, link_col);
		drag = -1;
		link_to = -1;
		link_col = -1;
	}
	else if (drag >= 0 && ImGui::IsMouseDown(ImGuiMouseButton_Left))
	{
		int dx = (int)(mp.x - drag_x);
		int dy = (int)(mp.y - drag_y);
		if (dx < 0) dx = -dx;
		if (dy < 0) dy = -dy;
		int prev_to = link_to;
		int prev_under = link_under;
		int prev_side = link_side;
		int prev_col = link_col;
		link_to = -1;
		link_col = -1;
		if (dx >= 4 || dy >= 4)
		{
			int one_col = 1;
			int col0 = -1;
			for (int i = 0; i < count; i++)
			{
				int c = col_of[s_page][i];
				if (c < 0) c = 0;
				if (col0 < 0) col0 = c;
				else if (c != col0) { one_col = 0; break; }
			}
			int best = 1000000;
			ImVec2 hit = ImGui::GetWindowPos();
			float pad = (float)s_gap * 0.5f;
			for (int i = 0; i < count; i++)
			{
				if (i == drag) continue;
				float x0 = hit.x + (float)pos_x[i];
				float y0 = hit.y + (float)pos_y[i];
				int ic = col_of[s_page][i];
				if (ic < 0) ic = 0;
				if (ic > 3) ic = 3;
				int iw = s_colw[ic] > 0 ? s_colw[ic] : seg_w;
				float x1 = x0 + (float)iw;
				float y1 = y0 + (float)hs[i];
				if (mp.x < x0 || mp.x > x1 || mp.y < y0 - pad || mp.y > y1 + pad) continue;
				float rx = (mp.x - x0) / (float)iw;
				int side = 0;
				int under = 1;
				int d;
				if (!one_col && rx >= 0.72f)
				{
					side = 1;
					d = (int)(x1 - mp.x);
				}
				else if (!one_col && rx <= 0.28f)
				{
					side = -1;
					d = (int)(mp.x - x0);
				}
				else
				{
					if (mp.y < y0) under = 0;
					else if (mp.y > y1) under = 1;
					else under = mp.y >= (y0 + y1) * 0.5f ? 1 : 0;
					float edge = under ? y1 : y0;
					d = (int)(mp.y - edge);
					if (d < 0) d = -d;
				}
				int tc = col_of[s_page][i];
				if (tc < 0) tc = 0;
				int side_was = side;
				if (side > 0 && tc + 1 >= s_count) side = 0;
				if (side < 0 && tc <= 0) side = 0;
				if (side_was != 0 && side == 0) {
					if (mp.y < y0) under = 0;
					else if (mp.y > y1) under = 1;
					else under = mp.y >= (y0 + y1) * 0.5f ? 1 : 0;
					float edge = under ? y1 : y0;
					d = (int)(mp.y - edge);
					if (d < 0) d = -d;
				}
				if (d < best)
				{
					best = d;
					link_to = i;
					link_under = under;
					link_side = side;
				}
			}
			if (link_to < 0 && link_col < 0 && (prev_col >= 0 || (prev_to >= 0 && prev_to != drag)))
			{
				int dc = col_of[s_page][drag];
				if (dc < 0) dc = 0;
				if (dc > 3) dc = 3;
				int dw = s_colw[dc] > 0 ? s_colw[dc] : seg_w;
				float x0 = hit.x + (float)pos_x[drag] - 8.f;
				float y0 = hit.y + (float)pos_y[drag] - 8.f;
				float x1 = hit.x + (float)pos_x[drag] + (float)dw + 8.f;
				float y1 = hit.y + (float)pos_y[drag] + (float)hs[drag] + 8.f;
				if (mp.x >= x0 && mp.x <= x1 && mp.y >= y0 && mp.y <= y1)
				{
					link_to = prev_to;
					link_under = prev_under;
					link_side = prev_side;
					link_col = prev_col;
				}
			}
			if (link_to < 0 && link_col < 0)
			{
				int near_i = -1;
				int near_under = 1;
				int near_d = 1000000;
				for (int i = 0; i < count; i++)
				{
					if (i == drag) continue;
					int nc = col_of[s_page][i];
					if (nc < 0) nc = 0;
					if (nc > 3) nc = 3;
					int nw = s_colw[nc] > 0 ? s_colw[nc] : seg_w;
					float x0 = hit.x + (float)pos_x[i];
					float x1 = x0 + (float)nw;
					if (mp.x < x0 || mp.x > x1) continue;
					float y0 = hit.y + (float)pos_y[i];
					float y1 = y0 + (float)hs[i];
					int d0 = (int)(mp.y - y0);
					int d1 = (int)(mp.y - y1);
					if (d0 < 0) d0 = -d0;
					if (d1 < 0) d1 = -d1;
					if (d0 < near_d)
					{
						near_d = d0;
						near_i = i;
						near_under = 0;
					}
					if (d1 < near_d)
					{
						near_d = d1;
						near_i = i;
						near_under = 1;
					}
				}
				if (near_i >= 0)
				{
					link_to = near_i;
					link_under = near_under;
					link_side = 0;
				}
				else if (s_count > 0)
				{
					int slot = 0;
					int best = 1000000;
					float x = mp.x - hit.x;
					int colx = s_left;
					for (int c = 0; c < s_count; c++)
					{
						int w = s_colw[c] > 0 ? s_colw[c] : s_w;
						int mid = colx + w / 2;
						int d = (int)x - mid;
						if (d < 0) d = -d;
						if (d < best)
						{
							best = d;
							slot = c;
						}
						colx += w + s_gap;
					}
					link_col = slot;
				}
			}
		}
	}
}

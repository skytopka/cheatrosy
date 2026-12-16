#include "gui/drag/resize/resize.h"
#include "gui/state/state.h"

static int rs_h[5][6];
static int rs_w[5][6];
static int rs_i = -1;
static int rs_mode = 0;
static int rs_page = 0;
static float rs_mx = 0.f;
static float rs_my = 0.f;
static int min_one = 48;
static int min_three = 48;
static int min_btn_h = 28;
static int drag_inner = 0;
static int drag_gaps = 0;
static int drag_lay = 3;
static int drag_page = 0;
static int fit_done = 0;
static int fit_ncol = 2;
static int mins_fresh = 0;
static int shown[4];

static int col_need(int page, int col)
{
	int m = min_one;
	if (page == 3)
	{
		int bc = col_of[3][1];
		if (bc < 0) bc = 0;
		if (bc > 3) bc = 3;
		if (col == bc) m = min_three;
	}
	if (m < 48) m = 48;
	return m;
}

static int page_ncol(int page, int lay)
{
	int n = 2;
	if (page == 3) n = lay;
	if (n < 0) n = 0;
	if (n > 4) n = 4;
	return n;
}

void resize_drag(int active, int secs_lay, int inner_w, int gaps, const int* col_of_page)
{
	drag_inner = inner_w;
	drag_gaps = gaps;
	drag_lay = secs_lay;
	drag_page = active;
	fit_done = 0;
	mins_fresh = 0;

	if (rs_i >= 0)
	{
		if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
		{
			ImVec2 mp = ImGui::GetIO().MousePos;
			int dx = (int)(mp.x - rs_mx);
			int dy = (int)(mp.y - rs_my);
			const int* cols = col_of[rs_page];
			if (col_of_page && rs_page == active)
				cols = col_of_page;
			int c = cols[rs_i];
			if (c < 0) c = 0;
			if (c > 3) c = 3;
			int nc = page_ncol(rs_page, secs_lay);
			if (rs_mode & 2)
			{
				int need = col_need(rs_page, c);
				rs_w[rs_page][c] += dx;
				if (rs_w[rs_page][c] < need) rs_w[rs_page][c] = need;
				if (c + 1 < nc)
				{
					int need2 = col_need(rs_page, c + 1);
					rs_w[rs_page][c + 1] -= dx;
					if (rs_w[rs_page][c + 1] < need2)
					{
						int back = need2 - rs_w[rs_page][c + 1];
						rs_w[rs_page][c + 1] = need2;
						rs_w[rs_page][c] -= back;
						if (rs_w[rs_page][c] < need) rs_w[rs_page][c] = need;
					}
				}
				else
				{
					int used = gaps;
					for (int k = 0; k < c; k++)
						used += rs_w[rs_page][k];
					int maxw = inner_w - used;
					if (maxw < need) maxw = need;
					if (rs_w[rs_page][c] > maxw) rs_w[rs_page][c] = maxw;
				}
			}
			if (rs_mode & 1)
			{
				rs_h[rs_page][rs_i] += dy;
				int mh = 28;
				if (rs_page == 3 && rs_i == 1 && min_btn_h > mh) mh = min_btn_h;
				if (rs_h[rs_page][rs_i] < mh) rs_h[rs_page][rs_i] = mh;
			}
		}
		else
			rs_i = -1;
	}
	rs_mx = ImGui::GetIO().MousePos.x;
	rs_my = ImGui::GetIO().MousePos.y;
}

void resize_mins(float dots_w)
{
	int cell = (int)(dots_w + 8.f);
	if (cell < 12) cell = 12;
	min_one = cell + 16;
	min_three = cell * 3 + 12 + 16;
	if (min_three < min_one) min_three = min_one;
	mins_fresh = 1;
}

int resize_width(int page, int col, int fallback)
{
	if (col < 0) col = 0;
	if (col > 3) col = 3;
	int ncol = page_ncol(page, drag_lay);
	if (!fit_done && page == drag_page)
	{
		int any = 0;
		for (int c = 0; c < ncol; c++)
			if (rs_w[page][c] > 0)
				any = 1;
		if (any)
		{
			int sum = 0;
			for (int c = 0; c < ncol; c++)
			{
				if (rs_w[page][c] <= 0) rs_w[page][c] = fallback;
				sum += rs_w[page][c];
			}
			int room = drag_inner - drag_gaps;
			if (sum > room && sum > 0)
			{
				for (int c = 0; c < ncol; c++)
				{
					int w = rs_w[page][c] * room / sum;
					int need = col_need(page, c);
					if (w < need) w = need;
					rs_w[page][c] = w;
				}
			}
		}
		fit_done = 1;
		fit_ncol = ncol;
	}
	int use_n = ncol;
	if (page == drag_page) use_n = fit_ncol;
	int w = fallback;
	if (col < use_n && rs_w[page][col] > 0)
		w = rs_w[page][col];
	if (mins_fresh && page == drag_page && col < use_n)
	{
		int need = col_need(page, col);
		if (rs_w[page][col] > 0 && rs_w[page][col] < need)
		{
			rs_w[page][col] = need;
			w = rs_w[page][col];
		}
		if (w < need) w = need;
	}
	shown[col] = w;
	return w;
}

int resize_height(int page, int child, int natural)
{
	if (child < 0) child = 0;
	if (child > 5) child = 5;
	if (page == 3 && child == 1 && natural > min_btn_h)
		min_btn_h = natural;
	if (page < 0 || page > 4) return natural;
	if (rs_h[page][child] > 0)
	{
		int mh = 28;
		if (page == 3 && child == 1 && min_btn_h > mh) mh = min_btn_h;
		if (rs_h[page][child] < mh) rs_h[page][child] = mh;
		return rs_h[page][child];
	}
	return natural;
}

int resize_column_count(int active, int secs_lay, int esp_on, int esp_i)
{
	if (active == 3)
	{
		int lim = secs_lay - 1;
		if (lim < 0) lim = 0;
		if (lim > 3) lim = 3;
		for (int i = 0; i < 4; i++)
			if (col_of[3][i] > lim)
				col_of[3][i] = lim;
		int extra = 0;
		for (int c = lim + 1; c < 4; c++)
		{
			if (rs_w[3][c] > 0)
			{
				extra += rs_w[3][c];
				rs_w[3][c] = 0;
			}
		}
		if (extra > 0)
		{
			int n = lim + 1;
			int part = extra / n;
			int rem = extra - part * n;
			for (int c = 0; c < n; c++)
			{
				if (rs_w[3][c] <= 0) rs_w[3][c] = shown[c];
				rs_w[3][c] += part;
				if (c == 0) rs_w[3][c] += rem;
				shown[c] = rs_w[3][c];
			}
		}
	}
	if (esp_on && (active == 0 || active == 1))
	{
		int ei = esp_i;
		if (ei < 0) ei = active == 1 ? 1 : 2;
		if (ei > 3) ei = 3;
		if (col_of[active][ei] > 1)
			col_of[active][ei] = 1;
	}
	int n = s_count;
	if (active == 4) n = 2;
	if (active == 3) n = secs_lay;
	if (active == 0 || active == 2) n = 2;
	s_count = n;
	return n;
}

void resize_hit(int active, int secs_lay, int nch, bool pane_hold, int skip, const ImVec2* r0, const ImVec2* r1, const int* colw, const int* hs, bool* block_drag)
{
	ImVec2 mp = ImGui::GetIO().MousePos;
	float grip = 5.f;
	int hit_i = -1;
	int hit_mode = 0;
	for (int i = 0; i < nch; i++)
	{
		if (i == skip)
			continue;
		bool right = mp.x >= r1[i].x - grip && mp.x <= r1[i].x + 2.f && mp.y >= r0[i].y && mp.y <= r1[i].y + 2.f;
		bool bot = mp.y >= r1[i].y - grip && mp.y <= r1[i].y + 2.f && mp.x >= r0[i].x && mp.x <= r1[i].x + 2.f;
		if (!right && !bot)
			continue;
		hit_i = i;
		hit_mode = (bot ? 1 : 0) | (right ? 2 : 0);
		break;
	}
	if (hit_i >= 0 || rs_i >= 0)
	{
		if (block_drag)
			*block_drag = true;
		int mode = rs_i >= 0 ? rs_mode : hit_mode;
		ImGuiMouseCursor cur = ImGuiMouseCursor_ResizeNWSE;
		if (mode == 1) cur = ImGuiMouseCursor_ResizeNS;
		else if (mode == 2) cur = ImGuiMouseCursor_ResizeEW;
		ImGui::SetMouseCursor(cur);
	}
	if (rs_i < 0 && drag < 0 && !pane_hold && hit_i >= 0 && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
	{
		rs_i = hit_i;
		rs_mode = hit_mode;
		rs_page = active;
		if (hit_mode & 2)
		{
			int nc = page_ncol(active, secs_lay);
			for (int c = 0; c < nc; c++)
				if (rs_w[active][c] <= 0)
					rs_w[active][c] = colw[c];
		}
		if ((hit_mode & 1) && rs_h[active][hit_i] <= 0)
			rs_h[active][hit_i] = hs[hit_i];
	}
}

int resize_held()
{
	return rs_i >= 0 ? 1 : 0;
}

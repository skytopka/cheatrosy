#include "gui/drag/layout/place/place.h"
#include "gui/state/state.h"

void place(int count, int left, int seg_w, int gap, const int* hs, int* cols, int* rows, int* ox, int* oy, const int* colw)
{
		for (int c = 0; c < count; c++)
		{
			int ids[6], n = 0;
			for (int i = 0; i < count; i++)
			{
				int cc = cols[i];
				if (cc < 0) cc = 0;
				if (cc >= count) cc = count - 1;
				if (cc == c) ids[n++] = i;
			}
			if (!n) continue;
			for (int a = 0; a < n; a++)
				for (int b = a + 1; b < n; b++)
					if (rows[ids[b]] < rows[ids[a]])
					{
						int t = ids[a];
						ids[a] = ids[b];
						ids[b] = t;
					}
			int py = s_top;
			int px = left;
			for (int k = 0; k < c; k++) {
				int w = colw[k];
				if (w < 1) w = seg_w;
				px += w + gap;
			}
			for (int a = 0; a < n; a++)
			{
				ox[ids[a]] = px;
				oy[ids[a]] = py;
				py += hs[ids[a]] + gap + 14;
			}
		}
}

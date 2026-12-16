#include "gui/drag/apply-link/apply_link.h"
#include "gui/drag/take-out/take_out.h"
#include "gui/drag/put-at/put_at.h"

void apply_link(int* cols, int* rows, int count, int id, int to, int under, int side, int abs_col)
{
	if (id < 0 || id >= count)
		return;
	if (to >= 0 && to < count && to != id) {
		int tc = cols[id];
		int tr = rows[id];
		cols[id] = cols[to];
		rows[id] = rows[to];
		cols[to] = tc;
		rows[to] = tr;
		return;
	}
	if (abs_col >= 0 && abs_col != cols[id]) {
		for (int i = 0; i < count; i++) {
			if (i != id && cols[i] == abs_col) {
				int tc = cols[id];
				int tr = rows[id];
				cols[id] = cols[i];
				rows[id] = rows[i];
				cols[i] = tc;
				rows[i] = tr;
				return;
			}
		}
	}
	take_out(cols, rows, id);
	if (abs_col >= 0)
		put_at(cols, rows, id, abs_col, 0, count);
	else if (side != 0 && to >= 0)
		put_at(cols, rows, id, cols[to] + (side > 0 ? 1 : -1), 0, count);
	else if (to >= 0)
		put_at(cols, rows, id, cols[to], rows[to] + (under ? 1 : 0), count);
}

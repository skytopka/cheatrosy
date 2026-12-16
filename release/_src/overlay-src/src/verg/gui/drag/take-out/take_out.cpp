#include "gui/drag/take-out/take_out.h"

void take_out(int* cols, int* rows, int id)
{
	int oldc = cols[id];
	int oldr = rows[id];
	for (int j = 0; j < 4; j++)
		if (cols[j] == oldc && rows[j] > oldr)
			rows[j]--;
}

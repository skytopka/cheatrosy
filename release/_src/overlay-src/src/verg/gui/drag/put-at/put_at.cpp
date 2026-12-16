#include "gui/drag/put-at/put_at.h"

void put_at(int* cols, int* rows, int id, int nc, int nr, int count)
{
	if (nc < 0) nc = 0;
	if (nc >= count) nc = count - 1;
	for (int j = 0; j < 4; j++)
		if (j != id && cols[j] == nc && rows[j] >= nr)
			rows[j]++;
	cols[id] = nc;
	rows[id] = nr;
}

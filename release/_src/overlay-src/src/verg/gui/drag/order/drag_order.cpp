#include "gui/drag/order/drag_order.h"
#include "gui/state/state.h"

void drag_order(int count, int* order, int* norder)
{
	*norder = 0;
	for (int i = 0; i < count; i++)
		if (i != drag)
			order[(*norder)++] = i;
	if (drag >= 0 && drag < count)
		order[(*norder)++] = drag;
}

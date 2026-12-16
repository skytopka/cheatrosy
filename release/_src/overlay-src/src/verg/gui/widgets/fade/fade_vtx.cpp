#include "gui/widgets/fade/fade_vtx.h"

void fade_vtx(ImDrawList* dl, float a)
{
	if (!dl || a >= 0.999f) return;
	ImDrawVert* v = dl->VtxBuffer.Data;
	int n = dl->VtxBuffer.Size;
	for (int i = 0; i < n; i++) {
		ImU32 c = v[i].col;
		int al = (int)(((c >> IM_COL32_A_SHIFT) & 0xFF) * a);
		v[i].col = (c & ~IM_COL32_A_MASK) | ((ImU32)al << IM_COL32_A_SHIFT);
	}
}

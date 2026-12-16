#include "gui/widgets/color-u32/color_swatch_u32.h"
#include "gui/widgets/color/color_swatch.h"

void color_swatch_u32(ImGuiWindow* window, ImDrawList* draw, ImU32 black, ImU32 inset, const char* id, unsigned* col, float x, float y, float box_h)
{
	float c[4];
	for (int i = 0; i < 4; i++)
		c[i] = (float)((*col >> (i * 8)) & 255u) / 255.f;
	color_swatch(window, draw, black, inset, id, c, x, y, box_h);
	unsigned o = 0;
	for (int i = 0; i < 4; i++) {
		int v = (int)(c[i] * 255.f + 0.5f);
		if (v < 0) v = 0;
		if (v > 255) v = 255;
		o |= (unsigned)v << (i * 8);
	}
	*col = o;
}

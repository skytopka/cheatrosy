#include "gui/widgets/check-int/check_int.h"
#include "gui/widgets/checkbox/checkbox.h"

void check_int(ImGuiWindow* window, float box_h, ImDrawList* draw, ImU32 accent, ImU32 black, const char* label, int* v, float label_w)
{
	bool b = *v != 0;
	checkbox(window, box_h, draw, accent, black, label, &b, label_w);
	*v = b ? 1 : 0;
}

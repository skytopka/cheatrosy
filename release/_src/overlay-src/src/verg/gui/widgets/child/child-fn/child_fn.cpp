#include "gui/widgets/child/child-fn/child_fn.h"
#include "gui/widgets/child/row/row.h"
#include "gui/widgets/outlined/outlined.h"
#include "gui/state/state.h"
#include "imgui_internal.h"

void child(float cw, ImDrawList* draw, ImU32 black, ImU32 inset, ImVec2 pos, ImVec2 size, ImU32 top, ImU32 bot, ImVec2 p, const char* title, float h)
{
	(void)black;
	(void)inset;
	(void)pos;
	(void)size;
	(void)top;
	(void)bot;
	char shown[96];
	shown[0] = 0;
	float room = cw - 8.f;
	if (room < 1.f) room = 1.f;
	if (title && title[0])
		ellipsis(shown, 96, title, room);
	if (shown[0]) {
		ImFont* f = ImGui::GetFont();
		draw->AddText(f, 12.f, ImVec2(IM_ROUND(p.x + 2.f), IM_ROUND(p.y - 16.f)), IM_COL32(123, 129, 161, 255), shown);
	}
	ImVec2 q(p.x + cw, p.y + h);
	draw->AddRectFilled(p, q, IM_COL32(5, 5, 7, 255), 10.f);
	draw->AddRect(p, q, IM_COL32(87, 97, 107, 56), 9.5f);
}

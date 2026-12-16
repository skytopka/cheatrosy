#include "gui/drag/anim-y/drag_anim_y.h"
#include "imgui.h"
#include "gui/state/state.h"

float drag_anim_y(int i)
{
	return ay[i] - ImGui::GetWindowPos().y;
}

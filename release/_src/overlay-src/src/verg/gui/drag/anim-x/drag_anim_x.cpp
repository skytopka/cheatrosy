#include "gui/drag/anim-x/drag_anim_x.h"
#include "imgui.h"
#include "gui/state/state.h"

float drag_anim_x(int i)
{
	return ax[i] - ImGui::GetWindowPos().x;
}

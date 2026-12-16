#include "gui/widgets/child/row/row.h"

ImU32 row(ImVec4 ga, ImVec4 gb, float t)
{
	float u = 1.f - t;
	return ImGui::ColorConvertFloat4ToU32(ImVec4(ga.x * u + gb.x * t, ga.y * u + gb.y * t, ga.z * u + gb.z * t, 1.f));
}

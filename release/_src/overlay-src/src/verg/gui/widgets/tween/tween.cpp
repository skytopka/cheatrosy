#include "gui/widgets/tween/tween.h"
#include "imgui.h"

float tween(float cur, float to, float speed)
{
	float k = ImGui::GetIO().DeltaTime * speed;
	if (k > 1.f) k = 1.f;
	return cur + (to - cur) * k;
}

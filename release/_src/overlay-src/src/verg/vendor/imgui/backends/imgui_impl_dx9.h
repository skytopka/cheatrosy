// dear imgui: Renderer Backend for DirectX9
// Fixed-function. Device is g_dx9. No state blocks.

#pragma once
#include "imgui/imgui.h"
#ifndef IMGUI_DISABLE

IMGUI_IMPL_API bool ImGui_ImplDX9_Init();
IMGUI_IMPL_API void ImGui_ImplDX9_Shutdown();
IMGUI_IMPL_API void ImGui_ImplDX9_NewFrame();
IMGUI_IMPL_API void ImGui_ImplDX9_RenderDrawData(ImDrawData* draw_data);
IMGUI_IMPL_API bool ImGui_ImplDX9_CreateDeviceObjects();
IMGUI_IMPL_API void ImGui_ImplDX9_InvalidateDeviceObjects();
IMGUI_IMPL_API void ImGui_ImplDX9_UpdateTexture(ImTextureData* tex);

#endif

#pragma once
#include <windows.h>
#include <d3d11.h>
#include <imgui.h>
#include <string>

namespace overlay {

struct Ctx {
    HWND hwnd = nullptr;
    HWND game = nullptr;
    ID3D11Device* dev = nullptr;
    ID3D11DeviceContext* ctx = nullptr;
    IDXGISwapChain* swap = nullptr;
    ID3D11RenderTargetView* rtv = nullptr;
    int w = 1920, h = 1080;
    bool show_menu = false;        // launch into game, user hits INSERT to configure
};

extern Ctx g_ov;

bool init(const wchar_t* game_window_title);
void frame_begin();
void frame_end();
void shutdown();
void follow_game();

} // namespace overlay

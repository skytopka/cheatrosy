#include "theme.hpp"
#include <imgui.h>
#include <imgui_internal.h>
#include <cstddef>
#include <string>
#include <windows.h>

// Palette lifted from Neverlose Reloaded (examples/example_win32_directx9/gui.cpp).
// Compact dark-blue chrome: deep background, blue accent, soft mid panels.

namespace theme {

static ImFont* g_font_body = nullptr;
static ImFont* g_font_head = nullptr;
static ImFont* g_font_icon = nullptr;

static inline ImVec4 rgba(int r, int g, int b, int a = 255) {
    return ImVec4(r / 255.f, g / 255.f, b / 255.f, a / 255.f);
}

void apply() {
    ImGuiStyle& s = ImGui::GetStyle();
    s.WindowRounding   = 8.f;
    s.ChildRounding    = 6.f;
    s.FrameRounding    = 4.f;
    s.PopupRounding    = 6.f;
    s.ScrollbarRounding = 4.f;
    s.GrabRounding     = 4.f;
    s.TabRounding      = 4.f;
    s.WindowBorderSize = 1.f;
    s.FrameBorderSize  = 0.f;
    s.PopupBorderSize  = 1.f;
    s.WindowPadding    = ImVec2(14, 12);
    s.FramePadding     = ImVec2(10, 6);
    s.ItemSpacing      = ImVec2(10, 8);
    s.ItemInnerSpacing = ImVec2(6, 4);
    s.IndentSpacing    = 18.f;
    s.ScrollbarSize    = 10.f;
    s.GrabMinSize      = 10.f;

    ImVec4* c = s.Colors;
    c[ImGuiCol_Text]                 = rgba(220, 224, 232);
    c[ImGuiCol_TextDisabled]         = rgba(110, 116, 128);
    c[ImGuiCol_WindowBg]             = rgba(14, 16, 22, 245);
    c[ImGuiCol_ChildBg]              = rgba(20, 23, 31, 255);
    c[ImGuiCol_PopupBg]              = rgba(16, 19, 26, 250);
    c[ImGuiCol_Border]               = rgba(42, 48, 62, 180);
    c[ImGuiCol_BorderShadow]         = rgba(0, 0, 0, 0);
    c[ImGuiCol_FrameBg]              = rgba(26, 30, 40);
    c[ImGuiCol_FrameBgHovered]       = rgba(34, 40, 54);
    c[ImGuiCol_FrameBgActive]        = rgba(38, 46, 62);
    c[ImGuiCol_TitleBg]              = rgba(14, 16, 22);
    c[ImGuiCol_TitleBgActive]        = rgba(18, 22, 30);
    c[ImGuiCol_TitleBgCollapsed]     = rgba(14, 16, 22);
    c[ImGuiCol_MenuBarBg]            = rgba(18, 22, 30);
    c[ImGuiCol_ScrollbarBg]          = rgba(14, 16, 22);
    c[ImGuiCol_ScrollbarGrab]        = rgba(50, 58, 74);
    c[ImGuiCol_ScrollbarGrabHovered] = rgba(66, 78, 100);
    c[ImGuiCol_ScrollbarGrabActive]  = rgba(82, 98, 128);
    c[ImGuiCol_CheckMark]            = rgba(96, 165, 250);
    c[ImGuiCol_SliderGrab]           = rgba(96, 165, 250);
    c[ImGuiCol_SliderGrabActive]     = rgba(129, 184, 255);
    c[ImGuiCol_Button]               = rgba(28, 34, 48);
    c[ImGuiCol_ButtonHovered]        = rgba(44, 58, 86);
    c[ImGuiCol_ButtonActive]         = rgba(64, 102, 161);
    c[ImGuiCol_Header]               = rgba(30, 60, 108, 140);
    c[ImGuiCol_HeaderHovered]        = rgba(40, 80, 140, 170);
    c[ImGuiCol_HeaderActive]         = rgba(60, 110, 180, 200);
    c[ImGuiCol_Separator]            = rgba(42, 48, 62, 180);
    c[ImGuiCol_SeparatorHovered]     = rgba(70, 90, 120, 200);
    c[ImGuiCol_SeparatorActive]      = rgba(96, 165, 250);
    c[ImGuiCol_ResizeGrip]           = rgba(96, 165, 250, 60);
    c[ImGuiCol_ResizeGripHovered]    = rgba(96, 165, 250, 120);
    c[ImGuiCol_ResizeGripActive]     = rgba(96, 165, 250, 180);
    c[ImGuiCol_Tab]                  = rgba(18, 22, 30);
    c[ImGuiCol_TabHovered]           = rgba(60, 110, 180, 180);
    c[ImGuiCol_TabActive]            = rgba(30, 60, 108);
    c[ImGuiCol_TabUnfocused]         = rgba(14, 16, 22);
    c[ImGuiCol_TabUnfocusedActive]   = rgba(22, 28, 40);
    c[ImGuiCol_PlotLines]            = rgba(96, 165, 250);
    c[ImGuiCol_PlotLinesHovered]     = rgba(129, 184, 255);
    c[ImGuiCol_PlotHistogram]        = rgba(96, 165, 250);
    c[ImGuiCol_PlotHistogramHovered] = rgba(129, 184, 255);
    c[ImGuiCol_TextSelectedBg]       = rgba(60, 110, 180, 120);
    c[ImGuiCol_DragDropTarget]       = rgba(96, 165, 250, 220);
    c[ImGuiCol_NavHighlight]         = rgba(96, 165, 250);
    c[ImGuiCol_NavWindowingHighlight]= rgba(255, 255, 255, 120);
    c[ImGuiCol_NavWindowingDimBg]    = rgba(10, 12, 18, 200);
    c[ImGuiCol_ModalWindowDimBg]     = rgba(10, 12, 18, 180);
}

// Build an absolute path to a file sitting next to our exe. CWD is unreliable
// (Explorer / scheduled task / PLAY.bat all pass different CWDs). The exe
// directory is the one thing we can trust.
static std::string exe_relative(const char* rel) {
    static std::string exe_dir;
    if (exe_dir.empty()) {
        char buf[MAX_PATH];
        DWORD n = GetModuleFileNameA(nullptr, buf, MAX_PATH);
        if (n == 0 || n == MAX_PATH) { exe_dir = ".\\"; }
        else {
            exe_dir.assign(buf, n);
            size_t slash = exe_dir.find_last_of("\\/");
            if (slash != std::string::npos) exe_dir.resize(slash + 1);
            else exe_dir = ".\\";
        }
    }
    return exe_dir + rel;
}

static bool file_exists(const std::string& p) {
    DWORD a = GetFileAttributesA(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

void load_fonts() {
    ImGuiIO& io = ImGui::GetIO();
    io.Fonts->Clear();
    ImFontConfig cfg{};
    cfg.OversampleH = cfg.OversampleV = 2;
    cfg.PixelSnapH = true;

    std::string body = exe_relative("assets\\Inter-Medium.ttf");
    std::string head = exe_relative("assets\\Inter-SemiBold.ttf");
    std::string icon = exe_relative("assets\\fa-solid-900.ttf");

    // Body font — fall back to imgui's embedded default if missing.
    if (file_exists(body))
        g_font_body = io.Fonts->AddFontFromFileTTF(body.c_str(), 15.f, &cfg);
    if (!g_font_body) g_font_body = io.Fonts->AddFontDefault();

    // Merge Font Awesome ONLY if its file exists. Previous code hard-asserted.
    static const ImWchar fa_range[] = { 0xf000, 0xf8ff, 0 };
    if (file_exists(icon)) {
        ImFontConfig mcfg{};
        mcfg.MergeMode = true;
        mcfg.PixelSnapH = true;
        mcfg.GlyphMinAdvanceX = 13.f;
        io.Fonts->AddFontFromFileTTF(icon.c_str(), 13.f, &mcfg, fa_range);
    }

    if (file_exists(head))
        g_font_head = io.Fonts->AddFontFromFileTTF(head.c_str(), 17.f, &cfg);
    if (!g_font_head) g_font_head = g_font_body;

    if (file_exists(icon)) {
        ImFontConfig mcfg{};
        mcfg.MergeMode = true;
        mcfg.PixelSnapH = true;
        mcfg.GlyphMinAdvanceX = 15.f;
        g_font_icon = io.Fonts->AddFontFromFileTTF(icon.c_str(), 14.f, &mcfg, fa_range);
    }
    if (!g_font_icon) g_font_icon = g_font_body;

    /* sng: ImGui 1.93 + dx11 backend sets ImGuiBackendFlags_RendererHasTextures,
       which means the atlas builds lazily per-frame and manual Build() asserts.
       Removed the explicit Build() call; AddFontFromFileTTF registers the font,
       the first RenderDrawData pass materializes the atlas. */
}

void push_frame() {
    if (g_font_body) ImGui::PushFont(g_font_body);
}
void pop_frame() {
    if (g_font_body) ImGui::PopFont();
}

} // namespace theme

#include "add_mem.h"

ImFont* add_mem(ImGuiIO& io, void* data, int size, float px, const ImFontConfig& cfg)
{
    if (!data || size <= 0)
        return nullptr;
    ImFontConfig c = cfg;
    c.FontDataOwnedByAtlas = false;
    c.SizePixels = px;
    return io.Fonts->AddFontFromMemoryTTF(data, size, px, &c);
}

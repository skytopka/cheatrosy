#include "item_icon.h"
#include "item_icon_bytes.h"
#include "dx9-init/dx9_init.h"
#include <Windows.h>
#include <wincodec.h>
#include <cstring>
#include <vector>

#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")

struct item_tex {
    char name[40];
    char fam[24];
    IDirect3DTexture9* tex;
    int w, h;
};

static item_tex s_tex[256];
static int s_n;
static int s_done;

void* item_icon(const char* id, int* w, int* h)
{
    auto clear = [&]() {
        for (int i = 0; i < s_n; i++) {
            if (s_tex[i].tex)
                s_tex[i].tex->Release();
            s_tex[i].tex = nullptr;
        }
        s_n = 0;
        s_done = 0;
    };
    auto fam = [](const char* s, char* o) {
        char b[40];
        int n = 0;
        for (int i = 0; s[i] && n < 39; i++) {
            char c = s[i];
            if (c == '_' || c == '-')
                continue;
            if (c >= 'A' && c <= 'Z')
                c = (char)(c + 32);
            b[n++] = c;
        }
        int cut = n;
        int i = n - 1;
        while (i >= 0 && b[i] >= '0' && b[i] <= '9')
            i--;
        if (i >= 0 && i < n - 1 && (b[i] == 'm' || b[i] == 's'))
            cut = (b[i] == 'm' && i > 0 && b[i - 1] == 'l') ? i - 1 : i;
        if (cut <= 0)
            cut = n;
        if (cut > 23)
            cut = 23;
        std::memcpy(o, b, cut);
        o[cut] = 0;
    };
    if (!id)
        return clear(), nullptr;
    if (!s_done) {
        s_done = 1;
        IWICImagingFactory* fac = nullptr;
        CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        if (g_dx9 && CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&fac)) == S_OK) {
            for (int i = 0; i < k_item_png_n && s_n < 256; i++) {
                IWICStream* stream = nullptr;
                IWICBitmapDecoder* dec = nullptr;
                IWICBitmapFrameDecode* frame = nullptr;
                IWICFormatConverter* conv = nullptr;
                UINT tw = 0, th = 0;
                bool ok = fac->CreateStream(&stream) == S_OK
                    && stream->InitializeFromMemory((BYTE*)k_item_png[i].p, k_item_png[i].n) == S_OK
                    && fac->CreateDecoderFromStream(stream, nullptr, WICDecodeMetadataCacheOnLoad, &dec) == S_OK
                    && dec->GetFrame(0, &frame) == S_OK
                    && frame->GetSize(&tw, &th) == S_OK
                    && tw && th
                    && fac->CreateFormatConverter(&conv) == S_OK
                    && conv->Initialize(frame, GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0.f, WICBitmapPaletteTypeCustom) == S_OK;
                std::vector<unsigned char> px;
                if (ok) {
                    px.resize((size_t)tw * th * 4);
                    ok = conv->CopyPixels(nullptr, tw * 4, (UINT)px.size(), px.data()) == S_OK;
                }
                if (conv)
                    conv->Release();
                if (frame)
                    frame->Release();
                if (dec)
                    dec->Release();
                if (stream)
                    stream->Release();
                int x0 = (int)tw, y0 = (int)th, x1 = 0, y1 = 0;
                if (ok) {
                    for (UINT y = 0; y < th; y++) {
                        for (UINT x = 0; x < tw; x++) {
                            if (!px[((size_t)y * tw + x) * 4 + 3])
                                continue;
                            if ((int)x < x0)
                                x0 = (int)x;
                            if ((int)y < y0)
                                y0 = (int)y;
                            if ((int)x + 1 > x1)
                                x1 = (int)x + 1;
                            if ((int)y + 1 > y1)
                                y1 = (int)y + 1;
                        }
                    }
                }
                int cw = x1 - x0;
                int ch = y1 - y0;
                IDirect3DTexture9* tex = nullptr;
                if (!ok || cw <= 0 || ch <= 0 || g_dx9->CreateTexture((UINT)cw, (UINT)ch, 1, D3DUSAGE_DYNAMIC, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &tex, nullptr) != D3D_OK)
                    continue;
                D3DLOCKED_RECT lr{};
                if (tex->LockRect(0, &lr, nullptr, D3DLOCK_DISCARD) != D3D_OK) {
                    tex->Release();
                    continue;
                }
                for (int y = 0; y < ch; y++)
                    std::memcpy((unsigned char*)lr.pBits + (size_t)y * lr.Pitch, px.data() + ((size_t)(y0 + y) * tw + x0) * 4, (size_t)cw * 4);
                tex->UnlockRect(0);
                std::memcpy(s_tex[s_n].name, k_item_png[i].name, sizeof s_tex[s_n].name);
                s_tex[s_n].name[39] = 0;
                s_tex[s_n].fam[0] = 0;
                s_tex[s_n].tex = tex;
                s_tex[s_n].w = cw;
                s_tex[s_n].h = ch;
                s_n++;
            }
            fac->Release();
            for (int i = 0; i < s_n; i++) {
                char f[24];
                fam(s_tex[i].name, f);
                if (!f[0])
                    continue;
                int owner = -1;
                for (int j = 0; j < i; j++) {
                    if (s_tex[j].fam[0] && !std::strcmp(s_tex[j].fam, f))
                        owner = j;
                }
                int ln = (int)std::strlen(s_tex[i].name);
                bool base = ln >= 4 && !std::strcmp(s_tex[i].name + ln - 4, "_s_0");
                if (owner < 0 || base) {
                    if (owner >= 0)
                        s_tex[owner].fam[0] = 0;
                    std::memcpy(s_tex[i].fam, f, sizeof s_tex[i].fam);
                }
            }
        }
    }
    for (int i = 0; i < s_n; i++) {
        if (std::strcmp(s_tex[i].name, id))
            continue;
        if (w)
            *w = s_tex[i].w;
        if (h)
            *h = s_tex[i].h;
        return s_tex[i].tex;
    }
    char f[24];
    fam(id, f);
    if (f[0]) {
        for (int i = 0; i < s_n; i++) {
            if (!s_tex[i].fam[0] || std::strcmp(s_tex[i].fam, f))
                continue;
            if (w)
                *w = s_tex[i].w;
            if (h)
                *h = s_tex[i].h;
            return s_tex[i].tex;
        }
    }
    return nullptr;
}

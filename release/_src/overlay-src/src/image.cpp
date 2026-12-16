// Image → DX11 SRV loader via WIC. Used for the sidebar avatar.
// Minimal and defensive: any decode failure returns nullptr, caller falls back
// to the "NL" text glyph placeholder.
#include "image.hpp"
#include <windows.h>
#include <wincodec.h>
#include <vector>

#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")

ID3D11ShaderResourceView* load_image_srv(ID3D11Device* dev, const wchar_t* path) {
    if (!dev || !path) return nullptr;
    // COM init — tolerate already-initialized apartment.
    HRESULT co = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    bool owns_co = SUCCEEDED(co);

    IWICImagingFactory* wic = nullptr;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr,
                                CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic)))) {
        if (owns_co) CoUninitialize();
        return nullptr;
    }

    IWICBitmapDecoder* dec = nullptr;
    HRESULT hr = wic->CreateDecoderFromFilename(path, nullptr, GENERIC_READ,
                                                WICDecodeMetadataCacheOnDemand, &dec);
    if (FAILED(hr) || !dec) {
        wic->Release();
        if (owns_co) CoUninitialize();
        return nullptr;
    }

    IWICBitmapFrameDecode* fr = nullptr;
    if (FAILED(dec->GetFrame(0, &fr)) || !fr) {
        dec->Release(); wic->Release();
        if (owns_co) CoUninitialize();
        return nullptr;
    }

    IWICFormatConverter* cv = nullptr;
    wic->CreateFormatConverter(&cv);
    if (!cv) {
        fr->Release(); dec->Release(); wic->Release();
        if (owns_co) CoUninitialize();
        return nullptr;
    }

    // Standard RGBA, no palette, no dither — fine for small avatars.
    if (FAILED(cv->Initialize(fr, GUID_WICPixelFormat32bppRGBA,
                              WICBitmapDitherTypeNone, nullptr, 0,
                              WICBitmapPaletteTypeCustom))) {
        cv->Release(); fr->Release(); dec->Release(); wic->Release();
        if (owns_co) CoUninitialize();
        return nullptr;
    }

    UINT w = 0, h = 0;
    cv->GetSize(&w, &h);
    if (w == 0 || h == 0 || w > 4096 || h > 4096) {
        cv->Release(); fr->Release(); dec->Release(); wic->Release();
        if (owns_co) CoUninitialize();
        return nullptr;
    }

    UINT stride = w * 4;
    std::vector<unsigned char> pixels(stride * h);
    if (FAILED(cv->CopyPixels(nullptr, stride, (UINT)pixels.size(), pixels.data()))) {
        cv->Release(); fr->Release(); dec->Release(); wic->Release();
        if (owns_co) CoUninitialize();
        return nullptr;
    }

    D3D11_TEXTURE2D_DESC td{};
    td.Width              = w;
    td.Height             = h;
    td.MipLevels          = 1;
    td.ArraySize          = 1;
    td.Format             = DXGI_FORMAT_R8G8B8A8_UNORM;
    td.SampleDesc.Count   = 1;
    td.Usage              = D3D11_USAGE_DEFAULT;
    td.BindFlags          = D3D11_BIND_SHADER_RESOURCE;

    D3D11_SUBRESOURCE_DATA sd{};
    sd.pSysMem     = pixels.data();
    sd.SysMemPitch = stride;

    ID3D11Texture2D* tex = nullptr;
    dev->CreateTexture2D(&td, &sd, &tex);

    ID3D11ShaderResourceView* srv = nullptr;
    if (tex) {
        dev->CreateShaderResourceView(tex, nullptr, &srv);
        tex->Release();
    }

    cv->Release();
    fr->Release();
    dec->Release();
    wic->Release();
    if (owns_co) CoUninitialize();
    return srv;
}

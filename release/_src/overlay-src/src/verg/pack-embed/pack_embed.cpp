#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wincodec.h>
#include <compressapi.h>
#include <objidl.h>
#include <stdio.h>
#include <stdint.h>
#include <vector>
#include <string>

#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "cabinet.lib")

static bool pack_bytes(const void* src, size_t n, const wchar_t* out)
{
    COMPRESSOR_HANDLE h = nullptr;
    if (!CreateCompressor(COMPRESS_ALGORITHM_LZMS, nullptr, &h))
        return false;
    SIZE_T need = 0;
    Compress(h, src, n, nullptr, 0, &need);
    std::vector<unsigned char> comp(need ? need : 1);
    SIZE_T got = 0;
    bool ok = Compress(h, src, n, comp.data(), comp.size(), &got) != FALSE;
    CloseCompressor(h);
    if (!ok)
        return false;
    FILE* f = nullptr;
    if (_wfopen_s(&f, out, L"wb") != 0 || !f)
        return false;
    uint32_t raw = (uint32_t)n;
    uint32_t alg = COMPRESS_ALGORITHM_LZMS;
    fwrite(&raw, 4, 1, f);
    fwrite(&alg, 4, 1, f);
    fwrite(comp.data(), 1, got, f);
    fclose(f);
    wprintf(L"%s  %u -> %u\n", out, raw, (unsigned)(got + 8));
    return true;
}

static bool file_bytes(const wchar_t* path, std::vector<unsigned char>& out)
{
    FILE* f = nullptr;
    if (_wfopen_s(&f, path, L"rb") != 0 || !f)
        return false;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (n <= 0) {
        fclose(f);
        return false;
    }
    out.resize((size_t)n);
    bool ok = fread(out.data(), 1, out.size(), f) == out.size();
    fclose(f);
    return ok;
}

static bool png_scaled(const wchar_t* path, std::vector<unsigned char>& out, UINT cap)
{
    IWICImagingFactory* factory = nullptr;
    IWICBitmapDecoder* dec = nullptr;
    IWICBitmapFrameDecode* frame = nullptr;
    IWICBitmapScaler* scaler = nullptr;
    IWICFormatConverter* conv = nullptr;
    IWICBitmapEncoder* enc = nullptr;
    IWICBitmapFrameEncode* ef = nullptr;
    IWICStream* stream = nullptr;
    IStream* mem = nullptr;
    HGLOBAL glob = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory));
    if (SUCCEEDED(hr))
        hr = factory->CreateDecoderFromFilename(path, nullptr, GENERIC_READ, WICDecodeMetadataCacheOnLoad, &dec);
    if (SUCCEEDED(hr))
        hr = dec->GetFrame(0, &frame);
    UINT w = 0, h = 0;
    if (SUCCEEDED(hr))
        hr = frame->GetSize(&w, &h);
    UINT nw = w, nh = h;
    if (SUCCEEDED(hr) && (w > cap || h > cap)) {
        double s = (double)cap / (double)(w > h ? w : h);
        nw = (UINT)(w * s);
        nh = (UINT)(h * s);
        if (!nw) nw = 1;
        if (!nh) nh = 1;
        hr = factory->CreateBitmapScaler(&scaler);
        if (SUCCEEDED(hr))
            hr = scaler->Initialize(frame, nw, nh, WICBitmapInterpolationModeFant);
    }
    IWICBitmapSource* src = scaler ? (IWICBitmapSource*)scaler : (IWICBitmapSource*)frame;
    if (SUCCEEDED(hr))
        hr = factory->CreateFormatConverter(&conv);
    if (SUCCEEDED(hr))
        hr = conv->Initialize(src, GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0.f, WICBitmapPaletteTypeCustom);
    if (SUCCEEDED(hr))
        hr = CreateStreamOnHGlobal(nullptr, TRUE, &mem);
    if (SUCCEEDED(hr))
        hr = factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc);
    if (SUCCEEDED(hr))
        hr = enc->Initialize(mem, WICBitmapEncoderNoCache);
    if (SUCCEEDED(hr))
        hr = enc->CreateNewFrame(&ef, nullptr);
    if (SUCCEEDED(hr))
        hr = ef->Initialize(nullptr);
    if (SUCCEEDED(hr))
        hr = ef->SetSize(nw, nh);
    if (SUCCEEDED(hr)) {
        WICPixelFormatGUID fmt = GUID_WICPixelFormat32bppBGRA;
        hr = ef->SetPixelFormat(&fmt);
    }
    if (SUCCEEDED(hr))
        hr = ef->WriteSource(conv, nullptr);
    if (SUCCEEDED(hr))
        hr = ef->Commit();
    if (SUCCEEDED(hr))
        hr = enc->Commit();
    if (SUCCEEDED(hr))
        hr = GetHGlobalFromStream(mem, &glob);
    if (SUCCEEDED(hr) && glob) {
        SIZE_T n = GlobalSize(glob);
        void* p = GlobalLock(glob);
        if (p && n) {
            out.assign((unsigned char*)p, (unsigned char*)p + n);
            GlobalUnlock(glob);
        } else
            hr = E_FAIL;
    }
    if (ef) ef->Release();
    if (enc) enc->Release();
    if (stream) stream->Release();
    if (mem) mem->Release();
    if (conv) conv->Release();
    if (scaler) scaler->Release();
    if (frame) frame->Release();
    if (dec) dec->Release();
    if (factory) factory->Release();
    return SUCCEEDED(hr) && !out.empty();
}

static bool pack_file(const wchar_t* src, const wchar_t* dst, bool scale)
{
    std::vector<unsigned char> raw;
    if (scale) {
        if (!png_scaled(src, raw, 1024))
            return false;
    } else if (!file_bytes(src, raw))
        return false;
    return pack_bytes(raw.data(), raw.size(), dst);
}

int wmain()
{
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    CreateDirectoryW(L"..\\embed-pack", nullptr);
    struct item { const wchar_t* src; const wchar_t* dst; bool scale; } items[] = {
        { L"..\\..\\assets\\character\\preview.bin", L"..\\embed-pack\\preview.bin", false },
        { L"..\\..\\assets\\character\\body.png", L"..\\embed-pack\\body.png", true },
        { L"..\\..\\assets\\character\\coat.png", L"..\\embed-pack\\coat.png", true },
        { L"..\\..\\assets\\character\\hair.png", L"..\\embed-pack\\hair.png", true },
        { L"..\\..\\assets\\character\\face.png", L"..\\embed-pack\\face.png", true },
        { L"..\\..\\assets\\character\\shadow.png", L"..\\embed-pack\\shadow.png", true },
        { L"..\\..\\assets\\character\\eye.png", L"..\\embed-pack\\eye.png", true },
        { L"..\\..\\assets\\character\\glass.png", L"..\\embed-pack\\glass.png", true },
        { L"..\\..\\assets\\character\\axe.png", L"..\\embed-pack\\axe.png", true },
        { L"..\\..\\assets\\character\\blade.png", L"..\\embed-pack\\blade.png", true },
        { L"..\\..\\fonts\\verdanab.ttf", L"..\\embed-pack\\verdanab.ttf", false },
        { L"..\\..\\fonts\\fs-tahoma-8px.otf", L"..\\embed-pack\\fs-tahoma-8px.otf", false },
    };
    int bad = 0;
    for (auto& it : items)
        if (!pack_file(it.src, it.dst, it.scale)) {
            wprintf(L"fail %s\n", it.src);
            bad++;
        }
    CoUninitialize();
    return bad ? 1 : 0;
}

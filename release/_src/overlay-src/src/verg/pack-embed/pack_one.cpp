#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <compressapi.h>
#include <stdio.h>
#include <stdint.h>
#include <vector>
#pragma comment(lib, "cabinet.lib")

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

int wmain(int argc, wchar_t** argv)
{
    if (argc < 3) {
        wprintf(L"usage: pack_one <src> <dst>\n");
        return 1;
    }
    std::vector<unsigned char> raw;
    if (!file_bytes(argv[1], raw)) {
        wprintf(L"read fail %s\n", argv[1]);
        return 1;
    }
    COMPRESSOR_HANDLE h = nullptr;
    if (!CreateCompressor(COMPRESS_ALGORITHM_LZMS, nullptr, &h))
        return 1;
    SIZE_T need = 0;
    Compress(h, raw.data(), raw.size(), nullptr, 0, &need);
    std::vector<unsigned char> comp(need ? need : 1);
    SIZE_T got = 0;
    BOOL ok = Compress(h, raw.data(), raw.size(), comp.data(), comp.size(), &got);
    CloseCompressor(h);
    if (!ok)
        return 1;
    FILE* f = nullptr;
    if (_wfopen_s(&f, argv[2], L"wb") != 0 || !f)
        return 1;
    uint32_t sz = (uint32_t)raw.size();
    uint32_t alg = COMPRESS_ALGORITHM_LZMS;
    fwrite(&sz, 4, 1, f);
    fwrite(&alg, 4, 1, f);
    fwrite(comp.data(), 1, got, f);
    fclose(f);
    wprintf(L"%s  %u -> %u\n", argv[2], sz, (unsigned)(got + 8));
    return 0;
}

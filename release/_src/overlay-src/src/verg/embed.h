#pragma once
#include <windows.h>
#include <compressapi.h>
#include <cstdint>
#include <cstring>
#include <vector>

#define IDR_PREVIEW_BIN 101
#define IDR_TEX_BODY    102
#define IDR_TEX_COAT    103
#define IDR_TEX_HAIR    104
#define IDR_TEX_FACE    105
#define IDR_TEX_SHADOW  106
#define IDR_TEX_EYE     107
#define IDR_TEX_GLASS   108
#define IDR_TEX_AXE     109
#define IDR_TEX_BLADE   110
#define IDR_FONT_ESP    111
#define IDR_FONT_LOOT   112
#define IDR_FONT_UI     113
#define IDR_FONT_ICON   114
#define IDR_TEX_LOGO    115

inline bool embed_get(int id, const unsigned char*& p, unsigned& n)
{
    struct slot {
        std::vector<unsigned char> buf;
        bool ok = false;
    };
    static slot slots[16];
    int i = id - IDR_PREVIEW_BIN;
    if (i < 0 || i >= 16)
        return false;
    if (!slots[i].ok) {
        HRSRC r = FindResourceW(nullptr, MAKEINTRESOURCEW(id), RT_RCDATA);
        if (!r)
            return false;
        HGLOBAL g = LoadResource(nullptr, r);
        if (!g)
            return false;
        auto src = (const unsigned char*)LockResource(g);
        unsigned sz = SizeofResource(nullptr, r);
        if (!src || sz < 8)
            return false;
        std::uint32_t raw = 0;
        std::uint32_t alg = 0;
        std::memcpy(&raw, src, 4);
        std::memcpy(&alg, src + 4, 4);
        if (!raw)
            return false;
        DECOMPRESSOR_HANDLE h = nullptr;
        if (!CreateDecompressor(alg, nullptr, &h))
            return false;
        slots[i].buf.resize(raw);
        SIZE_T got = 0;
        BOOL ok = Decompress(h, src + 8, sz - 8, slots[i].buf.data(), raw, &got);
        CloseDecompressor(h);
        if (!ok || got != raw) {
            slots[i].buf.clear();
            return false;
        }
        slots[i].ok = true;
    }
    p = slots[i].buf.data();
    n = (unsigned)slots[i].buf.size();
    return n != 0;
}

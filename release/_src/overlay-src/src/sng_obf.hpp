#pragma once
#include <cstddef>
#include <cstdint>

#ifdef SNG_VMP
#include "VMProtectSDK.h"
#define SNG_VMP_MUT_BEGIN(name) VMProtectBeginMutation(name)
#define SNG_VMP_MUT_END()       VMProtectEnd()
#else
#define SNG_VMP_MUT_BEGIN(name) ((void)0)
#define SNG_VMP_MUT_END()       ((void)0)
#endif

namespace sng_obf {

template <std::size_t N, std::uint8_t Key>
struct XorStrA {
    char data[N];

    constexpr XorStrA(const char (&str)[N]) : data{} {
        for (std::size_t i = 0; i < N; ++i) {
            data[i] = static_cast<char>(static_cast<std::uint8_t>(str[i]) ^ static_cast<std::uint8_t>(Key + i * 131u));
        }
    }

    const char* decrypt(char (&out)[N]) const {
        for (std::size_t i = 0; i < N; ++i) {
            volatile std::uint8_t enc = static_cast<std::uint8_t>(data[i]);
            out[i] = static_cast<char>(enc ^ static_cast<std::uint8_t>(Key + i * 131u));
        }
        out[N - 1] = '\0';
        return out;
    }
};

template <std::size_t N, std::uint16_t Key>
struct XorStrW {
    wchar_t data[N];

    constexpr XorStrW(const wchar_t (&str)[N]) : data{} {
        for (std::size_t i = 0; i < N; ++i) {
            data[i] = static_cast<wchar_t>(static_cast<std::uint16_t>(str[i]) ^ static_cast<std::uint16_t>(Key + i * 257u));
        }
    }

    const wchar_t* decrypt(wchar_t (&out)[N]) const {
        for (std::size_t i = 0; i < N; ++i) {
            volatile std::uint16_t enc = static_cast<std::uint16_t>(data[i]);
            out[i] = static_cast<wchar_t>(enc ^ static_cast<std::uint16_t>(Key + i * 257u));
        }
        out[N - 1] = L'\0';
        return out;
    }
};

} // namespace sng_obf

#define SNG_OBF(lit) \
    ([]() -> const char* { \
        constexpr std::uint8_t k = static_cast<std::uint8_t>((__LINE__ * 73u + 0x5Au) & 0xFFu); \
        static constexpr ::sng_obf::XorStrA<sizeof(lit), k> enc(lit); \
        thread_local char buf[sizeof(lit)]; \
        return enc.decrypt(buf); \
    }())

#define SNG_OBFW(lit) \
    ([]() -> const wchar_t* { \
        constexpr std::uint16_t k = static_cast<std::uint16_t>((__LINE__ * 193u + 0xA55Au) & 0xFFFFu); \
        static constexpr ::sng_obf::XorStrW<sizeof(lit) / sizeof(wchar_t), k> enc(lit); \
        thread_local wchar_t buf[sizeof(lit) / sizeof(wchar_t)]; \
        return enc.decrypt(buf); \
    }())

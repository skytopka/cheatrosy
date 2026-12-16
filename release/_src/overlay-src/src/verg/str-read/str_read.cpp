#include "str_read.h"
#include "offsets-load/offsets_load.h"
#include "driver-read/driver_read.h"
#include <Windows.h>

int str_read(std::uintptr_t s, char* out, int cap)
{
    if (cap < 1)
        return 0;
    out[0] = 0;
    if (s < 0x10000)
        return 0;
    int len = 0;
    if (!driver_read(s + off::str_len, &len, 4) || len <= 0)
        return 0;
    if (len > 63)
        len = 63;
    wchar_t w[64]{};
    if (!driver_read(s + off::str_chars, w, (std::size_t)len * 2))
        return 0;
    int n = WideCharToMultiByte(CP_UTF8, 0, w, len, out, cap - 1, nullptr, nullptr);
    if (n < 0)
        n = 0;
    out[n] = 0;
    return n;
}

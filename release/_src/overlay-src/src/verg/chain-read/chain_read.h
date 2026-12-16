#pragma once
#include <cstdint>

bool chain_read(const std::uintptr_t* base, int n, const std::uintptr_t* offs, int len, int size, unsigned char* out);

#pragma once
#include <cstdint>

int dict_scan(std::uintptr_t dict, int* keys, std::uintptr_t* vals, int cap, int* cut = nullptr);

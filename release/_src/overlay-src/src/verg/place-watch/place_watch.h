#pragma once
#include <atomic>
#include <cstdint>

extern std::atomic<int> g_place_gen;

int place_watch(std::uintptr_t battle);

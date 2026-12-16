#pragma once
#include <cstddef>
#include <cstdint>

bool driver_write(std::uintptr_t addr, const void* src, std::size_t n);

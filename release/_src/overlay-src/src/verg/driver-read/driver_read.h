#pragma once
#include <cstddef>
#include <cstdint>

bool driver_read(std::uintptr_t addr, void* dst, std::size_t n);
bool driver_read_ms(std::uintptr_t addr, void* dst, std::size_t n, unsigned wait_ms);

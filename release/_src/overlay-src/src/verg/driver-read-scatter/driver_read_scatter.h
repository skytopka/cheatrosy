#pragma once
#include <cstddef>
#include <cstdint>

struct drv_span {
    std::uint64_t address;
    std::uint32_t size;
    std::uint32_t offset;
};

bool driver_read_scatter(const drv_span* sp, std::size_t n, void* out, std::size_t out_size, bool hi = false);

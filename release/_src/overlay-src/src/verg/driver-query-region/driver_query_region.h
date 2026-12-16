#pragma once
#include <cstdint>

/* Phase 2 op 12: fill an RR_REGION-compatible buffer:
   { uint64 base; uint64 size; uint32 state; uint32 protect; uint32 type; } */
bool driver_query_region(std::uint64_t addr, void* out);

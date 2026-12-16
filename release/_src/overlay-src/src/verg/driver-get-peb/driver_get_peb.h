#pragma once
#include <cstdint>

/* sng: added op 11 — fetch target PEB. Modeled after driver_get_base. */
std::uintptr_t driver_get_peb();

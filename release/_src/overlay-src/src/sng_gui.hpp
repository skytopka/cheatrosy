#pragma once
#include <cstdint>

namespace sng_gui {
void draw();
bool is_attached();
void set_status(const char* s);
void set_attached(bool v, std::uintptr_t base, unsigned long pid, int chars);
}

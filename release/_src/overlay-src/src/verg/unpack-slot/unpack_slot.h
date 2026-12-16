#pragma once
#include <cstdint>

bool unpack_slot(std::uintptr_t ga, int raw, int& index, int& payload, int* dur = nullptr);

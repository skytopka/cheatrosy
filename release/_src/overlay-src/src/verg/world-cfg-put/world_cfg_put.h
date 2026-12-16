#pragma once
#include "world-cfg/world_cfg.h"
#include <atomic>

void world_cfg_put(const world_cfg& c);
extern std::atomic<unsigned> g_wcfg_seq;
extern world_cfg g_wcfg_pub;

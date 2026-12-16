#pragma once
#include <vector>

extern "C" {
    #include "rrtool/rr_game.h"
}

namespace esp {

void draw(const RR_CAMERA& cam, const std::vector<RR_PLAYER>& players);
void draw_bushes(const RR_CAMERA& cam);
void draw_vehicles(const RR_CAMERA& cam, const std::vector<RR_PLAYER>& players);
void draw_death_bags(const RR_CAMERA& cam, const std::vector<RR_PLAYER>& players);
void draw_vehicle_bags(const RR_CAMERA& cam, const std::vector<RR_PLAYER>& players);
void draw_dead_bodies(const RR_CAMERA& cam, const std::vector<RR_PLAYER>& players);
void draw_radar(const RR_CAMERA& cam, const std::vector<RR_PLAYER>& players);
void draw_edge_indicators(const RR_CAMERA& cam, const std::vector<RR_PLAYER>& players);
void draw_crosshair();
void draw_welcome();
void draw_watermark();
void draw_revoke_banner();

}

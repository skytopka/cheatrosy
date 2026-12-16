#pragma once

struct esp_frame;
struct esp_state;

int esp_reader(esp_state& s, esp_frame& fr);

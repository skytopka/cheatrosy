#pragma once

struct ImFont;

struct EspOpt {
	bool on;
	unsigned col;
};

EspOpt* esp_opts();
void preview_set_px(ImFont* font);
void preview_box(int kind);
void preview_init();
void preview_lost();
void preview_shutdown();
void preview_show();

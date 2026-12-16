#include "radar_draw.h"
#include "esp-cache/esp_cache.h"
#include "flag-read/flag_read.h"
#include "gui/state/state.h"
#include <imgui/imgui.h>
#include <cmath>
#include <cstdio>

void radar_draw(const esp_cam_sample* cam, const esp_frame* fr)
{
	ImDrawList* dl = ImGui::GetBackgroundDrawList();
	ImVec2 s = ImGui::GetIO().DisplaySize;
	float sz = 300.f;
	float pad = 16.f;
	static bool drag = false;
	static float grab_x = 0.f;
	static float grab_y = 0.f;
	if (g_radar_x < 0.f) {
		g_radar_x = s.x - pad - sz;
		g_radar_y = pad;
	}
	ImVec2 mouse = ImGui::GetIO().MousePos;
	bool down = ImGui::IsMouseDown(ImGuiMouseButton_Left);
	bool hit = mouse.x >= g_radar_x && mouse.y >= g_radar_y && mouse.x <= g_radar_x + sz && mouse.y <= g_radar_y + sz;
	if (menu_on && down && (drag || hit)) {
		if (!drag) {
			grab_x = mouse.x - g_radar_x;
			grab_y = mouse.y - g_radar_y;
			drag = true;
		}
		g_radar_x = mouse.x - grab_x;
		g_radar_y = mouse.y - grab_y;
	} else
		drag = false;
	float x0 = g_radar_x;
	float y0 = g_radar_y;
	float x1 = x0 + sz;
	float y1 = y0 + sz;
	ImU32 edge = IM_COL32(44, 44, 44, 180);
	ImU32 black = IM_COL32(0, 0, 0, 255);
	dl->AddRectFilled(ImVec2(x0 + 1.f, y0 + 1.f), ImVec2(x1, y1), IM_COL32(0, 0, 0, 160));
	dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1 + 1.f, y0 + 1.f), edge);
	dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x0 + 1.f, y1 + 1.f), edge);
	dl->AddRectFilled(ImVec2(x1, y0), ImVec2(x1 + 1.f, y1 + 1.f), edge);
	dl->AddRectFilled(ImVec2(x1 + 1.f, y0), ImVec2(x1 + 2.f, y1 + 1.f), black);
	dl->AddRectFilled(ImVec2(x0, y1), ImVec2(x1 + 1.f, y1 + 1.f), edge);
	dl->AddRectFilled(ImVec2(x0, y1 + 1.f), ImVec2(x1 + 2.f, y1 + 2.f), black);
	float fx = 0.f;
	float fz = 1.f;
	float cam_x = 0.f;
	float cam_z = 0.f;
	bool basis = false;
	if (cam) {
		fx = cam->fwd[0];
		fz = cam->fwd[2];
		float fl2 = fx * fx + fz * fz;
		if (fl2 < 0.04f) {
			if (cam->fwd[1] >= 0.f) {
				fx = -cam->up[0];
				fz = -cam->up[2];
			} else {
				fx = cam->up[0];
				fz = cam->up[2];
			}
			fl2 = fx * fx + fz * fz;
		}
		float fl = sqrtf(fl2);
		if (fl > 0.001f) {
			fx /= fl;
			fz /= fl;
			basis = true;
			cam_x = cam->cam[0];
			cam_z = cam->cam[2];
		}
	}
	if (!basis)
		return;
	float right_x = fz;
	float right_z = -fx;
	float fwd_x = fx;
	float fwd_z = fz;
	float range = (float)g_scr_radar_range.load();
	if (range < 20.f)
		range = 20.f;
	if (range > 500.f)
		range = 500.f;
	float h = sz * 0.5f - 8.f;
	float mx = (x0 + x1) * 0.5f;
	float my = (y0 + y1) * 0.5f;
	float ppm = h / range;
	ImU32 white = IM_COL32(255, 255, 255, 230);
	dl->PushClipRect(ImVec2(x0 + 2.f, y0 + 2.f), ImVec2(x1 - 1.f, y1 - 1.f), true);
	auto axis = [&](float dx, float dy) {
		float len = sqrtf(dx * dx + dy * dy);
		if (len < 0.001f)
			return;
		dx /= len;
		dy /= len;
		float tx = 1.e9f;
		float ty = 1.e9f;
		if (dx > 0.001f || dx < -0.001f)
			tx = h / fabsf(dx);
		if (dy > 0.001f || dy < -0.001f)
			ty = h / fabsf(dy);
		float reach = tx < ty ? tx : ty;
		dl->AddLine(ImVec2(mx - dx * reach, my - dy * reach), ImVec2(mx + dx * reach, my + dy * reach), white, 1.f);
		float tick = 3.5f;
		for (float m = 100.f; m * ppm < reach - 2.f; m += 100.f) {
			float p = m * ppm;
			float px = -dy * tick;
			float py = dx * tick;
			dl->AddLine(ImVec2(mx + dx * p - px, my + dy * p - py), ImVec2(mx + dx * p + px, my + dy * p + py), white, 1.f);
			dl->AddLine(ImVec2(mx - dx * p - px, my - dy * p - py), ImVec2(mx - dx * p + px, my - dy * p + py), white, 1.f);
		}
	};
	axis(right_z, -fwd_z);
	axis(right_x, -fwd_x);
	ImFont* font = ImGui::GetFont();
	auto paint = [&](float x, float y, const char* text, float fsz, ImU32 tc = IM_COL32(255, 255, 255, 230)) {
		ImU32 b = IM_COL32(0, 0, 0, 255);
		dl->AddText(font, fsz, ImVec2(x + 1.f, y), b, text);
		dl->AddText(font, fsz, ImVec2(x - 1.f, y), b, text);
		dl->AddText(font, fsz, ImVec2(x, y + 1.f), b, text);
		dl->AddText(font, fsz, ImVec2(x, y - 1.f), b, text);
		dl->AddText(font, fsz, ImVec2(x, y), tc, text);
	};
	if (fr) {
		unsigned who = g_scr_radar_who.load();
		unsigned mask = g_scr_radar_mask.load();
		for (int i = 0; i < fr->n; i++) {
			const esp_ent& e = fr->e[i];
			if (e.flags & fl_vehicle)
				continue;
			bool manual_fr = esp_friend_has(e.id, e.name);
			if (!manual_fr) {
				if (g_esp_friend.load() && e.mate && g_esp_friend_mode.load() == 0)
					continue;
				int bit = e.role == 1 ? 1 : e.role == 2 ? 2 : 4;
				if ((who & (unsigned)bit) == 0)
					continue;
			}
			if (e.fx != e.fx || e.fz != e.fz)
				continue;
			float dx = e.fx - cam_x;
			float dz = e.fz - cam_z;
			float sx = mx + (dx * right_x + dz * right_z) * ppm;
			float sy = my - (dx * fwd_x + dz * fwd_z) * ppm;
			if (sx < x0 + 4.f || sx > x1 - 4.f || sy < y0 + 4.f || sy > y1 - 4.f)
				continue;
			ImU32 dc = manual_fr ? IM_COL32(72, 235, 110, 255) : white;
			if (mask & 1u)
				dl->AddCircleFilled(ImVec2(sx, sy), 2.5f, dc, 8);
			float tx = sx + 5.f;
			float ty = sy - 5.f;
			if ((mask & 8u) && e.name[0]) {
				paint(tx, ty, e.name, 12.f, dc);
				ty += 12.f;
			}
			if (mask & 2u) {
				const char* role = e.role == 1 ? "Cop" : e.role == 2 ? "Robber" : "Citizen";
				paint(tx, ty, role, 12.f, dc);
				ty += 12.f;
			}
			if ((mask & 16u) && e.item[0]) {
				paint(tx, ty, e.item, 12.f, dc);
				ty += 12.f;
			}
			if (mask & 4u) {
				float ddx = e.fx - cam->cam[0];
				float ddy = e.fy - cam->cam[1];
				float ddz = e.fz - cam->cam[2];
				int dist = (int)(sqrtf(ddx * ddx + ddy * ddy + ddz * ddz) + 0.5f);
				char txt[16];
				std::snprintf(txt, sizeof txt, "%dm", dist);
				paint(tx, ty, txt, 12.f, dc);
			}
		}
	}
	dl->AddLine(ImVec2(mx, my), ImVec2(mx, my - h), IM_COL32(90, 220, 90, 255), 1.f);
	dl->AddCircleFilled(ImVec2(mx, my), 3.f, IM_COL32(90, 220, 90, 255), 12);
	dl->PopClipRect();
	if (font) {
		float fsz = 14.f;
		auto names = [&](float dx, float dy, const char* pos, const char* neg) {
			float len = sqrtf(dx * dx + dy * dy);
			if (len < 0.001f)
				return;
			dx /= len;
			dy /= len;
			auto mark = [&](float sdx, float sdy, const char* text) {
				ImVec2 ts = font->CalcTextSizeA(fsz, FLT_MAX, 0.f, text);
				float tx = 1.e9f;
				float ty = 1.e9f;
				if (sdx > 0.001f)
					tx = (x1 + 2.f + 4.f + ts.x * 0.5f - mx) / sdx;
				else if (sdx < -0.001f)
					tx = (x0 - 4.f - ts.x * 0.5f - mx) / sdx;
				if (sdy > 0.001f)
					ty = (y1 + 2.f + 4.f + ts.y * 0.5f - my) / sdy;
				else if (sdy < -0.001f)
					ty = (y0 - 4.f - ts.y * 0.5f - my) / sdy;
				float t = tx < ty ? tx : ty;
				float sx = mx + sdx * t;
				float sy = my + sdy * t;
				paint(floorf(sx - ts.x * 0.5f), floorf(sy - ts.y * 0.5f), text, fsz);
			};
			mark(dx, dy, pos);
			mark(-dx, -dy, neg);
		};
		names(right_z, -fwd_z, "N", "S");
		names(right_x, -fwd_x, "E", "W");
	}
}

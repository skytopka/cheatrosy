#include "arrow_draw.h"
#include "esp-cache/esp_cache.h"
#include "esp-project/esp_project.h"
#include <imgui/imgui.h>
#include <cmath>
#include <cstdio>

void arrow_draw(const esp_cam_sample& cam, const esp_frame& fr)
{
	int sw = g_esp_w.load();
	int sh = g_esp_h.load();
	if (sw <= 0 || sh <= 0 || !fr.n)
		return;
	float fx = cam.fwd[0];
	float fz = cam.fwd[2];
	float fl2 = fx * fx + fz * fz;
	if (fl2 < 0.04f) {
		if (cam.fwd[1] >= 0.f) {
			fx = -cam.up[0];
			fz = -cam.up[2];
		} else {
			fx = cam.up[0];
			fz = cam.up[2];
		}
		fl2 = fx * fx + fz * fz;
	}
	float fl = sqrtf(fl2);
	if (fl < 0.001f)
		return;
	fx /= fl;
	fz /= fl;
	float right_x = fz;
	float right_z = -fx;
	ImDrawList* dl = ImGui::GetBackgroundDrawList();
	float cx = sw * 0.5f;
	float cy = sh * 0.5f;
	float rad = (float)g_scr_arrow_dist.load();
	if (rad < 20.f)
		rad = 20.f;
	if (rad > 500.f)
		rad = 500.f;
	if (g_aim_fov.load())
		rad += (float)g_aim_fov_r.load();
	float lim = cx < cy ? cx : cy;
	lim -= 36.f;
	if (lim < 16.f)
		lim = 16.f;
	if (rad > lim)
		rad = lim;
	if (rad < 16.f)
		rad = 16.f;
	ImFont* font = ImGui::GetFont();
	unsigned colb = g_scr_arrow_col.load();
	ImU32 fill = IM_COL32(colb & 255, (colb >> 8) & 255, (colb >> 16) & 255, (colb >> 24) & 255);
	ImU32 white = IM_COL32(255, 255, 255, 255);
	ImU32 black = IM_COL32(0, 0, 0, 255);
	unsigned who = g_scr_arrow_who.load();
	unsigned mask = g_scr_arrow_mask.load();
	if (!mask)
		return;
	auto paint = [&](float x, float y, const char* text, float fsz, ImU32 tc = IM_COL32(255, 255, 255, 255)) {
		dl->AddText(font, fsz, ImVec2(x + 1.f, y), black, text);
		dl->AddText(font, fsz, ImVec2(x - 1.f, y), black, text);
		dl->AddText(font, fsz, ImVec2(x, y + 1.f), black, text);
		dl->AddText(font, fsz, ImVec2(x, y - 1.f), black, text);
		dl->AddText(font, fsz, ImVec2(x, y), tc, text);
	};
	for (int i = 0; i < fr.n; i++) {
		const esp_ent& e = fr.e[i];
		if (e.fx != e.fx || e.fy != e.fy || e.fz != e.fz)
			continue;
		bool manual_fr = esp_friend_has(e.id, e.name);
		if (!manual_fr) {
			int bit = e.role == 1 ? 1 : e.role == 2 ? 2 : 4;
			if ((who & (unsigned)bit) == 0)
				continue;
			if (g_esp_friend.load() && e.mate && g_esp_friend_mode.load() == 0)
				continue;
		}
		float pdx = e.fx - cam.cam[0];
		float pdy = e.fy - cam.cam[1];
		float pdz = e.fz - cam.cam[2];
		float pd = sqrtf(pdx * pdx + pdy * pdy + pdz * pdz);
		int near_m = g_scr_world_a.load();
		int far_m = g_scr_world_b.load();
		if (near_m < 0)
			near_m = 0;
		if (far_m > 500)
			far_m = 500;
		if (near_m > far_m) {
			int s = near_m;
			near_m = far_m;
			far_m = s;
		}
		if (pd < (float)near_m || pd > (float)far_m)
			continue;
		float px = e.fx - cam.cam[0];
		float py = e.fy + 1.1f - cam.cam[1];
		float pz = e.fz - cam.cam[2];
		float vz = px * cam.fwd[0] + py * cam.fwd[1] + pz * cam.fwd[2];
		float spx = 0.f;
		float spy = 0.f;
		if (vz > 0.001f && esp_project(cam, sw, sh, e.fx, e.fy + 1.1f, e.fz, spx, spy)) {
			if (spx >= 0.f && spy >= 0.f && spx <= (float)sw && spy <= (float)sh)
				continue;
		}
		float dx = e.fx - cam.cam[0];
		float dz = e.fz - cam.cam[2];
		float rx = cam.right[0];
		float rz = cam.right[2];
		float rl = sqrtf(rx * rx + rz * rz);
		if (rl > 0.2f) {
			rx /= rl;
			rz /= rl;
		} else {
			rx = right_x;
			rz = right_z;
		}
		float side = dx * rx + dz * rz;
		float ahead = dx * fx + dz * fz;
		float dirx = side;
		float diry = -ahead;
		if (dirx * dirx + diry * diry <= 0.0001f)
			continue;
		float ang = atan2f(diry, dirx);
		float c = cosf(ang);
		float sn = sinf(ang);
		float ax = floorf(cx + c * rad);
		float ay = floorf(cy + sn * rad);
		auto rp = [&](float ox, float oy) {
			return ImVec2(ax + ox * c - oy * sn, ay + ox * sn + oy * c);
		};
		ImU32 afill = manual_fr ? IM_COL32(72, 235, 110, 255) : fill;
		ImU32 atext = manual_fr ? IM_COL32(72, 235, 110, 255) : white;
		if (mask & 1u) {
			float th = 9.f;
			ImVec2 p0 = rp(th, 0.f);
			ImVec2 p1 = rp(-th * 0.5f, th * 0.866f);
			ImVec2 p2 = rp(-th * 0.5f, -th * 0.866f);
			dl->AddTriangleFilled(p0, p1, p2, afill);
			dl->AddTriangle(p0, p1, p2, black, 1.f);
		}
		if ((mask & 8u) && e.name[0]) {
			ImVec2 ts = font->CalcTextSizeA(12.f, FLT_MAX, 0.f, e.name);
			paint(ax - ts.x * 0.5f, ay - 16.f - ts.y, e.name, 12.f, atext);
		}
		float below = ay + 12.f;
		if (mask & 2u) {
			const char* role = e.role == 1 ? "Cop" : e.role == 2 ? "Robber" : "Citizen";
			ImVec2 ts = font->CalcTextSizeA(12.f, FLT_MAX, 0.f, role);
			paint(ax - ts.x * 0.5f, below, role, 12.f, atext);
			below += ts.y + 1.f;
		}
		if ((mask & 16u) && e.item[0]) {
			ImVec2 ts = font->CalcTextSizeA(12.f, FLT_MAX, 0.f, e.item);
			paint(ax - ts.x * 0.5f, below, e.item, 12.f, atext);
			below += ts.y + 1.f;
		}
		if (mask & 4u) {
			char txt[16];
			std::snprintf(txt, sizeof txt, "%dm", (int)(pd + 0.5f));
			ImVec2 ts = font->CalcTextSizeA(12.f, FLT_MAX, 0.f, txt);
			paint(ax - ts.x * 0.5f, below, txt, 12.f, atext);
		}
	}
}

#include "gui/lazy/lazy.h"
#include "gui/state/state.h"
#include "gui/widgets/tween/tween.h"
#include "font/load-font/load_font.h"
#include "dx9-init/dx9_init.h"
#include "embed.h"
#include "imgui_internal.h"
#include <wincodec.h>
#include <cmath>
#include <vector>

static const ImU32 lazy_edge = IM_COL32(87, 97, 107, 56);
static const ImU32 lazy_icon_off = IM_COL32(87, 97, 107, 255);
static const ImU32 lazy_panel_bg = IM_COL32(3, 3, 4, 255);
static const ImU32 lazy_slot_bg = IM_COL32(10, 11, 14, 255);

static IDirect3DTexture9* s_logo_tex = nullptr;
static int s_logo_w = 0;
static int s_logo_h = 0;
static bool s_logo_tried = false;

void lazy_logo_reset()
{
	if (s_logo_tex) {
		s_logo_tex->Release();
		s_logo_tex = nullptr;
	}
	s_logo_w = 0;
	s_logo_h = 0;
	s_logo_tried = false;
}

static IDirect3DTexture9* get_logo_tex()
{
	if (s_logo_tex)
		return s_logo_tex;
	if (s_logo_tried || !g_dx9)
		return nullptr;
	s_logo_tried = true;
	const unsigned char* bytes = nullptr;
	unsigned len = 0;
	if (!embed_get(IDR_TEX_LOGO, bytes, len) || !bytes || !len)
		return nullptr;
	HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
	bool co = hr == S_OK;
	IWICImagingFactory* fac = nullptr;
	IWICStream* stream = nullptr;
	IWICBitmapDecoder* dec = nullptr;
	IWICBitmapFrameDecode* frame = nullptr;
	IWICFormatConverter* conv = nullptr;
	UINT w = 0, h = 0;
	if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&fac)))
		&& SUCCEEDED(fac->CreateStream(&stream))
		&& SUCCEEDED(stream->InitializeFromMemory(const_cast<unsigned char*>(bytes), len))
		&& SUCCEEDED(fac->CreateDecoderFromStream(stream, nullptr, WICDecodeMetadataCacheOnLoad, &dec))
		&& SUCCEEDED(dec->GetFrame(0, &frame))
		&& SUCCEEDED(frame->GetSize(&w, &h)) && w && h
		&& SUCCEEDED(fac->CreateFormatConverter(&conv))
		&& SUCCEEDED(conv->Initialize(frame, GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0.f, WICBitmapPaletteTypeCustom)))
	{
		std::vector<unsigned char> px((size_t)w * h * 4);
		if (SUCCEEDED(conv->CopyPixels(nullptr, w * 4, (UINT)px.size(), px.data()))) {
			IDirect3DTexture9* tex = nullptr;
			if (g_dx9->CreateTexture(w, h, 1, D3DUSAGE_DYNAMIC, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &tex, nullptr) == D3D_OK) {
				D3DLOCKED_RECT lr{};
				if (tex->LockRect(0, &lr, nullptr, D3DLOCK_DISCARD) == D3D_OK) {
					for (UINT y = 0; y < h; y++)
						std::memcpy((unsigned char*)lr.pBits + (size_t)y * lr.Pitch, px.data() + (size_t)y * w * 4, (size_t)w * 4);
					tex->UnlockRect(0);
					s_logo_tex = tex;
					s_logo_w = (int)w;
					s_logo_h = (int)h;
				} else {
					tex->Release();
				}
			}
		}
	}
	if (conv) conv->Release();
	if (frame) frame->Release();
	if (dec) dec->Release();
	if (stream) stream->Release();
	if (fac) fac->Release();
	if (co) CoUninitialize();
	return s_logo_tex;
}

void* lazy_logo_tex(int* out_w, int* out_h)
{
	IDirect3DTexture9* t = get_logo_tex();
	if (out_w) *out_w = s_logo_w;
	if (out_h) *out_h = s_logo_h;
	return (void*)t;
}

void lazy_icon(ImDrawList* draw, int kind, ImVec2 c, float s, ImU32 col)
{
	if (g_font_icons) {
		ImWchar cp = 0;
		switch (kind) {
		case LI_CROSSHAIR: cp = 0xE902; break;
		case LI_TARGET:    cp = 0xE900; break;
		case LI_EYE:       cp = 0xE903; break;
		case LI_WORLD:     cp = 0xE904; break;
		case LI_GRID:      cp = 0xE905; break;
		case LI_MONITOR:   cp = 0xE901; break;
		case LI_FOLDER:    cp = 0xE906; break;
		case LI_GEAR:      cp = 0xE907; break;
		case LI_KEYBOARD:  cp = 0xE90C; break;
		case LI_SEARCH:    cp = 0xE908; break;
		case LI_CHEVRON:   cp = 0xE90B; break;
		case LI_CHECK:     cp = 0xE90A; break;
		case LI_USER:      cp = 0xE909; break;
		}
		if (cp) {
			ImFontBaked* baked = g_font_icons->GetFontBaked(64.f);
			const ImFontGlyph* gl = baked ? baked->FindGlyphNoFallback(cp) : nullptr;
			if (gl && gl->Visible) {
				float gw = gl->X1 - gl->X0;
				float gh = gl->Y1 - gl->Y0;
				float max_d = gw > gh ? gw : gh;
				if (max_d > 0.1f) {
					float want = s * 1.95f;
					if (kind == LI_CHECK) want = s * 1.5f;
					else if (kind == LI_CHEVRON) want = s * 1.4f;
					float scale = want / max_d;
					float w = gw * scale;
					float h = gh * scale;
					ImVec2 p0(IM_ROUND(c.x - w * 0.5f), IM_ROUND(c.y - h * 0.5f));
					ImVec2 p1(p0.x + w, p0.y + h);
					draw->PushTexture(g_font_icons->OwnerAtlas->TexRef);
					draw->PrimReserve(6, 4);
					draw->PrimRectUV(p0, p1, ImVec2(gl->U0, gl->V0), ImVec2(gl->U1, gl->V1), col);
					draw->PopTexture();
					return;
				}
			}
		}
	}
	float t = s * 0.13f;
	if (t < 1.2f) t = 1.2f;
	auto pt = [&](float x, float y) { return ImVec2(c.x + x * s, c.y + y * s); };
	auto seg = [&](float x0, float y0, float x1, float y1) {
		draw->AddLine(pt(x0, y0), pt(x1, y1), col, t);
	};
	switch (kind) {
	case LI_CROSSHAIR:
		draw->AddCircle(c, s * 0.68f, col, 0, t);
		seg(-1.f, 0.f, -0.42f, 0.f); seg(0.42f, 0.f, 1.f, 0.f);
		seg(0.f, -1.f, 0.f, -0.42f); seg(0.f, 0.42f, 0.f, 1.f);
		draw->AddCircleFilled(c, t * 0.85f, col);
		break;
	case LI_TARGET:
		draw->AddCircle(c, s * 0.72f, col, 0, t);
		draw->AddCircle(c, s * 0.36f, col, 0, t);
		draw->AddCircleFilled(c, t * 0.85f, col);
		break;
	case LI_EYE:
		draw->AddBezierCubic(pt(-0.95f, 0.f), pt(-0.42f, -0.62f), pt(0.42f, -0.62f), pt(0.95f, 0.f), col, t);
		draw->AddBezierCubic(pt(-0.95f, 0.f), pt(-0.42f, 0.62f), pt(0.42f, 0.62f), pt(0.95f, 0.f), col, t);
		draw->AddCircleFilled(c, s * 0.26f, col);
		break;
	case LI_WORLD:
		draw->AddCircle(c, s * 0.72f, col, 0, t);
		draw->AddBezierCubic(pt(0.f, -0.72f), pt(0.5f, -0.5f), pt(0.5f, 0.5f), pt(0.f, 0.72f), col, t);
		draw->AddBezierCubic(pt(0.f, -0.72f), pt(-0.5f, -0.5f), pt(-0.5f, 0.5f), pt(0.f, 0.72f), col, t);
		seg(-0.72f, 0.f, 0.72f, 0.f);
		break;
	case LI_GRID:
		for (int gx = 0; gx < 2; gx++)
			for (int gy = 0; gy < 2; gy++) {
				ImVec2 a = pt(-0.85f + gx * 0.95f, -0.85f + gy * 0.95f);
				draw->AddRect(a, ImVec2(a.x + s * 0.62f, a.y + s * 0.62f), col, s * 0.14f, 0, t);
			}
		break;
	case LI_MONITOR:
		draw->AddRect(pt(-0.9f, -0.72f), pt(0.9f, 0.48f), col, s * 0.18f, 0, t);
		seg(0.f, 0.48f, 0.f, 0.82f);
		seg(-0.42f, 0.82f, 0.42f, 0.82f);
		break;
	case LI_FOLDER:
		draw->AddRect(pt(-0.85f, -0.42f), pt(0.85f, 0.72f), col, s * 0.16f, 0, t);
		seg(-0.85f, -0.12f, -0.28f, -0.12f);
		seg(-0.28f, -0.42f, -0.28f, -0.12f);
		break;
	case LI_GEAR:
		draw->AddCircle(c, s * 0.68f, col, 0, t);
		draw->AddCircle(c, s * 0.28f, col, 0, t);
		for (int i = 0; i < 8; i++) {
			float a0 = (float)i * 0.785398f;
			draw->AddLine(pt(std::cos(a0) * 0.72f, std::sin(a0) * 0.72f), pt(std::cos(a0) * 1.02f, std::sin(a0) * 1.02f), col, t);
		}
		break;
	case LI_KEYBOARD:
		draw->AddRect(pt(-0.95f, -0.62f), pt(0.95f, 0.62f), col, s * 0.18f, 0, t);
		for (int i = 0; i < 3; i++)
			seg(-0.55f + i * 0.55f, -0.22f, -0.55f + i * 0.55f, -0.22f);
		seg(-0.5f, 0.3f, 0.5f, 0.3f);
		break;
	case LI_SEARCH:
		draw->AddCircle(pt(-0.14f, -0.14f), s * 0.56f, col, 0, t);
		seg(0.32f, 0.32f, 0.88f, 0.88f);
		break;
	case LI_CHEVRON:
		draw->AddLine(pt(-0.52f, -0.22f), pt(0.f, 0.3f), col, t);
		draw->AddLine(pt(0.f, 0.3f), pt(0.52f, -0.22f), col, t);
		break;
	case LI_CHECK:
		draw->AddLine(pt(-0.55f, 0.02f), pt(-0.16f, 0.42f), col, t * 1.15f);
		draw->AddLine(pt(-0.16f, 0.42f), pt(0.58f, -0.4f), col, t * 1.15f);
		break;
	case LI_USER:
		draw->AddCircle(pt(0.f, -0.32f), s * 0.34f, col, 0, t);
		draw->AddBezierCubic(pt(-0.72f, 0.85f), pt(-0.55f, 0.18f), pt(0.55f, 0.18f), pt(0.72f, 0.85f), col, t);
		break;
	}
}

static constexpr float k_frame_r = 14.f;

void lazy_frame(ImDrawList* draw, ImVec2 pos, ImVec2 size)
{
	draw->Flags |= ImDrawListFlags_AntiAliasedLines | ImDrawListFlags_AntiAliasedLinesUseTex | ImDrawListFlags_AntiAliasedFill;
	draw->AddRectFilled(pos, ImVec2(pos.x + size.x, pos.y + size.y), IM_COL32(2, 2, 3, 255), k_frame_r);
	draw->AddRect(pos, ImVec2(pos.x + size.x, pos.y + size.y), lazy_edge, k_frame_r - 0.5f);
}

int lazy_rail(ImDrawList* draw, ImVec2 pos, float w, float h, int active)
{
	static const int glyphs[5] = { LI_CROSSHAIR, LI_EYE, LI_WORLD, LI_KEYBOARD, LI_GEAR };
	draw->AddRectFilled(ImVec2(pos.x + 1.f, pos.y + 1.f), ImVec2(pos.x + w, pos.y + h - 1.f), lazy_panel_bg, k_frame_r - 1.f, ImDrawFlags_RoundCornersLeft);
	draw->AddLine(ImVec2(pos.x + w, pos.y + 1.f), ImVec2(pos.x + w, pos.y + h - 1.f), lazy_edge);

	IDirect3DTexture9* logo = get_logo_tex();
	if (logo && s_logo_w > 0 && s_logo_h > 0) {
		float lw = w - 10.f;
		float lh = lw * ((float)s_logo_h / (float)s_logo_w);
		ImVec2 la(IM_ROUND(pos.x + (w - lw) * 0.5f), IM_ROUND(pos.y + 26.f - lh * 0.5f));
		draw->AddImage((ImTextureID)logo, la, ImVec2(la.x + lw, la.y + lh));
	} else {
		ImFont* gf = g_font_geist ? g_font_geist : ImGui::GetFont();
		ImVec2 ts = gf->CalcTextSizeA(15.f, FLT_MAX, 0.f, "sng");
		draw->AddText(gf, 15.f, ImVec2(IM_ROUND(pos.x + (w - ts.x) * 0.5f), IM_ROUND(pos.y + 18.f)), ui_accent, "sng");
	}

	static float bar_y = 0.f;
	static bool bar_init = false;
	float target_y = pos.y + 80.f + (float)active * 39.f;
	if (!bar_init) {
		bar_y = target_y;
		bar_init = true;
	} else {
		bar_y = tween(bar_y, target_y, 18.f);
	}
	draw->AddRectFilled(ImVec2(pos.x, bar_y + 7.f), ImVec2(pos.x + 3.f, bar_y + 27.f), ui_accent, 2.f);

	float y = pos.y + 80.f;
	for (int i = 0; i < 5; i++) {
		ImVec2 a(pos.x + 8.f, y);
		ImVec2 b(pos.x + w - 8.f, y + 34.f);
		ImGui::SetCursorScreenPos(a);
		char id[8];
		ImFormatString(id, 8, "##rail%d", i);
		if (ImGui::InvisibleButton(id, ImVec2(b.x - a.x, b.y - a.y)))
			active = i;
		bool hot = ImGui::IsItemHovered();
		if (hot)
			ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
		ImU32 col = i == active ? ui_accent : hot ? IM_COL32(191, 195, 199, 255) : lazy_icon_off;
		lazy_icon(draw, glyphs[i], ImVec2(IM_ROUND((a.x + b.x) * 0.5f), IM_ROUND(y + 17.f)), 7.5f, col);
		y += 39.f;
	}
	return active;
}

int lazy_list(ImDrawList* draw, ImVec2 p, float w, float h, const char* const* items, const int* icons, int n, int sel)
{
	draw->AddRectFilled(ImVec2(p.x + 1.f, p.y + 1.f), ImVec2(p.x + w, p.y + h - 1.f), lazy_panel_bg);
	ImVec2 sp(p.x + 10.f, p.y + 12.f);
	ImVec2 sq(p.x + w - 10.f, sp.y + 32.f);
	draw->AddRectFilled(sp, sq, IM_COL32(10, 11, 14, 255), 9.f);
	draw->AddRect(sp, sq, lazy_edge, 8.5f);
	lazy_icon(draw, LI_SEARCH, ImVec2(sp.x + 16.f, sp.y + 16.f), 5.8f, IM_COL32(87, 97, 107, 255));
	static char query[64] = {};
	ImFont* gf = g_font_geist ? g_font_geist : ImGui::GetFont();
	ImGui::SetCursorScreenPos(ImVec2(sp.x + 30.f, sp.y + 3.f));
	ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.f, 0.f, 0.f, 0.f));
	ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.85f, 0.87f, 0.90f, 1.f));
	ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.f, 5.f));
	ImGui::PushItemWidth(sq.x - sp.x - 36.f);
	ImGui::InputText("##search", query, sizeof query);
	ImGui::PopItemWidth();
	ImGui::PopStyleVar();
	ImGui::PopStyleColor(2);
	if (!query[0]) {
		ImVec2 ts = gf->CalcTextSizeA(12.f, FLT_MAX, 0.f, "Search...");
		draw->AddText(gf, 12.f, ImVec2(IM_ROUND(sp.x + 30.f), IM_ROUND(sp.y + (32.f - ts.y) * 0.5f)), IM_COL32(87, 97, 107, 255), "Search...");
	}
	draw->AddText(gf, 12.f, ImVec2(IM_ROUND(p.x + 11.f), IM_ROUND(sq.y + 16.f)), IM_COL32(123, 129, 161, 255), "Options");
	float y = sq.y + 34.f;
	static float sel_slide = 0.f;
	static bool sel_init = false;
	float target_slide = (float)sel * 38.f;
	if (!sel_init) {
		sel_slide = target_slide;
		sel_init = true;
	} else {
		sel_slide = tween(sel_slide, target_slide, 18.f);
	}
	if (!query[0] && sel >= 0 && sel < n) {
		ImVec2 sa(p.x + 8.f, y + sel_slide);
		ImVec2 sb(p.x + w - 8.f, sa.y + 34.f);
		draw->AddRectFilled(sa, sb, lazy_slot_bg, 9.f);
	}
	for (int i = 0; i < n; i++) {
		if (query[0]) {
			bool hit = false;
			for (const char* s = items[i]; *s; s++) {
				const char* q = query;
				const char* t = s;
				while (*q && *t && (*q == *t || (*q | 32) == (*t | 32))) {
					q++;
					t++;
				}
				if (!*q) {
					hit = true;
					break;
				}
			}
			if (!hit)
				continue;
		}
		ImVec2 a(p.x + 8.f, y);
		ImVec2 b(p.x + w - 8.f, y + 34.f);
		ImGui::SetCursorScreenPos(a);
		char id[12];
		ImFormatString(id, 12, "##opt%d", i);
		if (ImGui::InvisibleButton(id, ImVec2(b.x - a.x, b.y - a.y)))
			sel = i;
		bool hot = ImGui::IsItemHovered();
		if (hot)
			ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
		bool on = sel == i;
		if (query[0] && on)
			draw->AddRectFilled(a, b, lazy_slot_bg, 9.f);
		else if (!on && hot)
			draw->AddRectFilled(a, b, IM_COL32(255, 255, 255, 6), 9.f);
		ImU32 col = on ? IM_COL32(255, 255, 255, 255) : hot ? IM_COL32(163, 168, 174, 255) : IM_COL32(87, 97, 107, 255);
		ImU32 ic = on ? ui_accent : hot ? IM_COL32(163, 168, 174, 255) : IM_COL32(87, 97, 107, 255);
		float cy = y + 17.f;
		if (icons)
			lazy_icon(draw, icons[i], ImVec2(IM_ROUND(a.x + 17.f), IM_ROUND(cy)), 6.5f, ic);
		ImVec2 ts = gf->CalcTextSizeA(13.f, FLT_MAX, 0.f, items[i]);
		draw->AddText(gf, 13.f, ImVec2(IM_ROUND(a.x + (icons ? 33.f : 12.f)), IM_ROUND(a.y + (34.f - ts.y) * 0.5f)), col, items[i]);
		y += 38.f;
	}
	return sel;
}

void lazy_profile(ImDrawList* draw, ImVec2 p, float w, float h, const char* nick)
{
	(void)nick;
	draw->AddRectFilled(p, ImVec2(p.x + w, p.y + h), lazy_slot_bg, 9.f);
	float cy = p.y + h * 0.5f;
	ImVec2 cc(IM_ROUND(p.x + 23.f), IM_ROUND(cy));
	draw->AddCircleFilled(cc, 13.f, IM_COL32(20, 21, 26, 255));
	draw->AddCircle(cc, 13.f, lazy_edge);
	IDirect3DTexture9* logo = get_logo_tex();
	if (logo && s_logo_w > 0 && s_logo_h > 0) {
		float lw = 20.f;
		float lh = lw * ((float)s_logo_h / (float)s_logo_w);
		draw->AddImage((ImTextureID)logo, ImVec2(cc.x - lw * 0.5f, cc.y - lh * 0.5f), ImVec2(cc.x + lw * 0.5f, cc.y + lh * 0.5f));
	} else {
		lazy_icon(draw, LI_USER, cc, 6.8f, ui_accent);
	}
	ImFont* gf = g_font_geist ? g_font_geist : ImGui::GetFont();
	draw->AddText(gf, 13.f, ImVec2(IM_ROUND(p.x + 43.f), IM_ROUND(cy - 13.f)), IM_COL32(255, 255, 255, 255), "sng");
	const float inf_sz = 16.f;
	const char* inf_str = "\xE2\x88\x9E";
	const float inf_w = gf ? gf->CalcTextSizeA(inf_sz, FLT_MAX, 0.f, inf_str).x : 12.f;
	draw->AddText(gf, inf_sz, ImVec2(IM_ROUND(p.x + 43.f), IM_ROUND(cy - 1.5f)), IM_COL32(170, 176, 205, 255), inf_str);
	draw->AddText(gf, 11.f, ImVec2(IM_ROUND(p.x + 43.f + inf_w + 1.f), IM_ROUND(cy + 1.5f)), IM_COL32(123, 129, 161, 255), " days left");
	lazy_icon(draw, LI_USER, ImVec2(IM_ROUND(p.x + w - 16.f), IM_ROUND(cy)), 6.2f, IM_COL32(87, 97, 107, 255));
}

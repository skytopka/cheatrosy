#include "gui/preview.h"
#include "dx9-init/dx9_init.h"
#include "esp-cache/esp_cache.h"
#include "font/load-font/load_font.h"
#include "flag-draw/flag_draw.h"
#include "flag-read/flag_read.h"
#include "load-flag-font/load_flag_font.h"
#include "item-icon/item_icon.h"
#include "imgui.h"
#include "embed.h"

extern "C" {
	void* sng_preview_char_srv(int* w_out, int* h_out);
	int weapon_lookup(const char* raw_id, const char** name_out, const char** kind_out, int* tier_out);
}
#include <d3d9.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <DirectXMath.h>
#include <wincodec.h>
#include <windows.h>
#include "overlay.hpp"
#include <cstdio>
#include <cstring>
#include <wchar.h>
#include <cstdint>
#include <vector>
#include <cmath>

using namespace DirectX;

struct Mesh
{
	IDirect3DVertexBuffer9* vb;
	IDirect3DIndexBuffer9* ib;
	UINT n;
	UINT vc;
	int mat;
};

static int g_box_kind = 0;
static IDirect3DTexture9* g_color = nullptr;
static IDirect3DSurface9* g_rt = nullptr;
static IDirect3DSurface9* g_depth = nullptr;
static IDirect3DTexture9* g_tex[9] = {};
static std::vector<Mesh> g_meshes;
static std::vector<XMFLOAT3> g_pts;
static XMFLOAT3 g_min;
static XMFLOAT3 g_max;
static int g_tw = 0;
static int g_th = 0;
static bool g_ok = false;

struct ChamCB
{
	float view[16];
	float camera[3];
	float time;
	float base_color[4];
	float fresnel_color[4];
	float visible_color[4];
	float occluded_color[4];
	float occluded_fresnel[4];
	int mode;
	float fresnel_power;
	int occlusion_enabled;
	int occluded_mode;
	float outline_color[4];
	float outline_fade;
	int outline_style;
	int outline_enabled;
	float glow_strength;
};
static_assert(sizeof(ChamCB) % 16 == 0, "cham cb");
static ImFont* g_px = nullptr;
static EspOpt g_opt[5] = {
	{ true, IM_COL32(255, 255, 255, 255) },
	{ true, IM_COL32(255, 255, 255, 255) },
	{ true, IM_COL32(255, 255, 255, 255) },
	{ true, IM_COL32(255, 255, 255, 255) },
	{ true, IM_COL32(255, 255, 255, 255) },
};

EspOpt* esp_opts()
{
	return g_opt;
}

void preview_set_px(ImFont* font)
{
	g_px = font;
}
static float g_yaw = 0.f;
static float g_pitch = 0.15f;

struct CB
{
	XMFLOAT4X4 wvp;
	XMFLOAT4 color;
};

static void orbit(float dx, float dy)
{
	g_yaw += dx * 0.01f;
	g_pitch += dy * 0.01f;
	if (g_pitch > 1.15f) g_pitch = 1.15f;
	if (g_pitch < -1.15f) g_pitch = -1.15f;
}

static IDirect3DTexture9* load_png(const unsigned char* bytes, unsigned len)
{
	if (!g_dx9 || !bytes || !len)
		return nullptr;
	HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
	bool co = hr == S_OK;
	if (FAILED(hr) && hr != RPC_E_CHANGED_MODE && hr != S_FALSE)
		return nullptr;
	IWICImagingFactory* factory = nullptr;
	IWICStream* stream = nullptr;
	IWICBitmapDecoder* decoder = nullptr;
	IWICBitmapFrameDecode* frame = nullptr;
	IWICFormatConverter* conv = nullptr;
	unsigned char* pixels = nullptr;
	IDirect3DTexture9* sys = nullptr;
	IDirect3DTexture9* gpu = nullptr;
	hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory));
	if (SUCCEEDED(hr))
		hr = factory->CreateStream(&stream);
	if (SUCCEEDED(hr))
		hr = stream->InitializeFromMemory(const_cast<unsigned char*>(bytes), len);
	if (SUCCEEDED(hr))
		hr = factory->CreateDecoderFromStream(stream, nullptr, WICDecodeMetadataCacheOnLoad, &decoder);
	if (SUCCEEDED(hr))
		hr = decoder->GetFrame(0, &frame);
	if (SUCCEEDED(hr))
		hr = factory->CreateFormatConverter(&conv);
	if (SUCCEEDED(hr))
		hr = conv->Initialize(frame, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0.f, WICBitmapPaletteTypeCustom);
	UINT w = 0, h = 0;
	if (SUCCEEDED(hr))
		hr = conv->GetSize(&w, &h);
	if (SUCCEEDED(hr) && w && h)
	{
		UINT stride = w * 4;
		UINT size = stride * h;
		pixels = new unsigned char[size];
		hr = conv->CopyPixels(nullptr, stride, size, pixels);
		if (SUCCEEDED(hr))
			hr = g_dx9->CreateTexture(w, h, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_SYSTEMMEM, &sys, nullptr);
		if (SUCCEEDED(hr))
		{
			D3DLOCKED_RECT lr{};
			hr = sys->LockRect(0, &lr, nullptr, 0);
			if (SUCCEEDED(hr))
			{
				for (UINT y = 0; y < h; y++)
				{
					unsigned char* dst = (unsigned char*)lr.pBits + y * lr.Pitch;
					unsigned char* src = pixels + y * stride;
					for (UINT x = 0; x < w; x++)
					{
						dst[0] = src[2];
						dst[1] = src[1];
						dst[2] = src[0];
						dst[3] = src[3];
						dst += 4;
						src += 4;
					}
				}
				sys->UnlockRect(0);
			}
		}
		if (SUCCEEDED(hr))
			hr = g_dx9->CreateTexture(w, h, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &gpu, nullptr);
		if (SUCCEEDED(hr))
			hr = g_dx9->UpdateTexture(sys, gpu);
	}
	if (sys) sys->Release();
	if (FAILED(hr) && gpu) { gpu->Release(); gpu = nullptr; }
	delete[] pixels;
	if (conv) conv->Release();
	if (frame) frame->Release();
	if (decoder) decoder->Release();
	if (stream) stream->Release();
	if (factory) factory->Release();
	if (co) CoUninitialize();
	return gpu;
}

static bool load_mesh()
{
	const unsigned char* file = nullptr;
	unsigned file_n = 0;
	if (!embed_get(IDR_PREVIEW_BIN, file, file_n))
		return false;
	size_t at = 0;
	auto take = [&](void* dst, size_t n) {
		if (at + n > file_n)
			return false;
		memcpy(dst, file + at, n);
		at += n;
		return true;
	};
	char magic[4];
	uint32_t count = 0;
	if (!take(magic, 4) || !take(&count, 4) || magic[0] != 'A')
		return false;
	float b[6];
	if (!take(b, sizeof b))
		return false;
	g_min = XMFLOAT3(b[0], b[1], b[2]);
	g_max = XMFLOAT3(b[3], b[4], b[5]);
	for (uint32_t m = 0; m < count; m++)
	{
		uint32_t vc = 0, ic = 0, mat = 0;
		if (!take(&vc, 4) || !take(&ic, 4) || !take(&mat, 4))
			break;
		std::vector<unsigned char> verts(vc * 32);
		std::vector<unsigned char> inds(ic * 4);
		if (!take(verts.data(), verts.size()) || !take(inds.data(), inds.size()))
			break;
		Mesh mesh{};
		mesh.n = ic;
		mesh.vc = vc;
		mesh.mat = (int)mat;
		if (!g_dx9 || g_dx9->CreateVertexBuffer((UINT)verts.size(), D3DUSAGE_WRITEONLY, D3DFVF_XYZ | D3DFVF_NORMAL | D3DFVF_TEX1, D3DPOOL_DEFAULT, &mesh.vb, nullptr) != D3D_OK)
			break;
		void* dst = nullptr;
		if (mesh.vb->Lock(0, 0, &dst, 0) != D3D_OK) { mesh.vb->Release(); break; }
		memcpy(dst, verts.data(), verts.size());
		mesh.vb->Unlock();
		if (g_dx9->CreateIndexBuffer((UINT)inds.size(), D3DUSAGE_WRITEONLY, D3DFMT_INDEX32, D3DPOOL_DEFAULT, &mesh.ib, nullptr) != D3D_OK)
		{
			mesh.vb->Release();
			break;
		}
		if (mesh.ib->Lock(0, 0, &dst, 0) != D3D_OK) { mesh.ib->Release(); mesh.vb->Release(); break; }
		memcpy(dst, inds.data(), inds.size());
		mesh.ib->Unlock();
		g_meshes.push_back(mesh);
		for (uint32_t v = 0; v < vc; v++)
		{
			float* p = (float*)(verts.data() + v * 32);
			g_pts.push_back(XMFLOAT3(p[0], p[1], p[2]));
		}
	}
	const int tex_id[9] = {
		IDR_TEX_BODY, IDR_TEX_COAT, IDR_TEX_HAIR, IDR_TEX_FACE,
		IDR_TEX_SHADOW, IDR_TEX_EYE, IDR_TEX_GLASS, IDR_TEX_AXE, IDR_TEX_BLADE
	};
	for (int i = 0; i < 9; i++)
	{
		const unsigned char* png = nullptr;
		unsigned png_n = 0;
		if (!embed_get(tex_id[i], png, png_n))
			continue;
		g_tex[i] = load_png(png, png_n);
	}
	return !g_meshes.empty();
}

static void release_target()
{
	if (g_rt) { g_rt->Release(); g_rt = nullptr; }
	if (g_depth) { g_depth->Release(); g_depth = nullptr; }
	if (g_color) { g_color->Release(); g_color = nullptr; }
	g_tw = 0;
	g_th = 0;
}

static bool ensure_target(int w, int h)
{
	if (w == g_tw && h == g_th && g_color && g_rt && g_depth)
		return true;
	release_target();
	if (!g_dx9)
		return false;
	if (g_dx9->CreateTexture((UINT)w, (UINT)h, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &g_color, nullptr) != D3D_OK)
		return false;
	if (g_color->GetSurfaceLevel(0, &g_rt) != D3D_OK)
		return false;
	if (g_dx9->CreateDepthStencilSurface((UINT)w, (UINT)h, D3DFMT_D24S8, D3DMULTISAMPLE_NONE, 0, TRUE, &g_depth, nullptr) != D3D_OK &&
		g_dx9->CreateDepthStencilSurface((UINT)w, (UINT)h, D3DFMT_D16, D3DMULTISAMPLE_NONE, 0, TRUE, &g_depth, nullptr) != D3D_OK)
		return false;
	g_tw = w;
	g_th = h;
	return true;
}

static int g_dw = 0;
static int g_dh = 0;
static bool g_dx11_mode = false;
static int g_dx11_l = 0, g_dx11_t = 0, g_dx11_r = 0, g_dx11_b = 0;

static XMMATRIX fit_view(XMMATRIX base, int rw, int rh);

static XMMATRIX cam_wvp(int rw, int rh, XMVECTOR* eye_out = nullptr)
{
	XMVECTOR mn = XMLoadFloat3(&g_min);
	XMVECTOR mxv = XMLoadFloat3(&g_max);
	XMVECTOR ext = (mxv - mn) * 0.5f;
	XMVECTOR center = (mxv + mn) * 0.5f;
	float radius = XMVectorGetX(XMVector3Length(ext));
	if (radius < 0.001f) radius = 1.f;
	float aspect = (float)rw / (float)rh;
	float fov = XMConvertToRadians(26.f);
	float half_v = tanf(fov * 0.5f);
	float half_h = half_v * aspect;
	float dist = radius / half_v;
	float dist_h = radius / half_h;
	if (dist_h > dist) dist = dist_h;
	dist *= 0.821f;
	float sp = XMScalarSin(g_pitch);
	float cp = XMScalarCos(g_pitch);
	float sy = XMScalarSin(g_yaw);
	float cy = XMScalarCos(g_yaw);
	XMVECTOR eye = center + XMVectorSet(sy * cp * dist, sp * dist, cy * cp * dist, 0.f);
	if (eye_out)
		*eye_out = eye;
	XMMATRIX view = XMMatrixLookAtRH(eye, center, XMVectorSet(0.f, 1.f, 0.f, 0.f));
	XMMATRIX proj = XMMatrixPerspectiveFovRH(fov, aspect, dist * 0.01f, dist + radius * 8.f);
	XMMATRIX base = view * XMMatrixTranslation(-radius * 0.10f, 0.f, 0.f) * proj;
	return fit_view(base, rw, rh);
}

static bool preview_bounds(int img_w, int img_h, int* l, int* t, int* r, int* b)
{
	if (g_dx11_mode) {
		*l = g_dx11_l;
		*t = g_dx11_t;
		*r = g_dx11_r;
		*b = g_dx11_b;
		return true;
	}
	if (!g_ok || g_pts.empty() || g_tw < 1 || img_w < 1 || img_h < 1)
		return false;
	XMMATRIX wvp = cam_wvp(g_tw, g_th);
	float minx = 1e9f, miny = 1e9f, maxx = -1e9f, maxy = -1e9f;
	int n = 0;
	for (const XMFLOAT3& p : g_pts)
	{
		XMVECTOR c = XMVector4Transform(XMVectorSet(p.x, p.y, p.z, 1.f), wvp);
		float w = XMVectorGetW(c);
		if (w < 0.001f) continue;
		float nx = XMVectorGetX(c) / w;
		float ny = XMVectorGetY(c) / w;
		float px = (nx * 0.5f + 0.5f) * (float)g_tw;
		float py = (0.5f - ny * 0.5f) * (float)g_th;
		if (px < minx) minx = px;
		if (py < miny) miny = py;
		if (px > maxx) maxx = px;
		if (py > maxy) maxy = py;
		n++;
	}
	if (!n) return false;
	float sx = (float)img_w / (float)g_tw;
	float sy = (float)img_h / (float)g_th;
	*l = (int)floorf(minx * sx);
	*t = (int)floorf(miny * sy);
	*r = (int)ceilf(maxx * sx) - 1;
	*b = (int)ceilf(maxy * sy) - 1;
	if (*r < *l) *r = *l;
	if (*b < *t) *b = *t;
	return true;
}

static void* preview_tex_dx11(int w, int h)
{
	struct Mesh11 {
		ID3D11Buffer* vb;
		ID3D11Buffer* ib;
		UINT n;
		int mat;
	};
	struct CB11 {
		XMFLOAT4X4 wvp;
		XMFLOAT4 tint;
		float has_tex;
		float alpha_cut;
		float mul2x;
		float pad;
	};
	static bool s_init = false;
	static bool s_ok = false;
	static std::vector<Mesh11> s_meshes;
	static ID3D11ShaderResourceView* s_tex[9] = {};
	static ID3D11VertexShader* s_vs = nullptr;
	static ID3D11PixelShader* s_ps = nullptr;
	static ID3D11InputLayout* s_il = nullptr;
	static ID3D11Buffer* s_cb = nullptr;
	static ID3D11SamplerState* s_samp = nullptr;
	static ID3D11RasterizerState* s_rs = nullptr;
	static ID3D11DepthStencilState* s_dss_on = nullptr;
	static ID3D11DepthStencilState* s_dss_off = nullptr;
	static ID3D11BlendState* s_bs = nullptr;
	static ID3D11Texture2D* s_rt_tex = nullptr;
	static ID3D11RenderTargetView* s_rtv = nullptr;
	static ID3D11ShaderResourceView* s_srv = nullptr;
	static ID3D11Texture2D* s_ds_tex = nullptr;
	static ID3D11DepthStencilView* s_dsv = nullptr;
	static int s_tw = 0, s_th = 0;

	ID3D11Device* dev = overlay::g_ov.dev;
	ID3D11DeviceContext* ctx = overlay::g_ov.ctx;
	if (!dev || !ctx || w < 1 || h < 1)
		return nullptr;

	if (!s_init) {
		s_init = true;
		static const char* kVS = R"(
cbuffer CB : register(b0) { row_major float4x4 wvp; float4 tint; float has_tex; float alpha_cut; float mul2x; float pad; };
struct VSIn { float3 pos : POSITION; float3 nrm : NORMAL; float2 uv : TEXCOORD0; };
struct PSIn { float4 pos : SV_POSITION; float2 uv : TEXCOORD0; };
PSIn main(VSIn i) {
    PSIn o;
    o.pos = mul(float4(i.pos, 1.0f), wvp);
    o.uv = i.uv;
    return o;
})";
		static const char* kPS = R"(
cbuffer CB : register(b0) { row_major float4x4 wvp; float4 tint; float has_tex; float alpha_cut; float mul2x; float pad; };
Texture2D tex0 : register(t0);
SamplerState samp0 : register(s0);
float4 main(float4 pos : SV_POSITION, float2 uv : TEXCOORD0) : SV_Target {
    float4 c = has_tex > 0.5f ? tex0.Sample(samp0, uv) : float4(1.0f, 1.0f, 1.0f, 1.0f);
    if (alpha_cut > 0.5f && c.a < 0.2f) discard;
    if (has_tex > 0.5f) {
        c.rgb *= tint.rgb * (mul2x > 0.5f ? 2.0f : 1.0f);
        c.a *= tint.a;
    } else {
        c = tint;
    }
    return c;
})";
		ID3DBlob* vsb = nullptr;
		ID3DBlob* psb = nullptr;
		if (SUCCEEDED(D3DCompile(kVS, std::strlen(kVS), nullptr, nullptr, nullptr, "main", "vs_4_0", 0, 0, &vsb, nullptr)) &&
			SUCCEEDED(D3DCompile(kPS, std::strlen(kPS), nullptr, nullptr, nullptr, "main", "ps_4_0", 0, 0, &psb, nullptr))) {
			dev->CreateVertexShader(vsb->GetBufferPointer(), vsb->GetBufferSize(), nullptr, &s_vs);
			dev->CreatePixelShader(psb->GetBufferPointer(), psb->GetBufferSize(), nullptr, &s_ps);
			D3D11_INPUT_ELEMENT_DESC ied[3] = {
				{ "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0,  D3D11_INPUT_PER_VERTEX_DATA, 0 },
				{ "NORMAL",   0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0 },
				{ "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,    0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0 }
			};
			dev->CreateInputLayout(ied, 3, vsb->GetBufferPointer(), vsb->GetBufferSize(), &s_il);
		}
		if (vsb) vsb->Release();
		if (psb) psb->Release();

		D3D11_BUFFER_DESC cbd{};
		cbd.ByteWidth = sizeof(CB11);
		cbd.Usage = D3D11_USAGE_DYNAMIC;
		cbd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
		cbd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
		dev->CreateBuffer(&cbd, nullptr, &s_cb);

		D3D11_SAMPLER_DESC sd{};
		sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
		sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
		sd.ComparisonFunc = D3D11_COMPARISON_NEVER;
		sd.MaxLOD = D3D11_FLOAT32_MAX;
		dev->CreateSamplerState(&sd, &s_samp);

		D3D11_RASTERIZER_DESC rd{};
		rd.FillMode = D3D11_FILL_SOLID;
		rd.CullMode = D3D11_CULL_NONE;
		rd.DepthClipEnable = TRUE;
		dev->CreateRasterizerState(&rd, &s_rs);

		D3D11_DEPTH_STENCIL_DESC dsd{};
		dsd.DepthEnable = TRUE;
		dsd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
		dsd.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
		dev->CreateDepthStencilState(&dsd, &s_dss_on);
		dsd.DepthEnable = FALSE;
		dsd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
		dev->CreateDepthStencilState(&dsd, &s_dss_off);

		D3D11_BLEND_DESC bd{};
		bd.RenderTarget[0].BlendEnable = FALSE;
		bd.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
		dev->CreateBlendState(&bd, &s_bs);

		const unsigned char* file = nullptr;
		unsigned file_n = 0;
		if (s_vs && s_ps && s_il && s_cb && embed_get(IDR_PREVIEW_BIN, file, file_n)) {
			size_t at = 0;
			auto take = [&](void* dst, size_t n) {
				if (at + n > file_n) return false;
				std::memcpy(dst, file + at, n);
				at += n;
				return true;
			};
			char magic[4];
			uint32_t count = 0;
			float b[6];
			if (take(magic, 4) && take(&count, 4) && magic[0] == 'A' && take(b, sizeof b)) {
				g_min = XMFLOAT3(b[0], b[1], b[2]);
				g_max = XMFLOAT3(b[3], b[4], b[5]);
				g_pts.clear();
				for (uint32_t m = 0; m < count; m++) {
					uint32_t vc = 0, ic = 0, mat = 0;
					if (!take(&vc, 4) || !take(&ic, 4) || !take(&mat, 4)) break;
					std::vector<unsigned char> verts(vc * 32);
					std::vector<unsigned char> inds(ic * 4);
					if (!take(verts.data(), verts.size()) || !take(inds.data(), inds.size())) break;
					D3D11_BUFFER_DESC vbd{ (UINT)verts.size(), D3D11_USAGE_IMMUTABLE, D3D11_BIND_VERTEX_BUFFER, 0, 0, 0 };
					D3D11_SUBRESOURCE_DATA vsd{ verts.data(), 0, 0 };
					D3D11_BUFFER_DESC ibd{ (UINT)inds.size(), D3D11_USAGE_IMMUTABLE, D3D11_BIND_INDEX_BUFFER, 0, 0, 0 };
					D3D11_SUBRESOURCE_DATA isd{ inds.data(), 0, 0 };
					Mesh11 mh{};
					mh.n = ic;
					mh.mat = (int)mat;
					if (SUCCEEDED(dev->CreateBuffer(&vbd, &vsd, &mh.vb)) &&
						SUCCEEDED(dev->CreateBuffer(&ibd, &isd, &mh.ib))) {
						s_meshes.push_back(mh);
						for (uint32_t v = 0; v < vc; v++) {
							float* p = (float*)(verts.data() + v * 32);
							g_pts.push_back(XMFLOAT3(p[0], p[1], p[2]));
						}
					} else {
						if (mh.vb) mh.vb->Release();
						if (mh.ib) mh.ib->Release();
					}
				}
			}
		}

		const int tex_id[9] = {
			IDR_TEX_BODY, IDR_TEX_COAT, IDR_TEX_HAIR, IDR_TEX_FACE,
			IDR_TEX_SHADOW, IDR_TEX_EYE, IDR_TEX_GLASS, IDR_TEX_AXE, IDR_TEX_BLADE
		};
		HRESULT hrc = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
		bool co = (hrc == S_OK);
		IWICImagingFactory* factory = nullptr;
		if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory)))) {
			for (int i = 0; i < 9; i++) {
				const unsigned char* png = nullptr;
				unsigned png_n = 0;
				if (!embed_get(tex_id[i], png, png_n)) continue;
				IWICStream* stream = nullptr;
				IWICBitmapDecoder* dec = nullptr;
				IWICBitmapFrameDecode* frame = nullptr;
				IWICFormatConverter* conv = nullptr;
				UINT tw = 0, th = 0;
				if (SUCCEEDED(factory->CreateStream(&stream)) &&
					SUCCEEDED(stream->InitializeFromMemory(const_cast<unsigned char*>(png), png_n)) &&
					SUCCEEDED(factory->CreateDecoderFromStream(stream, nullptr, WICDecodeMetadataCacheOnLoad, &dec)) &&
					SUCCEEDED(dec->GetFrame(0, &frame)) &&
					SUCCEEDED(frame->GetSize(&tw, &th)) && tw && th &&
					SUCCEEDED(factory->CreateFormatConverter(&conv)) &&
					SUCCEEDED(conv->Initialize(frame, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0.f, WICBitmapPaletteTypeCustom))) {
					std::vector<unsigned char> px((size_t)tw * th * 4);
					if (SUCCEEDED(conv->CopyPixels(nullptr, tw * 4, (UINT)px.size(), px.data()))) {
						D3D11_TEXTURE2D_DESC td{};
						td.Width = tw; td.Height = th; td.MipLevels = 1; td.ArraySize = 1;
						td.Format = DXGI_FORMAT_R8G8B8A8_UNORM; td.SampleDesc.Count = 1;
						td.Usage = D3D11_USAGE_IMMUTABLE; td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
						D3D11_SUBRESOURCE_DATA init{ px.data(), tw * 4, 0 };
						ID3D11Texture2D* t2 = nullptr;
						if (SUCCEEDED(dev->CreateTexture2D(&td, &init, &t2))) {
							dev->CreateShaderResourceView(t2, nullptr, &s_tex[i]);
							t2->Release();
						}
					}
				}
				if (conv) conv->Release();
				if (frame) frame->Release();
				if (dec) dec->Release();
				if (stream) stream->Release();
			}
			factory->Release();
		}
		if (co) CoUninitialize();
		s_ok = !s_meshes.empty() && s_vs && s_ps && s_il && s_cb;
	}

	if (!s_ok)
		return nullptr;

	g_yaw += ImGui::GetIO().DeltaTime * 0.7f;
	g_dw = w;
	g_dh = h;
	int rw = w * 2, rh = h * 2;
	if (rw > 1024 || rh > 1024) {
		float s = 1024.f / (float)(rw > rh ? rw : rh);
		rw = (int)((float)rw * s); rh = (int)((float)rh * s);
		if (rw < 1) rw = 1;
		if (rh < 1) rh = 1;
	}
	if (rw != s_tw || rh != s_th || !s_rtv || !s_srv || !s_dsv) {
		if (s_dsv) { s_dsv->Release(); s_dsv = nullptr; }
		if (s_ds_tex) { s_ds_tex->Release(); s_ds_tex = nullptr; }
		if (s_srv) { s_srv->Release(); s_srv = nullptr; }
		if (s_rtv) { s_rtv->Release(); s_rtv = nullptr; }
		if (s_rt_tex) { s_rt_tex->Release(); s_rt_tex = nullptr; }
		D3D11_TEXTURE2D_DESC td{};
		td.Width = (UINT)rw; td.Height = (UINT)rh; td.MipLevels = 1; td.ArraySize = 1;
		td.Format = DXGI_FORMAT_R8G8B8A8_UNORM; td.SampleDesc.Count = 1;
		td.Usage = D3D11_USAGE_DEFAULT; td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
		if (FAILED(dev->CreateTexture2D(&td, nullptr, &s_rt_tex)) ||
			FAILED(dev->CreateRenderTargetView(s_rt_tex, nullptr, &s_rtv)) ||
			FAILED(dev->CreateShaderResourceView(s_rt_tex, nullptr, &s_srv)))
			return nullptr;
		D3D11_TEXTURE2D_DESC dd = td;
		dd.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
		dd.BindFlags = D3D11_BIND_DEPTH_STENCIL;
		if (FAILED(dev->CreateTexture2D(&dd, nullptr, &s_ds_tex)) ||
			FAILED(dev->CreateDepthStencilView(s_ds_tex, nullptr, &s_dsv)))
			return nullptr;
		s_tw = rw; s_th = rh;
	}
	g_tw = s_tw; g_th = s_th;
	g_ok = true;

	ID3D11RenderTargetView* old_rtv = nullptr;
	ID3D11DepthStencilView* old_dsv = nullptr;
	D3D11_VIEWPORT old_vp{}; UINT nvp = 1;
	ctx->OMGetRenderTargets(1, &old_rtv, &old_dsv);
	ctx->RSGetViewports(&nvp, &old_vp);

	const float clr[4] = { 0.f, 0.f, 0.f, 0.f };
	ctx->OMSetRenderTargets(1, &s_rtv, s_dsv);
	D3D11_VIEWPORT vp{ 0.f, 0.f, (float)s_tw, (float)s_th, 0.f, 1.f };
	ctx->RSSetViewports(1, &vp);
	ctx->ClearRenderTargetView(s_rtv, clr);
	ctx->ClearDepthStencilView(s_dsv, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.f, 0);

	ctx->IASetInputLayout(s_il);
	ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	ctx->VSSetShader(s_vs, nullptr, 0);
	ctx->PSSetShader(s_ps, nullptr, 0);
	ctx->VSSetConstantBuffers(0, 1, &s_cb);
	ctx->PSSetConstantBuffers(0, 1, &s_cb);
	ctx->PSSetSamplers(0, 1, &s_samp);
	ctx->RSSetState(s_rs);
	const float bf[4] = { 0.f, 0.f, 0.f, 0.f };
	ctx->OMSetBlendState(s_bs, bf, 0xFFFFFFFFu);

	auto set_cb = [&](const XMMATRIX& mat, unsigned col, bool has_tex, bool cut, bool mul2x) {
		D3D11_MAPPED_SUBRESOURCE ms{};
		if (SUCCEEDED(ctx->Map(s_cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &ms))) {
			CB11* c = reinterpret_cast<CB11*>(ms.pData);
			XMStoreFloat4x4(&c->wvp, mat);
			c->tint = XMFLOAT4(
				(float)(col & 255) / 255.f,
				(float)((col >> 8) & 255) / 255.f,
				(float)((col >> 16) & 255) / 255.f,
				(float)((col >> 24) & 255) / 255.f);
			c->has_tex = has_tex ? 1.f : 0.f;
			c->alpha_cut = cut ? 1.f : 0.f;
			c->mul2x = mul2x ? 1.f : 0.f;
			c->pad = 0.f;
			ctx->Unmap(s_cb, 0);
		}
	};

	XMMATRIX wvp = cam_wvp(s_tw, s_th);
	bool cham_on = g_cham_on.load() != 0;
	bool cham_w = g_cham_wall.load() != 0;
	if (cham_w) {
		XMMATRIX wvp_w = XMMatrixScaling(1.035f, 1.015f, 1.035f) * wvp;
		ctx->OMSetDepthStencilState(s_dss_off, 0);
		set_cb(wvp_w, g_cham_wall_col.load(), false, false, false);
		ID3D11ShaderResourceView* null_srv = nullptr;
		ctx->PSSetShaderResources(0, 1, &null_srv);
		for (const Mesh11& m : s_meshes) {
			UINT st = 32, of = 0;
			ctx->IASetVertexBuffers(0, 1, &m.vb, &st, &of);
			ctx->IASetIndexBuffer(m.ib, DXGI_FORMAT_R32_UINT, 0);
			ctx->DrawIndexed(m.n, 0, 0);
		}
	}
	ctx->OMSetDepthStencilState(s_dss_on, 0);
	for (int pass = 0; pass < 2; pass++) {
		for (const Mesh11& m : s_meshes) {
			bool cut = m.mat == 4 || m.mat == 6 || m.mat == 8;
			if (pass == 0 && cut) continue;
			if (pass == 1 && !cut) continue;
			ID3D11ShaderResourceView* t = (m.mat >= 0 && m.mat < 9) ? s_tex[m.mat] : nullptr;
			unsigned tint = cham_on ? g_cham_col.load() : (cham_w ? g_cham_wall_col.load() : 0xffffffffu);
			set_cb(wvp, t ? tint : 0xFFB2BFD9u, t != nullptr, pass != 0, cham_on && t != nullptr);
			ctx->PSSetShaderResources(0, 1, &t);
			UINT st = 32, of = 0;
			ctx->IASetVertexBuffers(0, 1, &m.vb, &st, &of);
			ctx->IASetIndexBuffer(m.ib, DXGI_FORMAT_R32_UINT, 0);
			ctx->DrawIndexed(m.n, 0, 0);
		}
	}

	ID3D11ShaderResourceView* null_srv = nullptr;
	ctx->PSSetShaderResources(0, 1, &null_srv);
	ctx->OMSetRenderTargets(1, &old_rtv, old_dsv);
	if (nvp) ctx->RSSetViewports(nvp, &old_vp);
	if (old_rtv) old_rtv->Release();
	if (old_dsv) old_dsv->Release();
	return (void*)s_srv;
}

static void* preview_tex(int w, int h)
{
	if (!g_dx9)
		return preview_tex_dx11(w, h);
	if (!g_ok || w < 1 || h < 1)
		return nullptr;
	g_yaw += ImGui::GetIO().DeltaTime * 0.7f;
	g_dw = w;
	g_dh = h;
	int rw = w * 2;
	int rh = h * 2;
	if (rw > 1024 || rh > 1024)
	{
		float s = 1024.f / (float)(rw > rh ? rw : rh);
		rw = (int)((float)rw * s);
		rh = (int)((float)rh * s);
		if (rw < 1) rw = 1;
		if (rh < 1) rh = 1;
	}
	if (!ensure_target(rw, rh))
		return nullptr;
	if (g_dx9->BeginScene() != D3D_OK)
		return nullptr;
	IDirect3DSurface9* old_rt = nullptr;
	IDirect3DSurface9* old_ds = nullptr;
	g_dx9->GetRenderTarget(0, &old_rt);
	g_dx9->GetDepthStencilSurface(&old_ds);
	D3DVIEWPORT9 old_vp{};
	g_dx9->GetViewport(&old_vp);
	g_dx9->SetRenderTarget(0, g_rt);
	g_dx9->SetDepthStencilSurface(g_depth);
	D3DVIEWPORT9 vp{};
	vp.Width = (DWORD)g_tw;
	vp.Height = (DWORD)g_th;
	vp.MaxZ = 1.f;
	g_dx9->SetViewport(&vp);
	g_dx9->Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, 0, 1.f, 0);
	D3DMATRIX wvp{};
	XMStoreFloat4x4(reinterpret_cast<XMFLOAT4X4*>(&wvp), cam_wvp(g_tw, g_th));
	D3DMATRIX id{};
	id._11 = id._22 = id._33 = id._44 = 1.f;
	g_dx9->SetTransform(D3DTS_WORLD, &wvp);
	g_dx9->SetTransform(D3DTS_VIEW, &id);
	g_dx9->SetTransform(D3DTS_PROJECTION, &id);
	g_dx9->SetFVF(D3DFVF_XYZ | D3DFVF_NORMAL | D3DFVF_TEX1);
	g_dx9->SetVertexShader(nullptr);
	g_dx9->SetPixelShader(nullptr);
	g_dx9->SetRenderState(D3DRS_LIGHTING, FALSE);
	g_dx9->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
	g_dx9->SetRenderState(D3DRS_ZENABLE, TRUE);
	g_dx9->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
	g_dx9->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
	g_dx9->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
	g_dx9->SetRenderState(D3DRS_FOGENABLE, FALSE);
	g_dx9->SetRenderState(D3DRS_COLORWRITEENABLE, 0x0F);
	g_dx9->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
	g_dx9->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
	g_dx9->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TFACTOR);
	g_dx9->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
	g_dx9->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
	g_dx9->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
	g_dx9->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
	g_dx9->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
	g_dx9->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
	g_dx9->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
	g_dx9->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
	g_dx9->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
	bool cham_on = g_cham_on.load() != 0;
	bool cham_w = g_cham_wall.load() != 0;
	if (cham_w) {
		unsigned wc = g_cham_wall_col.load();
		D3DMATRIX wvp_w{};
		XMMATRIX exp = XMMatrixScaling(1.035f, 1.015f, 1.035f) * cam_wvp(g_tw, g_th);
		XMStoreFloat4x4(reinterpret_cast<XMFLOAT4X4*>(&wvp_w), exp);
		g_dx9->SetTransform(D3DTS_WORLD, &wvp_w);
		g_dx9->SetRenderState(D3DRS_ZENABLE, FALSE);
		g_dx9->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
		g_dx9->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG2);
		g_dx9->SetRenderState(D3DRS_TEXTUREFACTOR, D3DCOLOR_ARGB(wc >> 24, (wc >> 16) & 255, (wc >> 8) & 255, wc & 255));
		for (Mesh& m : g_meshes) {
			g_dx9->SetStreamSource(0, m.vb, 0, 32);
			g_dx9->SetIndices(m.ib);
			g_dx9->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, 0, m.vc, 0, m.n / 3);
		}
		g_dx9->SetTransform(D3DTS_WORLD, &wvp);
		g_dx9->SetRenderState(D3DRS_ZENABLE, TRUE);
		g_dx9->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
		g_dx9->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
	}
	for (int pass = 0; pass < 2; pass++)
	{
		g_dx9->SetRenderState(D3DRS_ALPHATESTENABLE, pass ? TRUE : FALSE);
		g_dx9->SetRenderState(D3DRS_ALPHAREF, 51);
		g_dx9->SetRenderState(D3DRS_ALPHAFUNC, D3DCMP_GREATEREQUAL);
		for (Mesh& m : g_meshes)
		{
			bool cut = m.mat == 4 || m.mat == 6 || m.mat == 8;
			if (pass == 0 && cut) continue;
			if (pass == 1 && !cut) continue;
			IDirect3DTexture9* tex = (m.mat >= 0 && m.mat < 9) ? g_tex[m.mat] : nullptr;
			g_dx9->SetTexture(0, tex);
			unsigned tint = cham_on ? g_cham_col.load() : (cham_w ? g_cham_wall_col.load() : 0xffffffffu);
			if (cham_on)
				g_dx9->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE2X);
			else
				g_dx9->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
			g_dx9->SetRenderState(D3DRS_TEXTUREFACTOR, tex ? D3DCOLOR_ARGB(tint >> 24, (tint >> 16) & 255, (tint >> 8) & 255, tint & 255) : D3DCOLOR_ARGB(255, 217, 191, 178));
			g_dx9->SetStreamSource(0, m.vb, 0, 32);
			g_dx9->SetIndices(m.ib);
			g_dx9->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, 0, m.vc, 0, m.n / 3);
		}
	}
	g_dx9->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
	g_dx9->SetTexture(0, nullptr);
	g_dx9->SetRenderTarget(0, old_rt);
	g_dx9->SetDepthStencilSurface(old_ds);
	g_dx9->SetViewport(&old_vp);
	if (old_rt) old_rt->Release();
	if (old_ds) old_ds->Release();
	g_dx9->EndScene();
	return g_color;
}

static void pix(ImDrawList* dl, int x, int y, const char* s, ImU32 col)
{
	ImU32 out = IM_COL32(0, 0, 0, 255);
	dl->AddText(ImVec2((float)(x - 1), (float)(y - 1)), out, s);
	dl->AddText(ImVec2((float)x, (float)(y - 1)), out, s);
	dl->AddText(ImVec2((float)(x + 1), (float)(y - 1)), out, s);
	dl->AddText(ImVec2((float)(x - 1), (float)y), out, s);
	dl->AddText(ImVec2((float)(x + 1), (float)y), out, s);
	dl->AddText(ImVec2((float)(x - 1), (float)(y + 1)), out, s);
	dl->AddText(ImVec2((float)x, (float)(y + 1)), out, s);
	dl->AddText(ImVec2((float)(x + 1), (float)(y + 1)), out, s);
	dl->AddText(ImVec2((float)x, (float)y), col, s);
}

static void line_h(ImDrawList* dl, int x0, int x1, int y, ImU32 c)
{
	dl->AddRectFilled(ImVec2((float)x0, (float)y), ImVec2((float)(x1 + 1), (float)(y + 1)), c);
}

static void line_v(ImDrawList* dl, int x, int y0, int y1, ImU32 c)
{
	dl->AddRectFilled(ImVec2((float)x, (float)y0), ImVec2((float)(x + 1), (float)(y1 + 1)), c);
}

static void rect1(ImDrawList* dl, int x0, int y0, int x1, int y1, ImU32 c)
{
	line_h(dl, x0, x1, y0, c);
	line_h(dl, x0, x1, y1, c);
	line_v(dl, x0, y0, y1, c);
	line_v(dl, x1, y0, y1, c);
}

static void ink_of(const char* text, int* l, int* t, int* r, int* b)
{
	ImFontBaked* baked = ImGui::GetFontBaked();
	float scale = ImGui::GetFontSize() / baked->Size;
	float min_x = 0.f, min_y = 0.f, max_x = 0.f, max_y = 0.f;
	float pen = 0.f;
	bool any = false;
	for (const char* s = text; *s; s++)
	{
		ImFontGlyph* g = baked->FindGlyph((ImWchar)(unsigned char)*s);
		if (g->Visible)
		{
			float x0 = pen + g->X0 * scale;
			float x1 = pen + g->X1 * scale;
			float y0 = g->Y0 * scale;
			float y1 = g->Y1 * scale;
			if (!any || x0 < min_x) min_x = x0;
			if (!any || x1 > max_x) max_x = x1;
			if (!any || y0 < min_y) min_y = y0;
			if (!any || y1 > max_y) max_y = y1;
			any = true;
		}
		pen += g->AdvanceX * scale;
	}
	*l = (int)min_x; if ((float)*l > min_x) (*l)--;
	*t = (int)min_y; if ((float)*t > min_y) (*t)--;
	*r = (int)max_x; if ((float)*r == max_x) (*r)--;
	*b = (int)max_y; if ((float)*b == max_y) (*b)--;
}

static XMMATRIX fit_view(XMMATRIX base, int rw, int rh)
{
	(void)rw;
	(void)rh;
	int iw = g_dw;
	int ih = g_dh;
	if (iw < 8 || ih < 8 || g_pts.empty())
		return base;
	int pl = 2, pt = 2, pr = 2, pb = 2;
	int name_w = 0;
	int flag_drop = 0;
	ImFont* nf = g_font_esp ? g_font_esp : ImGui::GetFont();
	ImFont* cf = g_font_ui ? g_font_ui : ImGui::GetFont();
	if (g_esp_name.load()) {
		ImVec2 ts = nf->CalcTextSizeA(nf->LegacySize - 3.f, FLT_MAX, 0.f, "Player");
		int need = (int)ts.y + 8;
		if (need > pt) pt = need;
		name_w = (int)ts.x + 4;
	}
	if (g_esp_cat.load()) {
		ImVec2 ts = cf->CalcTextSizeA(cf->LegacySize, FLT_MAX, 0.f, "Citizen");
		pt += (int)ts.y + 4;
		if ((int)ts.x + 4 > name_w) name_w = (int)ts.x + 4;
	}
	if (g_esp_item.load() || g_esp_dist.load()) {
		int mode = g_esp_item_mode.load();
		int need = 4;
		if (g_esp_item.load()) {
			if (mode & 1) need += 16;
			if (mode & 2) {
				const char* wname = "DP-9 Mk1";
				weapon_lookup("Dp9M1", &wname, nullptr, nullptr);
				ImVec2 ts = cf->CalcTextSizeA(cf->LegacySize, FLT_MAX, 0.f, wname);
				need += (int)ts.y + 4;
			}
		}
		if (g_esp_dist.load()) {
			ImVec2 ts = cf->CalcTextSizeA(cf->LegacySize, FLT_MAX, 0.f, "25m");
			need += (int)ts.y + 4;
		}
		if (need > pb) pb = need;
	}
	unsigned fmask = g_esp_flag_mask.load();
	if (fmask) {
		ImFont* ff = g_font_flag ? g_font_flag : ImGui::GetFont();
		const char* fn[] = {
			"knocked", "reload", "armor", "melee", "cuffing",
			"cuffed", "arrest", "surrender", "crouch", "sprint", "vehicle"
		};
		const unsigned fb[] = {
			fl_knocked, fl_reload, fl_armor, fl_melee, fl_cuffing,
			fl_cuffed, fl_arrest, fl_surrender, fl_crouch, fl_sprint, fl_vehicle
		};
		float wide = 0.f;
		for (int i = 0; i < 11; i++) {
			if (!(fmask & fb[i]))
				continue;
			ImVec2 ts = ff->CalcTextSizeA(9.f, FLT_MAX, 0.f, fn[i]);
			if (ts.x > wide)
				wide = ts.x;
		}
		int need = (int)wide + 8;
		if (need > pr)
			pr = need;
	}
	float minx = 1e9f, miny = 1e9f, maxx = -1e9f, maxy = -1e9f;
	int n = 0;
	for (const XMFLOAT3& p : g_pts) {
		XMVECTOR c = XMVector4Transform(XMVectorSet(p.x, p.y, p.z, 1.f), base);
		float w = XMVectorGetW(c);
		if (w < 0.001f) continue;
		float nx = XMVectorGetX(c) / w;
		float ny = XMVectorGetY(c) / w;
		float px = (nx * 0.5f + 0.5f) * (float)iw;
		float py = (0.5f - ny * 0.5f) * (float)ih;
		if (px < minx) minx = px;
		if (py < miny) miny = py;
		if (px > maxx) maxx = px;
		if (py > maxy) maxy = py;
		n++;
	}
	if (!n) return base;
	float bw = maxx - minx;
	float bh = maxy - miny;
	if (bw < 1.f || bh < 1.f) return base;
	if (flag_drop > 0) {
		int extra = flag_drop - (int)bh;
		if (extra > pb) pb = extra;
	}
	float side = (float)(pl > pr ? pl : pr);
	float over = (name_w - bw) * 0.5f;
	if (over > side) side = over;
	float vert = (float)(pt > pb ? pt : pb);
	float room_w = (float)iw - side * 2.f;
	float room_h = (float)ih - vert * 2.f;
	if (room_w < 8.f) room_w = 8.f;
	if (room_h < 8.f) room_h = 8.f;
	float sw = room_w / bw;
	float sh = room_h / bh;
	float s = sw < sh ? sw : sh;
	float bw2 = bw * s;
	side = (float)(pl > pr ? pl : pr);
	over = (name_w - bw2) * 0.5f;
	if (over > side) side = over;
	room_w = (float)iw - side * 2.f;
	if (room_w < 8.f) room_w = 8.f;
	if (bw2 > room_w) s = room_w / bw;
	if (flag_drop > 0) {
		int extra = flag_drop - (int)(bh * s);
		if (extra > pb) {
			pb = extra;
			vert = (float)(pt > pb ? pt : pb);
			room_h = (float)ih - vert * 2.f;
			if (room_h < 8.f) room_h = 8.f;
			if (bh * s > room_h) s = room_h / bh;
		}
	}
	if (s < 0.05f) s = 0.05f;
	bw2 = bw * s;
	side = (float)(pl > pr ? pl : pr);
	over = (name_w - bw2) * 0.5f;
	if (over > side) side = over;
	vert = (float)(pt > pb ? pt : pb);
	room_w = (float)iw - side * 2.f;
	room_h = (float)ih - vert * 2.f;
	if (room_w < 8.f) room_w = 8.f;
	if (room_h < 8.f) room_h = 8.f;
	if (bw2 > room_w) s = room_w / bw;
	if (bh * s > room_h) s = room_h / bh;
	if (s < 0.05f) s = 0.05f;
	float cx = (minx + maxx) * 0.5f;
	float cy = (miny + maxy) * 0.5f;
	float dx = (float)iw * 0.5f - cx;
	float dy = (float)ih * 0.5f - cy;
	if (s > 0.999f && dx > -0.5f && dx < 0.5f && dy > -0.5f && dy < 0.5f)
		return base;
	float ox_pix = dx + cx * (1.f - s);
	float oy_pix = dy + cy * (1.f - s);
	float ox = s - 1.f + 2.f * ox_pix / (float)iw;
	float oy = 1.f - s - 2.f * oy_pix / (float)ih;
	XMMATRIX post;
	post.r[0] = XMVectorSet(s, 0.f, 0.f, 0.f);
	post.r[1] = XMVectorSet(0.f, s, 0.f, 0.f);
	post.r[2] = XMVectorSet(0.f, 0.f, 1.f, 0.f);
	post.r[3] = XMVectorSet(ox, oy, 0.f, 1.f);
	return base * post;
}

static void draw_overlay(ImDrawList* dl, int ox, int oy, int iw, int ih)
{
	int L, T, R, B;
	if (!preview_bounds(iw, ih, &L, &T, &R, &B))
		return;
	L += ox;
	T += oy;
	R += ox;
	B += oy;
	auto col = [](unsigned c) {
		return IM_COL32(c & 255, (c >> 8) & 255, (c >> 16) & 255, c >> 24);
	};
	auto mul = [](unsigned a, unsigned b) {
		auto ch = [](unsigned x, unsigned y, int s) {
			return ((x >> s) & 255) * ((y >> s) & 255) / 255;
		};
		return ch(a, b, 0) | (ch(a, b, 8) << 8) | (ch(a, b, 16) << 16) | (ch(a, b, 24) << 24);
	};
	int ri = 2;
	if (!g_esp_fac_on[2].load()) {
		if (g_esp_fac_on[0].load()) ri = 0;
		else if (g_esp_fac_on[1].load()) ri = 1;
	}
	unsigned el = g_esp_fac_el[ri].load();
	unsigned fbox_c = g_esp_fac_box[ri].load();
	unsigned fname_c = g_esp_fac_name[ri].load();
	bool box = (g_esp_box.load() != 0) && (el & fe_box);
	bool fill = (g_esp_fill.load() != 0) && (el & fe_fill);
	bool nick = (g_esp_name.load() != 0) && (el & fe_name);
	bool cat = g_esp_cat.load() != 0;
	bool item = (g_esp_item.load() != 0) && (el & fe_item);
	int box_type = g_esp_box_type.load();
	int item_mode = g_esp_item_mode.load();
	unsigned pbox = mul(g_esp_box_col.load(), fbox_c);
	unsigned pfill = mul(g_esp_fill_col.load(), fbox_c);
	unsigned pname = mul(g_esp_name_col.load(), fname_c);
	unsigned pitem = mul(g_esp_item_col.load(), fname_c);
	ImU32 bc = col(pbox);
	ImU32 kc = IM_COL32(0, 0, 0, pbox >> 24);
	ImU32 fc = col(pfill);
	ImU32 nc = col(pname);
	ImU32 nk = IM_COL32(0, 0, 0, pname >> 24);
	ImU32 ic = col(pitem);
	ImU32 ik = IM_COL32(0, 0, 0, pitem >> 24);
	float l = (float)L;
	float t = (float)T;
	float r = (float)R;
	float b = (float)B;
	unsigned fmask = g_esp_flag_mask.load();
	if (fmask) {
		float box_top = t - 1.f;
		float need_bot = box_top + 9.f * 2.f;
		if (b + 1.f < need_bot)
			b = need_bot - 1.f;
	}
	if (fill)
		dl->AddRectFilled(ImVec2(l, t), ImVec2(r + 1.f, b + 1.f), fc);
	bool skel_on = (g_esp_skel.load() != 0) && (el & fe_skel);
	bool head_on = (g_esp_head.load() != 0) && (el & fe_head);
	if (skel_on || head_on) {
		dl->Flags |= ImDrawListFlags_AntiAliasedLines | ImDrawListFlags_AntiAliasedLinesUseTex | ImDrawListFlags_AntiAliasedFill;
		static const float j3d[16][3] = {
			{  0.00f,  0.82f,  0.00f }, // 0 head
			{  0.00f,  0.65f, -0.02f }, // 1 neck
			{  0.00f,  0.35f, -0.01f }, // 2 spine
			{  0.00f,  0.02f, -0.01f }, // 3 pelvis
			{ -0.22f,  0.60f, -0.02f }, // 4 l_shoulder
			{ -0.48f,  0.46f, -0.02f }, // 5 l_elbow
			{ -0.74f,  0.32f,  0.06f }, // 6 l_wrist
			{  0.22f,  0.60f, -0.02f }, // 7 r_shoulder
			{  0.48f,  0.46f, -0.02f }, // 8 r_elbow
			{  0.74f,  0.32f,  0.06f }, // 9 r_wrist
			{ -0.12f,  0.00f, -0.01f }, // 10 l_hip
			{ -0.13f, -0.45f, -0.01f }, // 11 l_knee
			{ -0.14f, -0.90f,  0.00f }, // 12 l_ankle
			{  0.12f,  0.00f, -0.01f }, // 13 r_hip
			{  0.13f, -0.45f, -0.01f }, // 14 r_knee
			{  0.14f, -0.90f,  0.00f }, // 15 r_ankle
		};
		ImVec2 j2d[16];
		bool jok[16] = {};
		if (g_dx11_mode) {
			float bw = (r - l) > 4.f ? (r - l) : 4.f;
			float bh = (b - t) > 4.f ? (b - t) : 4.f;
			float cx = (l + r) * 0.5f;
			float sy = cosf(g_yaw);
			for (int i = 0; i < 16; i++) {
				float nx = j3d[i][0] * sy / 0.74f;
				float ny = (0.82f - j3d[i][1]) / 1.72f;
				j2d[i].x = cx + nx * bw * 0.42f;
				j2d[i].y = t + (0.08f + ny * 0.86f) * bh;
				jok[i] = true;
			}
		} else {
			XMMATRIX wvp = cam_wvp(g_tw, g_th);
			for (int i = 0; i < 16; i++) {
				XMVECTOR c = XMVector4Transform(XMVectorSet(j3d[i][0], j3d[i][1], j3d[i][2], 1.f), wvp);
				float cw = XMVectorGetW(c);
				if (cw < 0.001f) continue;
				float nx = XMVectorGetX(c) / cw;
				float ny = XMVectorGetY(c) / cw;
				j2d[i].x = (float)ox + (nx * 0.5f + 0.5f) * (float)iw;
				j2d[i].y = (float)oy + (0.5f - ny * 0.5f) * (float)ih;
				jok[i] = true;
			}
		}
		if (skel_on) {
			unsigned pskel = mul(g_esp_skel_col.load(), fbox_c);
			ImU32 sc = col(pskel);
			ImU32 sk = IM_COL32(0, 0, 0, pskel >> 24);
			static const int bones[14][2] = {
				{0,1}, {1,2}, {2,3},
				{1,4}, {4,5}, {5,6},
				{1,7}, {7,8}, {8,9},
				{3,10}, {10,11}, {11,12},
				{3,13}, {13,14}
			};
			for (int b = 0; b < 14; b++) {
				int a = bones[b][0], d = bones[b][1];
				if (jok[a] && jok[d]) {
					dl->AddLine(j2d[a], j2d[d], sk, 3.0f);
					dl->AddLine(j2d[a], j2d[d], sc, 1.5f);
				}
			}
			if (jok[14] && jok[15]) {
				dl->AddLine(j2d[14], j2d[15], sk, 3.0f);
				dl->AddLine(j2d[14], j2d[15], sc, 1.5f);
			}
		}
		if (head_on && jok[0] && jok[1]) {
			unsigned phead = mul(g_esp_head_col.load(), fbox_c);
			ImU32 hc = col(phead);
			ImU32 hk = IM_COL32(0, 0, 0, phead >> 24);
			float dx = j2d[0].x - j2d[1].x;
			float dy = j2d[0].y - j2d[1].y;
			float hr = sqrtf(dx * dx + dy * dy) * 0.55f;
			if (hr < 3.f) hr = 3.f;
			dl->AddCircle(j2d[0], hr, hk, 32, 3.0f);
			dl->AddCircle(j2d[0], hr, hc, 32, 1.5f);
		}
	}
	if (box) {
		float x1 = l;
		float y1 = t;
		float x2 = r + 1.f;
		float y2 = b + 1.f;
		if (!box_type) {
			dl->AddRect(ImVec2(x1 - 1.f, y1 - 1.f), ImVec2(x2 + 1.f, y2 + 1.f), kc);
			dl->AddRect(ImVec2(x1, y1), ImVec2(x2, y2), bc);
			dl->AddRect(ImVec2(x1 + 1.f, y1 + 1.f), ImVec2(x2 - 1.f, y2 - 1.f), kc);
		} else {
			float w = x2 - x1;
			float h = y2 - y1;
			float side = w < h ? w : h;
			float len = floorf(side * 0.25f);
			if (len < 2.f) len = 2.f;
			auto solid_h = [&](float ax, float bx, float y, ImU32 c) {
				if (bx < ax) { float s = ax; ax = bx; bx = s; }
				dl->AddRectFilled(ImVec2(ax, y), ImVec2(bx, y + 1.f), c);
			};
			auto solid_v = [&](float x, float ay, float by, ImU32 c) {
				if (by < ay) { float s = ay; ay = by; by = s; }
				dl->AddRectFilled(ImVec2(x, ay), ImVec2(x + 1.f, by), c);
			};
			auto elbow = [&](float x, float y, int dx, int dy, ImU32 c, bool outline) {
				float hx0 = dx > 0 ? x : x - len + 1.f;
				float hx1 = dx > 0 ? x + len : x + 1.f;
				float vy0 = dy > 0 ? y : y - len + 1.f;
				float vy1 = dy > 0 ? y + len : y + 1.f;
				solid_h(hx0, hx1, y, c);
				solid_v(x, vy0, vy1, c);
				if (!outline) return;
				solid_h(dx > 0 ? x - 1.f : hx0, dx > 0 ? hx1 : x + 2.f, y - (float)dy, c);
				solid_v(x - (float)dx, dy > 0 ? y - 1.f : vy0, dy > 0 ? vy1 : y + 2.f, c);
				solid_h(dx > 0 ? x + 1.f : hx0, dx > 0 ? hx1 : x, y + (float)dy, c);
				solid_v(x + (float)dx, dy > 0 ? y + 1.f : vy0, dy > 0 ? vy1 : y, c);
				solid_v(dx > 0 ? x + len : x - len, y - 1.f, y + 2.f, c);
				solid_h(x - 1.f, x + 2.f, dy > 0 ? y + len : y - len, c);
			};
			auto corn = [&](ImU32 c, bool outline) {
				elbow(x1, y1, 1, 1, c, outline);
				elbow(x2, y1, -1, 1, c, outline);
				elbow(x1, y2, 1, -1, c, outline);
				elbow(x2, y2, -1, -1, c, outline);
			};
			corn(kc, true);
			corn(bc, false);
		}
	}
	ImFont* font = g_font_esp ? g_font_esp : ImGui::GetFont();
	ImFont* px = g_font_ui ? g_font_ui : ImGui::GetFont();
	float tsz = font->LegacySize - 3.f;
	float psz = px->LegacySize;
	const ImFontGlyph* cap = font->GetFontBaked(tsz)->FindGlyph((ImWchar)'H');
	auto snap = [](float v) { return floorf(v + 0.5f); };
	auto outline = [&](ImFont* f, float sz, float x, float y, ImU32 c, ImU32 k, const char* s) {
		dl->AddText(f, sz, ImVec2(x - 1.f, y), k, s);
		dl->AddText(f, sz, ImVec2(x + 1.f, y), k, s);
		dl->AddText(f, sz, ImVec2(x, y - 1.f), k, s);
		dl->AddText(f, sz, ImVec2(x, y + 1.f), k, s);
		dl->AddText(f, sz, ImVec2(x, y), c, s);
	};
	float ny = t - 3.f - (cap ? cap->Y1 : tsz);
	const char* who = "Player";
	if (nick) {
		ImVec2 ts = font->CalcTextSizeA(tsz, FLT_MAX, 0.f, who);
		float nx = snap((l + r + 1.f) * 0.5f - ts.x * 0.5f);
		outline(font, tsz, nx, ny, nc, nk, who);
	}
	if (cat) {
		const char* rt = ri == 0 ? "Cop" : ri == 1 ? "Robber" : "Citizen";
		float r1 = 0.f;
		ImFontBaked* pb = px->GetFontBaked(psz);
		bool any = false;
		for (const char* p = rt; *p; p++) {
			const ImFontGlyph* g = pb->FindGlyph((ImWchar)(unsigned char)*p);
			if (!g || !g->Visible) continue;
			if (!any || g->Y1 > r1) r1 = g->Y1;
			any = true;
		}
		float n0 = cap ? cap->Y0 : 0.f;
		if (nick) {
			ImFontBaked* nb = font->GetFontBaked(tsz);
			const ImFontGlyph* g = nb->FindGlyph((ImWchar)'P');
			if (g) n0 = g->Y0;
		}
		float ry = snap(floorf(ny) + n0 - 3.f - r1);
		ImVec2 rs = px->CalcTextSizeA(psz, FLT_MAX, 0.f, rt);
		float rx = snap((l + r + 1.f) * 0.5f - rs.x * 0.5f);
		ImU32 cat_c = fname_c != 0xffffffffu ? col(fname_c) : IM_COL32(255, 255, 255, 255);
		outline(px, psz, rx, ry, cat_c, IM_COL32(0, 0, 0, 255), rt);
	}
	bool dist_on = g_esp_dist.load() != 0;
	if ((item && (item_mode & 3)) || dist_on) {
		float mid = (l + r + 1.f) * 0.5f;
		float iy = b + 3.f;
		if (item && (item_mode & 3)) {
			const char* raw_w = "Dp9M1";
			const char* shown_w = "DP-9 Mk1";
			weapon_lookup(raw_w, &shown_w, nullptr, nullptr);
			int iw = 0, ih = 0;
			void* tex = (item_mode & 1) ? item_icon(raw_w, &iw, &ih) : nullptr;
			if (tex && iw > 0 && ih > 0) {
				float dw = floorf((float)iw * 0.85f + 0.5f);
				float dh = floorf((float)ih * 0.85f + 0.5f);
				if (dw < 8.f) dw = 8.f;
				if (dh < 8.f) dh = 8.f;
				float x0 = snap(mid - dw * 0.5f);
				dl->AddImage((ImTextureID)(intptr_t)tex, ImVec2(x0, iy), ImVec2(x0 + dw, iy + dh), ImVec2(0, 0), ImVec2(1, 1), ic);
				iy += dh + 2.f;
			}
			if (item_mode & 2) {
				ImVec2 ts = px->CalcTextSizeA(psz, FLT_MAX, 0.f, shown_w);
				float nx = snap(mid - ts.x * 0.5f);
				outline(px, psz, nx, iy, ic, ik, shown_w);
				iy += ts.y + 1.f;
			}
		}
		if (dist_on) {
			const char* dstr = "25m";
			unsigned pdc = mul(g_esp_dist_col.load(), fname_c);
			ImU32 dcc = col(pdc);
			ImU32 dck = IM_COL32(0, 0, 0, pdc >> 24);
			ImVec2 ts = px->CalcTextSizeA(psz, FLT_MAX, 0.f, dstr);
			float nx = snap(mid - ts.x * 0.5f);
			outline(px, psz, nx, iy, dcc, dck, dstr);
		}
	}
	if (fmask) {
		float box_right = (box && box_type) ? r + 2.f : r + 1.f;
		flag_draw(dl, box_right, t - 1.f, b + 1.f, fmask, fmask, g_esp_flag_col.load());
	}
}
static void drop_gpu()
{
	g_ok = false;
	release_target();
	for (Mesh& m : g_meshes)
	{
		if (m.vb) m.vb->Release();
		if (m.ib) m.ib->Release();
	}
	g_meshes.clear();
	g_pts.clear();
	for (int i = 0; i < 9; i++)
	{
		if (g_tex[i]) { g_tex[i]->Release(); g_tex[i] = nullptr; }
	}
}

void preview_lost()
{
	drop_gpu();
}

void preview_init()
{
	drop_gpu();
	if (!g_dx9)
		return;
	if (!load_mesh())
		return;
	g_ok = true;
}

void preview_shutdown()
{
	drop_gpu();
}

void preview_box(int kind)
{
	g_box_kind = kind;
}

void preview_show()
{
	ImVec2 s = ImGui::GetWindowSize();
	int w = (int)s.x;
	int h = (int)s.y;
	if (w < 1) w = 1;
	if (h < 1) h = 1;
	static bool turn = false;
	if (turn && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
		ImVec2 d = ImGui::GetIO().MouseDelta;
		orbit(d.x, d.y);
	}
	void* tex = preview_tex(w, h);
	if (!tex) {
		/* DX11 fallback: render smark character silhouette + full ESP preview overlay */
		g_dx11_mode = true;
		ImGui::SetCursorPos(ImVec2(0.f, 0.f));
		ImVec2 wp = ImGui::GetCursorScreenPos();
		ImDrawList* dl = ImGui::GetWindowDrawList();
		ImGui::InvisibleButton("##dx11_prev", ImVec2((float)w, (float)h));
		if (ImGui::IsItemHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
			turn = true;
		if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
			turn = false;
		float pad_top = 34.f;
		float pad_bot = 52.f;
		float avail_w = (float)w - 64.f;
		float avail_h = (float)h - pad_top - pad_bot;
		if (avail_w < 32.f) avail_w = 32.f;
		if (avail_h < 48.f) avail_h = 48.f;
		int cw = 0, ch = 0;
		void* ctex = sng_preview_char_srv(&cw, &ch);
		float box_w = avail_w * 0.52f;
		float box_h = avail_h;
		if (ctex && cw > 0 && ch > 0) {
			float sc = avail_h / (float)ch;
			if ((float)cw * sc > avail_w) sc = avail_w / (float)cw;
			float dw = (float)cw * sc;
			float dh = (float)ch * sc;
			float cx0 = floorf(((float)w - dw) * 0.5f);
			float cy0 = floorf(pad_top + (avail_h - dh) * 0.5f);
			dl->AddImage((ImTextureID)(intptr_t)ctex,
				ImVec2(wp.x + cx0, wp.y + cy0),
				ImVec2(wp.x + cx0 + dw, wp.y + cy0 + dh));
			g_dx11_l = (int)(cx0 + dw * 0.14f);
			g_dx11_r = (int)(cx0 + dw * 0.86f);
			g_dx11_t = (int)(cy0 + dh * 0.03f);
			g_dx11_b = (int)(cy0 + dh * 0.97f);
		} else {
			float cx0 = floorf(((float)w - box_w) * 0.5f);
			float cy0 = floorf(pad_top + (avail_h - box_h) * 0.5f);
			g_dx11_l = (int)cx0;
			g_dx11_r = (int)(cx0 + box_w);
			g_dx11_t = (int)cy0;
			g_dx11_b = (int)(cy0 + box_h);
		}
		draw_overlay(dl, (int)wp.x, (int)wp.y, w, h);
		return;
	}
	g_dx11_mode = false;
	ImGui::SetCursorPos(ImVec2(0.f, 0.f));
	ImDrawList* dl = ImGui::GetWindowDrawList();
	ImGui::Image((ImTextureID)(intptr_t)tex, ImVec2((float)w, (float)h));
	if (ImGui::IsItemHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
		turn = true;
	if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
		turn = false;
	ImVec2 ip = ImGui::GetItemRectMin();
	draw_overlay(dl, (int)ip.x, (int)ip.y, w, h);
}

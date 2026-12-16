// dear imgui: Renderer Backend for DirectX9
// Texture path follows ImTextureStatus / ImTextureData from imgui_impl_dx11 in this tree.
// Fixed-function FVF draw. This process owns the device, so render state is set directly.

#include "imgui/imgui.h"
#ifndef IMGUI_DISABLE
#include "imgui_impl_dx9.h"
#include "dx9-init/dx9_init.h"
#include "diag-hitch/diag_hitch.h"
#include <d3d9.h>

struct ImGuiDx9Vtx
{
    float x, y, z;
    D3DCOLOR col;
    float u, v;
};

#define IMGUI_DX9_FVF (D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1)

struct ImGui_ImplDX9_Data
{
    IDirect3DVertexBuffer9* pVB;
    IDirect3DIndexBuffer9* pIB;
    int VertexBufferSize;
    int IndexBufferSize;
    int PeakVtx;
    int PeakIdx;
    int Frames;

    ImGui_ImplDX9_Data() { memset((void*)this, 0, sizeof(*this)); VertexBufferSize = 5000; IndexBufferSize = 10000; }
};

static ImGui_ImplDX9_Data* ImGui_ImplDX9_GetBackendData()
{
    return ImGui::GetCurrentContext() ? (ImGui_ImplDX9_Data*)ImGui::GetIO().BackendRendererUserData : nullptr;
}

static ImU32 ImGui_ImplDX9_Col(ImU32 c)
{
#ifdef IMGUI_USE_BGRA_PACKED_COLOR
    return c;
#else
    return (c & 0xFF00FF00u) | ((c & 0x00FF0000u) >> 16) | ((c & 0x000000FFu) << 16);
#endif
}

static bool ImGui_ImplDX9_Upload(IDirect3DTexture9* texture, ImTextureData* tex, int x, int y, int w, int h, DWORD flags)
{
    if (w <= 0 || h <= 0)
        return true;
    RECT lock_r{ (LONG)x, (LONG)y, (LONG)(x + w), (LONG)(y + h) };
    D3DLOCKED_RECT locked;
    const RECT* area = (flags & D3DLOCK_DISCARD) ? nullptr : &lock_r;
    if (texture->LockRect(0, &locked, area, flags) != D3D_OK)
        return false;
    for (int row = 0; row < h; row++) {
        const unsigned int* src = (const unsigned int*)tex->GetPixelsAt(x, y + row);
        unsigned int* dst = (unsigned int*)((unsigned char*)locked.pBits + row * locked.Pitch);
        for (int col = 0; col < w; col++)
            dst[col] = ImGui_ImplDX9_Col(src[col]);
    }
    texture->UnlockRect(0);
    return true;
}

static void ImGui_ImplDX9_DestroyTexture(ImTextureData* tex)
{
    if (IDirect3DTexture9* backend_tex = (IDirect3DTexture9*)tex->BackendUserData) {
        IM_ASSERT(backend_tex == (IDirect3DTexture9*)(intptr_t)tex->TexID);
        backend_tex->Release();
        tex->SetTexID(ImTextureID_Invalid);
        tex->BackendUserData = nullptr;
    }
    tex->SetStatus(ImTextureStatus_Destroyed);
}

static void ImGui_ImplDX9_SetupRenderState(const ImDrawData* draw_data)
{
    if (!g_dx9)
        return;

    float fb_w = draw_data->DisplaySize.x * draw_data->FramebufferScale.x;
    float fb_h = draw_data->DisplaySize.y * draw_data->FramebufferScale.y;
    D3DVIEWPORT9 vp{};
    vp.X = 0;
    vp.Y = 0;
    vp.Width = (DWORD)fb_w;
    vp.Height = (DWORD)fb_h;
    vp.MinZ = 0.f;
    vp.MaxZ = 1.f;
    g_dx9->SetViewport(&vp);

    float L = draw_data->DisplayPos.x + 0.5f;
    float R = draw_data->DisplayPos.x + draw_data->DisplaySize.x + 0.5f;
    float T = draw_data->DisplayPos.y + 0.5f;
    float B = draw_data->DisplayPos.y + draw_data->DisplaySize.y + 0.5f;
    D3DMATRIX identity{};
    identity._11 = identity._22 = identity._33 = identity._44 = 1.f;
    D3DMATRIX proj{};
    proj._11 = 2.f / (R - L);
    proj._22 = 2.f / (T - B);
    proj._33 = 0.5f;
    proj._41 = (L + R) / (L - R);
    proj._42 = (T + B) / (B - T);
    proj._43 = 0.5f;
    proj._44 = 1.f;
    g_dx9->SetTransform(D3DTS_WORLD, &identity);
    g_dx9->SetTransform(D3DTS_VIEW, &identity);
    g_dx9->SetTransform(D3DTS_PROJECTION, &proj);

    ImGui_ImplDX9_Data* bd = ImGui_ImplDX9_GetBackendData();
    g_dx9->SetVertexShader(nullptr);
    g_dx9->SetPixelShader(nullptr);
    g_dx9->SetFVF(IMGUI_DX9_FVF);
    g_dx9->SetStreamSource(0, bd->pVB, 0, sizeof(ImGuiDx9Vtx));
    g_dx9->SetIndices(bd->pIB);

    g_dx9->SetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
    g_dx9->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    g_dx9->SetRenderState(D3DRS_LIGHTING, FALSE);
    g_dx9->SetRenderState(D3DRS_ZENABLE, FALSE);
    g_dx9->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
    g_dx9->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    g_dx9->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    g_dx9->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    g_dx9->SetRenderState(D3DRS_BLENDOP, D3DBLENDOP_ADD);
    g_dx9->SetRenderState(D3DRS_SEPARATEALPHABLENDENABLE, TRUE);
    g_dx9->SetRenderState(D3DRS_SRCBLENDALPHA, D3DBLEND_ONE);
    g_dx9->SetRenderState(D3DRS_DESTBLENDALPHA, D3DBLEND_INVSRCALPHA);
    g_dx9->SetRenderState(D3DRS_BLENDOPALPHA, D3DBLENDOP_ADD);
    g_dx9->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    g_dx9->SetRenderState(D3DRS_SCISSORTESTENABLE, TRUE);
    g_dx9->SetRenderState(D3DRS_FOGENABLE, FALSE);
    g_dx9->SetRenderState(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE | D3DCOLORWRITEENABLE_ALPHA);
    g_dx9->SetRenderState(D3DRS_SHADEMODE, D3DSHADE_GOURAUD);

    g_dx9->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    g_dx9->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    g_dx9->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    g_dx9->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
    g_dx9->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    g_dx9->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
    g_dx9->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    g_dx9->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);

    g_dx9->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    g_dx9->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    g_dx9->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
    g_dx9->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    g_dx9->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
    g_dx9->SetSamplerState(0, D3DSAMP_ADDRESSW, D3DTADDRESS_CLAMP);
}

static void ImGui_ImplDX9_DrawCallback_ResetRenderState(const ImDrawList*, const ImDrawCmd*) {}

static void ImGui_ImplDX9_DrawCallback_SetSamplerLinear(const ImDrawList*, const ImDrawCmd*)
{
    if (!g_dx9)
        return;
    g_dx9->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    g_dx9->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
}

static void ImGui_ImplDX9_DrawCallback_SetSamplerNearest(const ImDrawList*, const ImDrawCmd*)
{
    if (!g_dx9)
        return;
    g_dx9->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_POINT);
    g_dx9->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
}

void ImGui_ImplDX9_UpdateTexture(ImTextureData* tex)
{
    if (!g_dx9)
        return;
    if (tex->Status == ImTextureStatus_WantCreate) {
        IM_ASSERT(tex->TexID == ImTextureID_Invalid && tex->BackendUserData == nullptr);
        IM_ASSERT(tex->Format == ImTextureFormat_RGBA32);
        IDirect3DTexture9* backend_tex = nullptr;
        if (g_dx9->CreateTexture((UINT)tex->Width, (UINT)tex->Height, 1, D3DUSAGE_DYNAMIC, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &backend_tex, nullptr) != D3D_OK || !backend_tex)
            return;
        if (!ImGui_ImplDX9_Upload(backend_tex, tex, 0, 0, tex->Width, tex->Height, D3DLOCK_DISCARD)) {
            backend_tex->Release();
            return;
        }
        tex->SetTexID((ImTextureID)(intptr_t)backend_tex);
        tex->SetStatus(ImTextureStatus_OK);
        tex->BackendUserData = backend_tex;
    } else if (tex->Status == ImTextureStatus_WantUpdates) {
        IDirect3DTexture9* backend_tex = (IDirect3DTexture9*)tex->BackendUserData;
        IM_ASSERT(backend_tex == (IDirect3DTexture9*)(intptr_t)tex->TexID);
        for (ImTextureRect& r : tex->Updates) {
            if (!ImGui_ImplDX9_Upload(backend_tex, tex, (int)r.x, (int)r.y, (int)r.w, (int)r.h, 0))
                return;
        }
        tex->SetStatus(ImTextureStatus_OK);
    }
    if (tex->Status == ImTextureStatus_WantDestroy && tex->UnusedFrames > 0)
        ImGui_ImplDX9_DestroyTexture(tex);
}

bool ImGui_ImplDX9_CreateDeviceObjects()
{
    ImGui_ImplDX9_Data* bd = ImGui_ImplDX9_GetBackendData();
    if (!bd || !g_dx9)
        return false;
    ImGui_ImplDX9_InvalidateDeviceObjects();
    bd->VertexBufferSize = 5000;
    bd->IndexBufferSize = 10000;
    if (g_dx9->CreateVertexBuffer((UINT)bd->VertexBufferSize * sizeof(ImGuiDx9Vtx), D3DUSAGE_DYNAMIC | D3DUSAGE_WRITEONLY, IMGUI_DX9_FVF, D3DPOOL_DEFAULT, &bd->pVB, nullptr) != D3D_OK)
        return false;
    D3DFORMAT ib_fmt = sizeof(ImDrawIdx) == 2 ? D3DFMT_INDEX16 : D3DFMT_INDEX32;
    if (g_dx9->CreateIndexBuffer((UINT)bd->IndexBufferSize * sizeof(ImDrawIdx), D3DUSAGE_DYNAMIC | D3DUSAGE_WRITEONLY, ib_fmt, D3DPOOL_DEFAULT, &bd->pIB, nullptr) != D3D_OK) {
        bd->pVB->Release();
        bd->pVB = nullptr;
        return false;
    }
    return true;
}

void ImGui_ImplDX9_InvalidateDeviceObjects()
{
    ImGui_ImplDX9_Data* bd = ImGui_ImplDX9_GetBackendData();
    if (!bd || !g_dx9)
        return;
    for (ImTextureData* tex : ImGui::GetPlatformIO().Textures)
        if (tex->RefCount == 1)
            ImGui_ImplDX9_DestroyTexture(tex);
    if (bd->pVB) { bd->pVB->Release(); bd->pVB = nullptr; }
    if (bd->pIB) { bd->pIB->Release(); bd->pIB = nullptr; }
}

bool ImGui_ImplDX9_Init()
{
    if (!g_dx9)
        return false;
    ImGuiIO& io = ImGui::GetIO();
    IMGUI_CHECKVERSION();
    IM_ASSERT(io.BackendRendererUserData == nullptr && "Already initialized a renderer backend!");

    ImGui_ImplDX9_Data* bd = IM_NEW(ImGui_ImplDX9_Data)();
    io.BackendRendererUserData = (void*)bd;
    io.BackendRendererName = "imgui_impl_dx9";
    io.BackendFlags |= ImGuiBackendFlags_RendererHasVtxOffset;
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;

    ImGuiPlatformIO& platform_io = ImGui::GetPlatformIO();
    D3DCAPS9 caps{};
    if (g_dx9->GetDeviceCaps(&caps) == D3D_OK) {
        platform_io.Renderer_TextureMaxWidth = (int)caps.MaxTextureWidth;
        platform_io.Renderer_TextureMaxHeight = (int)caps.MaxTextureHeight;
    }
    platform_io.DrawCallback_ResetRenderState = ImGui_ImplDX9_DrawCallback_ResetRenderState;
    platform_io.DrawCallback_SetSamplerLinear = ImGui_ImplDX9_DrawCallback_SetSamplerLinear;
    platform_io.DrawCallback_SetSamplerNearest = ImGui_ImplDX9_DrawCallback_SetSamplerNearest;
    return true;
}

void ImGui_ImplDX9_Shutdown()
{
    ImGui_ImplDX9_Data* bd = ImGui_ImplDX9_GetBackendData();
    IM_ASSERT(bd != nullptr && "No renderer backend to shutdown, or already shutdown?");
    ImGuiIO& io = ImGui::GetIO();
    ImGui_ImplDX9_InvalidateDeviceObjects();
    io.BackendRendererName = nullptr;
    io.BackendRendererUserData = nullptr;
    io.BackendFlags &= ~(ImGuiBackendFlags_RendererHasVtxOffset | ImGuiBackendFlags_RendererHasTextures);
    ImGui::GetPlatformIO().ClearRendererHandlers();
    IM_DELETE(bd);
}

void ImGui_ImplDX9_NewFrame()
{
    ImGui_ImplDX9_Data* bd = ImGui_ImplDX9_GetBackendData();
    IM_ASSERT(bd != nullptr && "Context or backend not initialized! Did you call ImGui_ImplDX9_Init()?");
    if (!bd->pVB)
        ImGui_ImplDX9_CreateDeviceObjects();
}

void ImGui_ImplDX9_RenderDrawData(ImDrawData* draw_data)
{
    if (draw_data->DisplaySize.x <= 0.f || draw_data->DisplaySize.y <= 0.f)
        return;
    if (!g_dx9)
        return;

    if (draw_data->Textures != nullptr)
        for (ImTextureData* tex : *draw_data->Textures)
            if (tex->Status != ImTextureStatus_OK)
                ImGui_ImplDX9_UpdateTexture(tex);

    if (draw_data->TotalVtxCount <= 0 || draw_data->TotalIdxCount <= 0)
        return;

    ImGui_ImplDX9_Data* bd = ImGui_ImplDX9_GetBackendData();
    if (draw_data->TotalVtxCount > 1000000 || draw_data->TotalIdxCount > 2000000)
        return;
    if (draw_data->TotalVtxCount > bd->PeakVtx)
        bd->PeakVtx = draw_data->TotalVtxCount;
    if (draw_data->TotalIdxCount > bd->PeakIdx)
        bd->PeakIdx = draw_data->TotalIdxCount;
    if (++bd->Frames >= 300) {
        if (bd->pVB && bd->VertexBufferSize > bd->PeakVtx * 4 + 20000) {
            bd->pVB->Release();
            bd->pVB = nullptr;
            bd->VertexBufferSize = 5000;
        }
        if (bd->pIB && bd->IndexBufferSize > bd->PeakIdx * 4 + 40000) {
            bd->pIB->Release();
            bd->pIB = nullptr;
            bd->IndexBufferSize = 10000;
        }
        bd->PeakVtx = 0;
        bd->PeakIdx = 0;
        bd->Frames = 0;
    }
    if (!bd->pVB || bd->VertexBufferSize < draw_data->TotalVtxCount) {
        if (bd->pVB) { bd->pVB->Release(); bd->pVB = nullptr; }
        int grown = bd->VertexBufferSize + bd->VertexBufferSize / 2;
        int need = draw_data->TotalVtxCount + 5000;
        bd->VertexBufferSize = grown > need ? grown : need;
        if (bd->VertexBufferSize > 1100000)
            bd->VertexBufferSize = 1100000;
        if (g_dx9->CreateVertexBuffer((UINT)bd->VertexBufferSize * sizeof(ImGuiDx9Vtx), D3DUSAGE_DYNAMIC | D3DUSAGE_WRITEONLY, IMGUI_DX9_FVF, D3DPOOL_DEFAULT, &bd->pVB, nullptr) != D3D_OK)
            return;
    }
    g_diag[dg_vb].store(bd->VertexBufferSize);
    if (!bd->pIB || bd->IndexBufferSize < draw_data->TotalIdxCount) {
        if (bd->pIB) { bd->pIB->Release(); bd->pIB = nullptr; }
        int grown = bd->IndexBufferSize + bd->IndexBufferSize / 2;
        int need = draw_data->TotalIdxCount + 10000;
        bd->IndexBufferSize = grown > need ? grown : need;
        if (bd->IndexBufferSize > 2200000)
            bd->IndexBufferSize = 2200000;
        D3DFORMAT ib_fmt = sizeof(ImDrawIdx) == 2 ? D3DFMT_INDEX16 : D3DFMT_INDEX32;
        if (g_dx9->CreateIndexBuffer((UINT)bd->IndexBufferSize * sizeof(ImDrawIdx), D3DUSAGE_DYNAMIC | D3DUSAGE_WRITEONLY, ib_fmt, D3DPOOL_DEFAULT, &bd->pIB, nullptr) != D3D_OK)
            return;
    }

    void* vtx_data = nullptr;
    void* idx_data = nullptr;
    if (bd->pVB->Lock(0, (UINT)draw_data->TotalVtxCount * sizeof(ImGuiDx9Vtx), &vtx_data, D3DLOCK_DISCARD) != D3D_OK)
        return;
    if (bd->pIB->Lock(0, (UINT)draw_data->TotalIdxCount * sizeof(ImDrawIdx), &idx_data, D3DLOCK_DISCARD) != D3D_OK) {
        bd->pVB->Unlock();
        return;
    }
    ImGuiDx9Vtx* vtx_dst = (ImGuiDx9Vtx*)vtx_data;
    ImDrawIdx* idx_dst = (ImDrawIdx*)idx_data;
    for (const ImDrawList* draw_list : draw_data->CmdLists) {
        const ImDrawVert* vtx_src = draw_list->VtxBuffer.Data;
        for (int i = 0; i < draw_list->VtxBuffer.Size; i++) {
            vtx_dst->x = vtx_src->pos.x;
            vtx_dst->y = vtx_src->pos.y;
            vtx_dst->z = 0.f;
            vtx_dst->col = ImGui_ImplDX9_Col(vtx_src->col);
            vtx_dst->u = vtx_src->uv.x;
            vtx_dst->v = vtx_src->uv.y;
            vtx_dst++;
            vtx_src++;
        }
        memcpy(idx_dst, draw_list->IdxBuffer.Data, (size_t)draw_list->IdxBuffer.Size * sizeof(ImDrawIdx));
        idx_dst += draw_list->IdxBuffer.Size;
    }
    bd->pVB->Unlock();
    bd->pIB->Unlock();

    ImGui_ImplDX9_SetupRenderState(draw_data);

    int global_idx_offset = 0;
    int global_vtx_offset = 0;
    ImVec2 clip_off = draw_data->DisplayPos;
    ImVec2 clip_scale = draw_data->FramebufferScale;
    float fb_w = draw_data->DisplaySize.x * draw_data->FramebufferScale.x;
    float fb_h = draw_data->DisplaySize.y * draw_data->FramebufferScale.y;
    ImGuiPlatformIO& platform_io = ImGui::GetPlatformIO();
    for (const ImDrawList* draw_list : draw_data->CmdLists) {
        for (int cmd_i = 0; cmd_i < draw_list->CmdBuffer.Size; cmd_i++) {
            const ImDrawCmd* pcmd = &draw_list->CmdBuffer[cmd_i];
            if (pcmd->UserCallback != nullptr) {
                if (pcmd->UserCallback == platform_io.DrawCallback_ResetRenderState)
                    ImGui_ImplDX9_SetupRenderState(draw_data);
                else
                    pcmd->UserCallback(draw_list, pcmd);
            } else {
                ImVec2 clip_min((pcmd->ClipRect.x - clip_off.x) * clip_scale.x, (pcmd->ClipRect.y - clip_off.y) * clip_scale.y);
                ImVec2 clip_max((pcmd->ClipRect.z - clip_off.x) * clip_scale.x, (pcmd->ClipRect.w - clip_off.y) * clip_scale.y);
                if (clip_min.x < 0.f) clip_min.x = 0.f;
                if (clip_min.y < 0.f) clip_min.y = 0.f;
                if (clip_max.x > fb_w) clip_max.x = fb_w;
                if (clip_max.y > fb_h) clip_max.y = fb_h;
                if (clip_max.x <= clip_min.x || clip_max.y <= clip_min.y)
                    continue;
                RECT r{ (LONG)clip_min.x, (LONG)clip_min.y, (LONG)clip_max.x, (LONG)clip_max.y };
                g_dx9->SetScissorRect(&r);
                g_dx9->SetTexture(0, (IDirect3DTexture9*)(intptr_t)pcmd->GetTexID());
                unsigned nverts = (unsigned)draw_list->VtxBuffer.Size - pcmd->VtxOffset;
                g_dx9->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, (INT)(pcmd->VtxOffset + global_vtx_offset), 0, nverts, (UINT)(pcmd->IdxOffset + global_idx_offset), pcmd->ElemCount / 3);
            }
        }
        global_idx_offset += draw_list->IdxBuffer.Size;
        global_vtx_offset += draw_list->VtxBuffer.Size;
    }
}

#endif

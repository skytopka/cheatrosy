#pragma once
#include <d3d11.h>

// Load an image file (jpg/png) into a DX11 shader resource view via WIC.
// Caller owns the returned SRV and must Release() on shutdown.
// Returns nullptr on failure (file missing, decode error, device dead, etc.).
ID3D11ShaderResourceView* load_image_srv(ID3D11Device* dev, const wchar_t* path);

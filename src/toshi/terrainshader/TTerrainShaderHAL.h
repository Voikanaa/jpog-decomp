#pragma once

#include "toshi/render/TResource.h"

struct IDirect3DTexture8;

namespace Toshi
{

// The terrain shader on Direct3D 8 (TTerrainShaderD3D.dll), which also draws the sky and the water. So far only what
// the grass needs. Only for the x86 build.
class TTerrainShaderHAL : public TTerrainShader
{
public:
	// The colours of the terrain as a whole.
	IDirect3DTexture8* GetTerrainTexture();

private:
	unsigned char m_aUnknown30[0x1D4];
	IDirect3DTexture8* m_pLowEndTerrainTexture;
	unsigned char m_aUnknown208[0x130];
	IDirect3DTexture8* m_pTerrainTexture;
};

} // namespace Toshi

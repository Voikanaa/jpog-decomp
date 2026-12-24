#include "toshi/terrainshader/TTerrainShaderHAL.h"

namespace Toshi
{

IDirect3DTexture8* TTerrainShaderHAL::GetTerrainTexture()
{
	return IsHighEndTerrain() ? m_pTerrainTexture : m_pLowEndTerrainTexture;
}

} // namespace Toshi

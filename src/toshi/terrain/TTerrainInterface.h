#pragma once

#include "common/abi.h"

namespace Toshi
{

class TTerrainShader;

// The terrain engine (TTerrainInterface.dll). Declaration only: so far the level of detail and the heights.
class TTerrainInterface
{
public:
	// Our names; the original only has the type.
	enum TERRAINLOD
	{
		TERRAINLOD_LOW,
		TERRAINLOD_MEDIUM,
		TERRAINLOD_HIGH,
	};

	static TERRAINLOD TSTDCALL GetLODDetail();
	static void TSTDCALL SetLODDetail(TERRAINLOD lod);

	TTerrainShader* GetTerrainShader();
	// Of the surface as it is drawn at the section's level of detail. Up is negative.
	float GetLODHeight(float x, float z) const;
};

} // namespace Toshi

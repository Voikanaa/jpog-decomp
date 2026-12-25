#pragma once

#include "toshi/render/TTerrainMesh.h"

namespace jpog::test
{

// A terrain shader that does nothing.
class QuietTerrainShader : public Toshi::TTerrainShader
{
public:
	void RenderToTexture(Toshi::TTerrainMesh*, unsigned int, unsigned char*, unsigned char*, unsigned char*) override {}
	bool IsHighEndTerrain() override { return m_bHighEnd; }
	void Unknown69(float, float) override {}

	void Flush() override {}
	void Render(Toshi::TRenderPacket*) override {}
	void SetLightColours(Toshi::TVector3&, Toshi::TVector3&) override {}
	void SetGrassModulateScale(float) override {}
	void SetWaterHeight(float) override {}
	void SetDropletFreq(float) override {}
	void SetWindX(float) override {}
	void SetWindY(float) override {}
	void SetDropletMinMaxSize(float, float) override {}
	void SetSunTheta(float) override {}
	void SetSunIntensity(float) override {}
	void SetBetaRayMult(float) override {}
	void SetBetaMieMult(float) override {}
	void SetInscatteringMult(float) override {}
	void SetHG(float) override {}
	void SetReflectance(float) override {}
	void SetScatteringNear(float) override {}
	void SetScatteringFar(float) override {}
	float GetDropletFreq() override { return {}; }
	float GetWindX() override { return {}; }
	float GetWindY() override { return {}; }
	float GetDropletMinSize() override { return {}; }
	float GetDropletMaxSize() override { return {}; }
	float GetSunTheta() override { return {}; }
	float GetSunIntensity() override { return {}; }
	float GetBetaRayMult() override { return {}; }
	float GetBetaMieMult() override { return {}; }
	float GetInscatteringMult() override { return {}; }
	float GetHG() override { return {}; }
	float GetReflectance() override { return {}; }
	float GetScatteringNear() override { return {}; }
	float GetScatteringFar() override { return {}; }
	class Toshi::TSun* GetSun() override { return {}; }
	class Toshi::TAtmosphere* GetAtmosphere() override { return {}; }
	bool IsTerrainDetailPass() override { return {}; }
	bool IsHighEndWater() override { return {}; }
	void EnableHighEndTerrain(bool) override {}
	void EnableTerrainDetailPass(bool) override {}
	void EnableHighEndWater(bool) override {}
	bool IsCapableHighEndTerrain() override { return {}; }
	bool IsCapableTerrainDetailPass() override { return {}; }
	bool IsCapableHighEndWater() override { return {}; }
	bool IsCapableGrass() override { return {}; }
	void ClearEnvMap(unsigned int) override {}
	void SetSkySize(unsigned int, unsigned int, float, float) override {}
	void SetWaterSize(unsigned int, unsigned int, float, float) override {}
	class Toshi::TTerrainMaterial* CreateMaterial(const char*) override { return {}; }
	class Toshi::TTerrainMaterial* CreateDecalMaterial(const char*) override { return {}; }
	Toshi::TTerrainMesh* CreateMesh(const char*) override { return {}; }
	unsigned int GetNumRendPackets() override { return {}; }
	void EnableRenderEnvMap(bool) override {}

	bool m_bHighEnd = true;
};

} // namespace jpog::test

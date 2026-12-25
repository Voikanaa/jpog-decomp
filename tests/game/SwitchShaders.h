#pragma once

// Shaders of the terrain and the grass for tests of the options, which switch their parts on and off.

#include "render/FakeRenderer.h"
#include "terrain/QuietTerrainShader.h"

namespace jpog::test
{

// The terrain's shader with switches that work, as far as the graphics card can.
class SwitchTerrainShader : public QuietTerrainShader
{
public:
	SwitchTerrainShader() { m_bHighEnd = false; }
	bool IsTerrainDetailPass() override { return m_bDetail; }
	bool IsHighEndWater() override { return m_bWater; }
	void EnableHighEndTerrain(bool enable) override { m_bHighEnd = enable && s_bCapable; }
	void EnableTerrainDetailPass(bool enable) override { m_bDetail = enable; }
	void EnableHighEndWater(bool enable) override { m_bWater = enable && s_bCapable; }
	bool IsCapableHighEndTerrain() override { return s_bCapable; }
	bool IsCapableTerrainDetailPass() override { return true; }
	bool IsCapableHighEndWater() override { return s_bCapable; }

	static inline bool s_bCapable = true;

	bool m_bDetail = false;
	bool m_bWater = false;
};

class SwitchGrassShader : public Toshi::TGrassShader
{
public:
	void Flush() override {}
	void Render(Toshi::TRenderPacket*) override {}
	bool IsLightScattering() override { return {}; }
	void SetLightScattering(bool) override {}
	bool Create(Toshi::TTerrainInterface*) override { return true; }
	void ResetGrass(Toshi::TTerrainInterface*) override {}
	Toshi::TGrassMaterial* CreateMaterial(const char*) override { return {}; }
	Toshi::TGrassMesh* CreateMesh(const char*) override { return {}; }
	void SetSunTheta(float) override {}
	void SetSunIntensity(float) override {}
	void SetBetaRayMult(float) override {}
	void SetBetaMieMult(float) override {}
	void SetInscatteringMult(float) override {}
	void SetHG(float) override {}
	void SetReflectance(float) override {}
	float GetSunTheta() override { return {}; }
	float GetSunIntensity() override { return {}; }
	float GetBetaRayMult() override { return {}; }
	float GetBetaMieMult() override { return {}; }
	float GetInscatteringMult() override { return {}; }
	float GetHG() override { return {}; }
	float GetReflectance() override { return {}; }
	void SetAmbient(Toshi::TVector3&) override {}
	void SetSun(Toshi::TVector3&) override {}
	void SetAlphaNear(float) override {}
	void SetAlphaFar(float) override {}
	float GetAlphaNear() override { return {}; }
	float GetAlphaFar() override { return {}; }
	bool IsCapableGrass(Toshi::TTerrainShader* terrain) override { return terrain->IsHighEndTerrain(); }
	bool IsGrass() override { return m_bGrass; }
	void EnableGrass(bool enable) override { m_bGrass = enable; }

	bool m_bGrass = false;
};

// The options find them by the names of their classes.
inline void UseSwitchShaders()
{
	static FakeClass<SwitchTerrainShader> s_oTerrain("TTerrainShaderHAL", Toshi::TShader::m_sClass);
	static FakeClass<SwitchGrassShader> s_oGrass("TGrassShaderHAL", Toshi::TShader::m_sClass);
}

} // namespace jpog::test

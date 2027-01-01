#pragma once

// Shaders of the terrain and the grass for tests of the options, which switch their parts on and off.

#include "terrain/QuietTerrainShaders.h"

namespace jpog::test
{

// The terrain's shader with switches that work, as far as the graphics card can.
class SwitchTerrainShader : public QuietWholeTerrainShader
{
public:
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

class SwitchGrassShader : public QuietGrassShader
{
public:
	bool IsCapableGrass(Toshi::TTerrainShader* terrain) override { return terrain->IsHighEndTerrain(); }
	bool IsGrass() override { return m_bGrass; }
	void EnableGrass(bool enable) override { m_bGrass = enable; }

	bool m_bGrass = false;
};

// The options and the terrain find them by the names of their classes.
inline void UseSwitchShaders()
{
	static FakeClass<SwitchTerrainShader> s_oTerrain("TTerrainShaderHAL", Toshi::TShader::m_sClass);
	static FakeClass<SwitchGrassShader> s_oGrass("TGrassShaderHAL", Toshi::TShader::m_sClass);
	static FakeClass<QuietWaterShader> s_oWater("TWaterShaderHAL", Toshi::TShader::m_sClass);
}

} // namespace jpog::test

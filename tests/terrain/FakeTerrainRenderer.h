#pragma once

// Stand-ins for what draws the terrain. They log what they get.

#include "terrain/TerrainLog.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/render/TTerrainMesh.h"

#include <cstddef>

namespace jpog::test
{

inline constexpr std::size_t NUM_SECTION_VERTICES = 17 * 17;

class FakeTerrainRenderer : public Toshi::TRenderInterface
{
public:
	bool BeginScene() override
	{
		Log("BeginScene\n");
		return true;
	}
	bool EndScene() override
	{
		Log("EndScene\n");
		return true;
	}

	bool CreateDisplay(const DisplayParams*) override { return true; }
	bool DestroyDisplay() override { return true; }
	bool Update(float) override { return true; }
	Toshi::TRenderAdapter::Mode::Device* GetCurrentDevice() const override { return nullptr; }
	const DisplayParams* GetCurrentDisplayParams() const override { return nullptr; }
	Toshi::TRenderContext* CreateRenderContext() override { return nullptr; }
	Toshi::TRenderCapture* CreateCapture() override { return nullptr; }
	void DestroyCapture(Toshi::TRenderCapture*) override {}
	Toshi::TModel* CreateModel(const char*, bool) override { return nullptr; }
};

class FakeTerrainMesh : public Toshi::TTerrainMesh
{
public:
	bool Render() override { return true; }
	bool RenderDecal(Toshi::TTerrainDecal*) override { return true; }
	bool Allocate() override { return true; }
	void Deallocate() override {}
	bool Lock(LockBuffer* buffer) override
	{
		buffer->oVertices.apStreams[0] = m_auiVertices;
		return m_bCanLock;
	}
	void Unlock(unsigned short numVertices, unsigned short numIndices) override
	{
		LogBytes("Unlock", m_auiVertices, sizeof(m_auiVertices));
		Log("%u vertices, %u indices\n", numVertices, numIndices);
	}
	const Toshi::TVector3& GetPosition() const { return m_oPosition; }

	bool m_bCanLock = true;

private:
	unsigned int m_auiVertices[NUM_SECTION_VERTICES] = {};
};

class FakeTerrainShader : public Toshi::TTerrainShader
{
public:
	void RenderToTexture(Toshi::TTerrainMesh* mesh, unsigned int mask, unsigned char* types, unsigned char* strengths,
	                     unsigned char* lights) override
	{
		const Toshi::TVector3& position = static_cast<FakeTerrainMesh*>(mesh)->GetPosition();
		Log("RenderToTexture %a %a %a, mask %x\n", static_cast<double>(position.x), static_cast<double>(position.y),
		    static_cast<double>(position.z), mask);
		LogBytes("types", types, NUM_SECTION_VERTICES);
		LogBytes("strengths", strengths, NUM_SECTION_VERTICES);
		LogBytes("lights", lights, NUM_SECTION_VERTICES);
	}
	bool IsHighEndTerrain() override { return m_bHighEnd; }
	void Unknown69(float a, float b) override
	{
		LogValue("water depth", a);
		LogValue("water depth", b);
	}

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

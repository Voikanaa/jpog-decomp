#pragma once

// Stand-ins for the shaders of the terrain, its grass and its water that do nothing, and for what they make.

#include "render/FakeRenderer.h"
#include "terrain/QuietTerrainShader.h"
#include "toshi/render/TGrassMesh.h"
#include "toshi/render/TMaterial.h"

namespace jpog::test
{

class QuietTerrainMaterial : public Toshi::TTerrainMaterial
{
public:
	void SetUVMatrix(Toshi::TMatrix44*, int) override {}
};
inline FakeClass<QuietTerrainMaterial> s_oTerrainMaterialClass("TQuietTerrainMaterial", Toshi::TMaterial::m_sClass);

class QuietTerrainMesh : public Toshi::TTerrainMesh
{
public:
	bool Render() override { return true; }
	bool RenderDecal(Toshi::TTerrainDecal*) override { return true; }
	bool Allocate() override { return true; }
	void Deallocate() override {}
	bool Lock(LockBuffer* buffer) override
	{
		buffer->oVertices.apStreams[0] = s_afVertices;
		return true;
	}
	void Unlock(unsigned short, unsigned short) override {}

protected:
	static inline float s_afVertices[17 * 17 * 8]; // a bit more than the longest vertices need
};
inline FakeClass<QuietTerrainMesh> s_oTerrainMeshClass("TQuietTerrainMesh", Toshi::TMesh::m_sClass);

class QuietGrassMesh : public Toshi::TGrassMesh
{
public:
	bool Render() override { return true; }
	bool ComputeHeightStream() override { return true; }

protected:
	bool Allocate() override { return true; }
	void Deallocate() override {}
};
inline FakeClass<QuietGrassMesh> s_oGrassMeshClass("TQuietGrassMesh", Toshi::TMesh::m_sClass);

// A terrain shader that makes things.
class QuietWholeTerrainShader : public QuietTerrainShader
{
public:
	QuietWholeTerrainShader() { m_bHighEnd = false; } // has fewer meshes
	Toshi::TTerrainMaterial* CreateMaterial(const char* name) override
	{
		return static_cast<Toshi::TTerrainMaterial*>(
		    GetRenderer()->CreateResource(&s_oTerrainMaterialClass, name, this));
	}
	Toshi::TTerrainMesh* CreateMesh(const char* name) override
	{
		return static_cast<Toshi::TTerrainMesh*>(GetRenderer()->CreateResource(&s_oTerrainMeshClass, name, this));
	}
};

class QuietGrassShader : public Toshi::TGrassShader
{
public:
	bool Create(Toshi::TTerrainInterface* terrain) override
	{
		m_pTerrain = terrain;
		return TShader::Create();
	}
	void ResetGrass(Toshi::TTerrainInterface* terrain) override { m_pTerrain = terrain; }
	Toshi::TGrassMesh* CreateMesh(const char* name) override
	{
		return static_cast<Toshi::TGrassMesh*>(GetRenderer()->CreateResource(&s_oGrassMeshClass, name, this));
	}
	float GetAlphaFar() override { return {}; }
	bool IsGrass() override { return {}; }
	void Flush() override {}
	void Render(Toshi::TRenderPacket*) override {}
	bool IsLightScattering() override { return {}; }
	void SetLightScattering(bool) override {}
	Toshi::TGrassMaterial* CreateMaterial(const char*) override { return {}; }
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
	bool IsCapableGrass(Toshi::TTerrainShader*) override { return {}; }
	void EnableGrass(bool) override {}
};

class QuietWaterShader : public Toshi::TWaterShader
{
public:
	void Flush() override {}
	void Render(Toshi::TRenderPacket*) override {}
	bool Render() override { return {}; }
	Toshi::TWaterMaterial* CreateMaterial(const char*) override { return {}; }
	Toshi::TWaterMesh* CreateMesh(const char*) override { return {}; }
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
	void SetLightColours(Toshi::TVector3&, Toshi::TVector3&) override {}
};

} // namespace jpog::test

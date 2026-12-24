#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/render/TGrassMesh.h"
#include "toshi/render/TMaterial.h"
#include "toshi/renderd3d/TOrderTable.h"

struct IDirect3DVertexBuffer8;

// The grass on Direct3D 8 (TTerrainShaderD3D.dll). Only for the x86 build.
//
// Every mesh has 128 tufts at the same places, and each tuft is a cross of two pictures. "High-end" grass moves in the
// wind: all meshes share one vertex buffer, and only the heights are their own. Without it every mesh has its own
// vertices with random sizes and directions.
namespace Toshi
{

class TGrassShaderHAL;
class TIndexPoolResource;
class TRenderD3DInterface;
class TVertexPoolResource;

class TGrassMaterialHAL : public TGrassMaterial
{
public:
	TGrassMaterialHAL();
	TGrassMaterialHAL(const TGrassMaterialHAL& other);
	~TGrassMaterialHAL() override;

	TClass& GetClass() const override;
	void PreRender() override;
	void PostRender() override;

	TGrassShaderHAL* GetShader();
	TRenderD3DInterface* GetRenderer() const;

	static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(TGrassMaterialHAL, 0x4C);

class TGrassMeshHAL : public TGrassMesh
{
	friend class TGrassShaderHAL;

public:
	TGrassMeshHAL();
	TGrassMeshHAL(const TGrassMeshHAL& other);
	~TGrassMeshHAL() override;

	TClass& GetClass() const override;
	bool Render() override;
	bool ComputeHeightStream() override;

	TVector3& GetAverageWorldspaceCentre();
	IDirect3DVertexBuffer8* GetDynamicVertexBuffer();
	TGrassMaterialHAL* GetMaterial();
	TGrassShaderHAL* GetShader();

	static TClass m_sClass;

protected:
	bool Allocate() override;
	void Deallocate() override;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	TVector3 m_oAverageCentre;
	IDirect3DVertexBuffer8* m_pVertexBuffer = nullptr; // high-end: only the heights
};

JPOG_ASSERT_SIZE(TGrassMeshHAL, 0x5C);

class TGrassShaderHAL : public TGrassShader
{
public:
	TGrassShaderHAL();
	~TGrassShaderHAL() override;

	TClass& GetClass() const override;
	bool Validate() override;
	void Invalidate() override;
	bool OnLostDevice() override;
	bool OnResetDevice() override;
	void OnDestroy() override;
	void Flush() override;
	void Render(TRenderPacket* packet) override;

	bool IsLightScattering() override;
	void SetLightScattering(bool enable) override;
	bool Create(TTerrainInterface* terrain) override;
	using TGrassShader::Create;
	void ResetGrass(TTerrainInterface* terrain) override;
	TGrassMaterial* CreateMaterial(const char* name) override;
	TGrassMesh* CreateMesh(const char* name) override;

	// These and their getters have no effect: the shader takes the sun and the atmosphere of the render context.
	void SetSunTheta(float theta) override;
	void SetSunIntensity(float intensity) override;
	void SetBetaRayMult(float mult) override;
	void SetBetaMieMult(float mult) override;
	void SetInscatteringMult(float mult) override;
	void SetHG(float hg) override;
	void SetReflectance(float reflectance) override;
	float GetSunTheta() override;
	float GetSunIntensity() override;
	float GetBetaRayMult() override;
	float GetBetaMieMult() override;
	float GetInscatteringMult() override;
	float GetHG() override;
	float GetReflectance() override;
	void SetAmbient(TVector3& ambient) override; // no effect either
	void SetSun(TVector3& sun) override;

	// Between these distances the grass fades away.
	void SetAlphaNear(float distance) override;
	void SetAlphaFar(float distance) override;
	float GetAlphaNear() override;
	float GetAlphaFar() override;

	// Asks the shader of its own terrain if `terrain` is null.
	bool IsCapableGrass(TTerrainShader* terrain) override;
	bool IsGrass() override;
	void EnableGrass(bool enable) override;

	bool HighEndGrassCapable();
	bool HighEndGrassStatus();
	unsigned long GetVertexShaderHandle();
	unsigned long GetPixelShaderHandle();
	TOrderTable* GetOrderTable();
	TRenderD3DInterface* GetRenderer() const;
	TVector2* GetType1CentreArray();
	// `colour` gets how much light the air lets through.
	void SetTerrainScatteringConstantsGrass(TVector3& centre, TVector3& camera, float* colour);

	static const unsigned long SHADERDECL[]; // the layout of a vertex
	static const float TYPE1PATCHSIZEX;      // of a mesh, in elements of the terrain
	static const float TYPE1PATCHSIZEZ;
	static const float TYPE1GHEIGHT; // of a tuft
	static const float TYPE1GWIDTH;
	static const float TYPE1GWIDTHON2;
	static TClass m_sClass;

protected:
	// The buffers that all meshes share. (1 is the type of the grass; there are no others.)
	void CreateMeshType1();
	void DestroyMeshType1();
	void ValidateMeshType1();
	void InvalidateMeshType1();
	float QuickExp(float x); // exp(-x), roughly

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	TVector3 m_oCamera; // in world coordinates
	unsigned long m_uiVertexShader;
	unsigned long m_uiPixelShader;
	TOrderTable m_oOrderTable;
	TGrassMaterial* m_pMaterial = nullptr;
	TTextureResource* m_pTexture = nullptr;
	TVector3 m_oAmbient;
	TVector3 m_oSun;
	float m_fAlphaNear;
	float m_fAlphaFar;
	float m_fAlphaNear2; // squared
	float m_fAlphaFar2;
	float m_fOneOverAlphaRange;
	bool m_bGrass = true;
	bool m_bHighEndGrass = false;
	bool m_bLightScattering = true;
	TVertexPoolResource* m_pVertexPool = nullptr; // only for high-end grass
	TIndexPoolResource* m_pIndexPool = nullptr;
	TVector2* m_aCentres = nullptr; // of the tufts in a mesh
};

JPOG_ASSERT_SIZE(TGrassShaderHAL, 0xF0);

} // namespace Toshi

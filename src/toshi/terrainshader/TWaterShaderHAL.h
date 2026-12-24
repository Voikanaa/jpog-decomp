#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/math/TVector4.h"
#include "toshi/render/TMaterial.h"
#include "toshi/render/TWaterMesh.h"

// The water on Direct3D 8 (TTerrainShaderD3D.dll). Only for the x86 build.
//
// Most of it does nothing: the terrain shader draws the water, and the water shader only tells it when.
namespace Toshi
{

class TRenderD3DInterface;
class TWaterShaderHAL;

class TWaterMaterialHAL : public TWaterMaterial
{
public:
	TWaterMaterialHAL();
	TWaterMaterialHAL(const TWaterMaterialHAL& other);
	~TWaterMaterialHAL() override;

	TClass& GetClass() const override;
	void PreRender() override;
	void PostRender() override;

	TWaterShaderHAL* GetShader();

	static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(TWaterMaterialHAL, 0x4C);

class TWaterMeshHAL : public TWaterMesh
{
public:
	class TLockBuffer;

	TWaterMeshHAL();
	TWaterMeshHAL(const TWaterMeshHAL& other);
	~TWaterMeshHAL() override;

	TClass& GetClass() const override;
	bool Render() override;
	bool ComputeHeightStream() override;
	bool Allocate() override;
	void Deallocate() override;
	virtual bool Lock(TLockBuffer* buffer);
	virtual void Unlock(unsigned int numVertices, unsigned int numIndices);

	TVector4& GetAverageWorldspaceCentre();
	TWaterMaterialHAL* GetMaterial();
	TWaterShaderHAL* GetShader();

	static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	TVector4 m_oAverageCentre; // nothing sets these
	int m_aiUnknown5C[4];
};

JPOG_ASSERT_SIZE(TWaterMeshHAL, 0x6C);

class TWaterShaderHAL : public TWaterShader
{
public:
	TWaterShaderHAL();
	TWaterShaderHAL(const TWaterShaderHAL& other);
	~TWaterShaderHAL() override;

	TClass& GetClass() const override;
	bool Validate() override;
	void Invalidate() override;
	void OnDestroy() override;
	void Flush() override;
	void Render(TRenderPacket* packet) override;

	bool Create(TTerrainInterface* terrain) override;
	using TWaterShader::Create;
	TWaterMaterial* CreateMaterial(const char* name) override; // always null
	TWaterMesh* CreateMesh(const char* name) override;
	bool Render() override;

	// These and their getters have no effect: the terrain shader takes the sun and the atmosphere of the render
	// context.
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
	void SetAmbient(TVector3& ambient) override;
	void SetSun(TVector3& sun) override;
	void SetLightColours(TVector3& sun, TVector3& ambient) override;

	TRenderD3DInterface* GetRenderer() const;

	static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(TWaterShaderHAL, 0x58);

} // namespace Toshi

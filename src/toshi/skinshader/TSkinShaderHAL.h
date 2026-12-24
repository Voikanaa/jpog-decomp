#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/render/TMaterial.h"
#include "toshi/render/TSkinMesh.h"
#include "toshi/renderd3d/TOrderTable.h"

struct IDirect3DDevice8;
struct IDirect3DVertexBuffer8;

namespace jpog
{

// Vertices that the processor has moved with their bones.
class TSkinnedVertices : public Toshi::TNodeList<TSkinnedVertices>::TNode
{
public:
	explicit TSkinnedVertices(IDirect3DDevice8* device);
	~TSkinnedVertices();
	TSkinnedVertices(const TSkinnedVertices&) = delete;
	TSkinnedVertices& operator=(const TSkinnedVertices&) = delete;

	IDirect3DVertexBuffer8* m_pBuffer = nullptr;
};

JPOG_ASSERT_SIZE(TSkinnedVertices, 0x10);

} // namespace jpog

// The skin shader on Direct3D 8 (TSkinShaderD3D.dll), which draws the models. Only for the x86 build.
namespace Toshi
{

class TRenderD3DInterface;
class TSkinShaderHAL;

class TSkinMaterialHAL : public TSkinMaterial
{
	friend class TSkinMeshHAL;
	friend class TSkinShaderHAL;

public:
	TSkinMaterialHAL();
	TSkinMaterialHAL(const TSkinMaterialHAL& other);
	~TSkinMaterialHAL() override;

	TClass& GetClass() const override;
	void PreRender() override;
	void PostRender() override;
	void InitAlphaMaterial() override;

	TSkinShaderHAL* GetShader();
	TRenderD3DInterface* GetRenderer() const;

	static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	TSkinMaterialHAL* m_pAlphaMaterial = nullptr; // for models that fade; the same but blended
};

JPOG_ASSERT_SIZE(TSkinMaterialHAL, 0x58);

class TSkinMeshHAL : public TSkinMesh
{
public:
	TSkinMeshHAL();
	TSkinMeshHAL(const TSkinMeshHAL& other);
	~TSkinMeshHAL() override;

	TClass& GetClass() const override;
	bool Render() override;

	TSkinMaterialHAL* GetMaterial();
	TSkinShaderHAL* GetShader();

	static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(TSkinMeshHAL, 0x4C);

// "High-end skinning" is a vertex shader; without it the processor moves the vertices.
class TSkinShaderHAL : public TSkinShader
{
public:
	TSkinShaderHAL();
	~TSkinShaderHAL() override;

	TClass& GetClass() const override;
	bool Create() override;
	bool Validate() override;
	void Invalidate() override;
	bool OnLostDevice() override;
	bool OnResetDevice() override;
	void OnDestroy() override;
	void Flush() override;
	void Render(TRenderPacket* packet) override;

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

	// For the reflections of water: mirrored, and without what is under the water.
	void EnableRenderEnvMap(bool enable) override;
	bool IsEnableRenderEnvMap() override;
	bool IsHighEndSkinning() override;
	void EnableHighEndSkinning(bool enable) override; // and light scattering, as far as the graphics card can
	bool IsCapableHighEndSkinning() override;
	bool IsLightScattering() override;
	void SetLightScattering(bool enable) override;
	bool IsCapableScattering() override;
	bool IsAlphaBlendMaterial() override;
	void SetAlphaBlendMaterial(bool enable) override; // for the materials that are created from now on
	TSkinMaterial* CreateMaterial(const char* name) override;
	TSkinMesh* CreateMesh(const char* name) override;
	unsigned int SetTextureStages(int stage0, int stage1, int stage2, int stage3) override;
	unsigned int SetTextureAlphas(unsigned char alpha0, unsigned char alpha1, unsigned char alpha2,
	                              unsigned char alpha3) override;
	void SetTextureAlphasDirect(unsigned int alphas) override;

	unsigned long GetVertexShaderHandle();
	unsigned long GetPixelShaderHandle();
	void SetCurAlphaRef(unsigned long alphaRef);
	TOrderTable* GetOrderTable();
	TRenderD3DInterface* GetRenderer() const;

	static const unsigned long SHADERDECL[]; // the layout of a vertex
	static TClass m_sClass;

protected:
	float QuickExp(float x); // exp(-x), roughly

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void SetTerrainScatteringConstantsSkin(IDirect3DDevice8* device, TVector3& model, TVector3& camera);
	void GetBlendMinMax();
	void CheckForSSE();
	void CheckForSSE2();
	// The original has them in SSE. Nothing calls them.
	void SSETransformVector(TVector3& result, const TMatrix44& matrix, const TVector3& vec);
	void SSERotateVector(TVector3& result, const TMatrix44& matrix, const TVector3& vec);
	void TSTDCALL SSETransformAndRotateVector(TVector3& position, TVector3& normal, const TMatrix44& matrix,
	                                          const TVector3& fromPosition, const TVector3& fromNormal);

	TNodeList<jpog::TSkinnedVertices> m_oSkinnedVertices; // the one that was used last is at the end
	unsigned long m_uiEnvMapPixelShader;
	unsigned long m_uiVertexShader;
	unsigned long m_uiScatteringPixelShader;
	unsigned long m_uiScatteringEnvMapPixelShader;
	unsigned long m_uiScatteringVertexShader;
	unsigned long m_uiCurAlphaRef = 0x80; // the material's
	bool m_bRenderEnvMap = false;
	TOrderTable m_oOrderTable;
	bool m_bHighEndSkinning = true;
	bool m_bLightScattering = true;
	bool m_bAlphaBlendMaterial = false;
	float m_fBlendMin = 0.0f; // of the second texture
	float m_fBlendMax = 1.0f;
	bool m_bSSE = false;
	bool m_bSSE2 = false;
};

JPOG_ASSERT_SIZE(TSkinShaderHAL, 0xC0);

} // namespace Toshi

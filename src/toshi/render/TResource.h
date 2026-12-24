#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TNodeTree.h"
#include "toshi/kernel/math/TVector3.h"

namespace Toshi
{

class TRenderInterface;
class TRenderPacket;
class TTerrainInterface;
class TTerrainShader;

// A renderer resource (TRenderInterface.dll): a node of the renderer's resource tree, which is
// also the render order of shaders. TRenderInterface creates and deletes them.
class TResource : public TObject, public TNodeTree<TResource>::TNode
{
	friend class TRenderInterface;

public:
	using RecurseCallback = bool(TSTDCALL*)(TResource* resource, void* data);

	TResource();
	TResource(const TResource& other);

	TClass& GetClass() const override;
	virtual bool Create();
	// Fails once the resource is dying.
	virtual bool Validate();
	virtual void Invalidate();
	// Marks the resource and its children as dying; TRenderInterface::FlushDyingResources deletes them.
	virtual void DestroyResource();
	virtual bool OnLostDevice();
	virtual bool OnResetDevice();

	bool IsCreated();
	bool IsValid(); // created and validated
	bool IsDying();
	bool IsSceneObject();
	void MarkAsSceneObject();

	TRenderInterface* GetRenderer() const;
	unsigned int GetUId() const;
	const char* GetName() const;
	// Null names it after its number. Longer names are cut to 14 characters; the original writes on
	// over the resource's other members.
	void SetName(const char* name);

	TResource* Next() const;   // the next sibling; the last one's is the first
	TResource* Child() const;  // the first child
	TResource* Parent() const; // null at the top level
	// Moves the resource to the end of the children of `parent`, or to the top level if that is null.
	void SetParent(TResource* parent);
	// Calls `callback` for `start` and everything below it, or for the whole tree if that is null,
	// until it returns false.
	void RecurseSimple(RecurseCallback callback, TResource* start, void* data);

	const char* GetDebugInfo(); // both always empty
	const char* GetDebugDyingInfo();

	TRENDER_DATA static TClass m_sClass;

protected:
	~TResource() override;
	virtual void OnDestroy();

private:
	enum : unsigned char // our names
	{
		FLAG_VALID = 0x01,
		FLAG_CREATED = 0x02,
		FLAG_DYING = 0x04,
		FLAG_IN_PLACE = 0x08, // in memory that isn't ours to free
		FLAG_DESTRUCTED = 0x10,
		FLAG_SCENE_OBJECT = 0x20,
	};

	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	TRenderInterface* m_pRenderer;
	char m_szName[15];
	unsigned char m_uiFlags;
	unsigned int m_uiUId;
};

JPOG_ASSERT_SIZE(TResource, 0x30);

// An empty resource, used as a parent (TRenderInterface.dll).
class TNullResource : public TResource
{
public:
	TNullResource();
	TNullResource(const TNullResource& other);
	~TNullResource() override;

	TClass& GetClass() const override;

	TRENDER_DATA static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

// A shader resource (TRenderInterface.dll).
class TShader : public TResource
{
public:
	TShader();
	TShader(const TShader& other);
	~TShader() override;

	TClass& GetClass() const override;
	virtual void Flush();
	virtual void Render(TRenderPacket* packet) = 0;

	TRENDER_DATA static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

// The terrain shader (TTerrainShaderHAL in TTerrainShaderD3D.dll). The engine defines the
// interface inline; the slots follow TTerrainShaderHAL's vtable up to the last one we use.
// UnknownN slots have no name in the original.
class TTerrainShader : public TShader
{
public:
	virtual void Unknown12() = 0;
	virtual void Unknown13() = 0;
	virtual void Unknown14() = 0;
	virtual void SetLightColours(class TVector3& ambient, class TVector3& sun) = 0;
	virtual void SetGrassModulateScale(float scale) = 0;
	virtual void SetWaterHeight(float height) = 0;
	virtual void RenderToTexture(class TTerrainMesh* mesh, unsigned int size, unsigned char* a, unsigned char* b,
	                             unsigned char* c) = 0;
	virtual void SetDropletFreq(float frequency) = 0;
	virtual void Unknown20() = 0;
	virtual void SetWindX(float x) = 0;
	virtual void SetWindY(float y) = 0;
	virtual void SetDropletMinMaxSize(float min, float max) = 0;
	virtual void SetSunTheta(float theta) = 0;
	virtual void SetSunIntensity(float intensity) = 0;
	virtual void SetBetaRayMult(float mult) = 0;
	virtual void SetBetaMieMult(float mult) = 0;
	virtual void SetInscatteringMult(float mult) = 0;
	virtual void SetHG(float hg) = 0;
	virtual void SetReflectance(float reflectance) = 0;
	virtual void SetScatteringNear(float distance) = 0;
	virtual void SetScatteringFar(float distance) = 0;
	virtual float GetDropletFreq() = 0;
	virtual void Unknown34() = 0;
	virtual float GetWindX() = 0;
	virtual float GetWindY() = 0;
	virtual float GetDropletMinSize() = 0;
	virtual float GetDropletMaxSize() = 0;
	virtual float GetSunTheta() = 0;
	virtual float GetSunIntensity() = 0;
	virtual float GetBetaRayMult() = 0;
	virtual float GetBetaMieMult() = 0;
	virtual float GetInscatteringMult() = 0;
	virtual float GetHG() = 0;
	virtual float GetReflectance() = 0;
	virtual float GetScatteringNear() = 0;
	virtual float GetScatteringFar() = 0;
	virtual class TSun* GetSun() = 0;
	virtual class TAtmosphere* GetAtmosphere() = 0;
	virtual void Unknown50() = 0;
	virtual bool IsHighEndTerrain() = 0;
	virtual bool IsTerrainDetailPass() = 0;
	virtual bool IsHighEndWater() = 0;
	virtual void EnableHighEndTerrain(bool enable) = 0;
	virtual void EnableTerrainDetailPass(bool enable) = 0;
	virtual void EnableHighEndWater(bool enable) = 0;
	virtual bool IsCapableHighEndTerrain() = 0;
	virtual bool IsCapableTerrainDetailPass() = 0;
	virtual bool IsCapableHighEndWater() = 0;
	virtual bool IsCapableGrass() = 0;
	virtual void ClearEnvMap(unsigned int colour) = 0;
	virtual void SetSkySize(unsigned int width, unsigned int height, float a, float b) = 0;
	virtual void SetWaterSize(unsigned int width, unsigned int height, float a, float b) = 0;
	virtual void Unknown64() = 0;
	virtual void Unknown65() = 0;
	virtual void Unknown66() = 0;
	virtual void Unknown67() = 0;
	virtual void Unknown68() = 0;
	virtual void Unknown69() = 0;
	virtual void Unknown70() = 0;
	virtual void Unknown71() = 0;
	virtual class TTerrainMaterial* CreateMaterial(const char* name) = 0;
	virtual class TTerrainMaterial* CreateDecalMaterial(const char* name) = 0;
};

// The grass shader (TGrassShaderHAL in TTerrainShaderD3D.dll); slots as TGrassShaderHAL's.
class TGrassShader : public TShader
{
public:
	virtual bool IsLightScattering() = 0;
	virtual void SetLightScattering(bool enable) = 0;
	virtual bool Create(TTerrainInterface* terrain) = 0;
	virtual void ResetGrass(TTerrainInterface* terrain) = 0;
	virtual class TGrassMaterial* CreateMaterial(const char* name) = 0;
	virtual class TGrassMesh* CreateMesh(const char* name) = 0;
	virtual void SetSunTheta(float theta) = 0;
	virtual void SetSunIntensity(float intensity) = 0;
	virtual void SetBetaRayMult(float mult) = 0;
	virtual void SetBetaMieMult(float mult) = 0;
	virtual void SetInscatteringMult(float mult) = 0;
	virtual void SetHG(float hg) = 0;
	virtual void SetReflectance(float reflectance) = 0;
	virtual float GetSunTheta() = 0;
	virtual float GetSunIntensity() = 0;
	virtual float GetBetaRayMult() = 0;
	virtual float GetBetaMieMult() = 0;
	virtual float GetInscatteringMult() = 0;
	virtual float GetHG() = 0;
	virtual float GetReflectance() = 0;
	virtual void SetAmbient(class TVector3& ambient) = 0;
	virtual void SetSun(class TVector3& sun) = 0;
	virtual void SetAlphaNear(float alpha) = 0;
	virtual void SetAlphaFar(float alpha) = 0;
	virtual float GetAlphaNear() = 0;
	virtual float GetAlphaFar() = 0;
	virtual bool IsCapableGrass(TTerrainShader* terrain) = 0;
	virtual bool IsGrass() = 0;
	virtual void EnableGrass(bool enable) = 0;

	TTerrainInterface* GetTerrain() const { return m_pTerrain; }
	using TResource::Create;

protected:
	class TVertexFactoryResource* m_pVertexFactory = nullptr;
	void* m_pUnknown34 = nullptr;
	int m_iUnknown38 = 0;
	class TIndexFactoryResource* m_pIndexFactory = nullptr;
	TTerrainInterface* m_pTerrain = nullptr;
	TVector3 m_oWind = TVector3(1.0f, 0.0f, 0.0f); // how far it moves the grass
	float m_fUnknown50 = 0.35f;
	float m_fUnknown54 = 0.0f;
};

JPOG_ASSERT_SIZE(TGrassShader, 0x58);

// The system shader (TSysShaderHAL in TSysShaderD3D.dll); slots as TSysShaderHAL's.
class TSysShader : public TShader
{
public:
	virtual bool IsLightScattering() = 0;
	virtual void SetLightScattering(bool enable) = 0;
	virtual class TSysMaterial* CreateMaterial(const char* name) = 0;
	virtual class TSysMesh* CreateMesh(const char* name) = 0;
};

// The skin shader (TSkinShaderHAL in TSkinShaderD3D.dll); slots as TSkinShaderHAL's.
class TSkinShader : public TShader
{
	friend class TGFXFileInstanceObject;

public:
	TSkinShader()
	    : m_uiTextureStages(0), m_uiTextureAlphas(128), m_fAlpha(1.0f), m_fSecondAlpha(0.0f), m_fUnknown40(0.5f)
	{
	}

	float GetAlpha() const { return m_fAlpha; }
	float GetSecondAlpha() const { return m_fSecondAlpha; }

	virtual void SetSunTheta(float theta) = 0;
	virtual void SetSunIntensity(float intensity) = 0;
	virtual void SetBetaRayMult(float mult) = 0;
	virtual void SetBetaMieMult(float mult) = 0;
	virtual void SetInscatteringMult(float mult) = 0;
	virtual void SetHG(float hg) = 0;
	virtual void SetReflectance(float reflectance) = 0;
	virtual float GetSunTheta() = 0;
	virtual float GetSunIntensity() = 0;
	virtual float GetBetaRayMult() = 0;
	virtual float GetBetaMieMult() = 0;
	virtual float GetInscatteringMult() = 0;
	virtual float GetHG() = 0;
	virtual float GetReflectance() = 0;
	virtual void EnableRenderEnvMap(bool enable) = 0;
	virtual bool IsHighEndSkinning() = 0;
	virtual void EnableHighEndSkinning(bool enable) = 0;
	virtual bool IsCapableHighEndSkinning() = 0;
	virtual bool IsLightScattering() = 0;
	virtual void SetLightScattering(bool enable) = 0;
	virtual bool IsAlphaBlendMaterial() = 0;
	virtual void SetAlphaBlendMaterial(bool enable) = 0;
	virtual class TSkinMaterial* CreateMaterial(const char* name) = 0;
	virtual class TSkinMesh* CreateMesh(const char* name) = 0;
	// Which texture of the material each stage uses, or -1. Returns the new value.
	virtual unsigned int SetTextureStages(int stage0, int stage1, int stage2, int stage3) = 0;
	// How strong each stage is, from 0 to 128. Returns the value for SetTextureAlphasDirect.
	virtual unsigned int SetTextureAlphas(unsigned char alpha0, unsigned char alpha1, unsigned char alpha2,
	                                      unsigned char alpha3) = 0;
	virtual void SetTextureAlphasDirect(unsigned int alphas) = 0;
	virtual bool IsCapableScattering() = 0;
	virtual bool IsEnableRenderEnvMap() = 0;

protected:
	unsigned int m_uiTextureStages; // a byte for each stage
	unsigned int m_uiTextureAlphas;
	float m_fAlpha;       // of the whole model
	float m_fSecondAlpha; // of the second texture
	float m_fUnknown40;
};

JPOG_ASSERT_SIZE(TSkinShader, 0x44);

} // namespace Toshi

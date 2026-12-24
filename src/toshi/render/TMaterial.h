#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/render/TResource.h"

namespace Toshi
{

class TMatrix44;
class TRegMaterial;
class TTextureResource;

// What a mesh is drawn with (TRenderInterface.dll); each shader has its own kind.
class TMaterial : public TResource
{
public:
	TMaterial();
	TMaterial(const TMaterial& other);
	~TMaterial() override;

	TClass& GetClass() const override;
	virtual void PreRender();
	virtual void PostRender();

	unsigned int GetFlags();
	void SetFlags(unsigned int flags);
	void SetFlag(unsigned int flag, bool set);
	unsigned int GetNumTextures() const;
	void SetNumTextures(unsigned int count);
	// Its entry in the render context's list of registered materials.
	TRegMaterial* GetRegMaterial();
	void SetRegMaterial(TRegMaterial* regMaterial);
	TShader* GetShader();

	TRENDER_DATA static TClass m_sClass;

protected:
	void SetShader(TShader* shader);

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	unsigned int m_uiFlags;
	TShader* m_pShader;
	TRegMaterial* m_pRegMaterial;
	unsigned int m_uiNumTextures;
};

JPOG_ASSERT_SIZE(TMaterial, 0x40);

// The shaders' materials. The engine defines them inline; TSkinMaterialHAL (TSkinShaderD3D.dll) and
// the like implement them. SetBlendMode is our name, as the slots have none.
class TSkinMaterial : public TMaterial
{
public:
	static constexpr unsigned int FLAG_BLENDED = 0x2; // drawn after everything opaque

	virtual bool Create(int blendMode)
	{
		SetBlendMode(blendMode);
		return TMaterial::Create();
	}
	virtual void SetBlendMode(int mode) // only whether it is 0 matters
	{
		m_iBlendMode = mode;
		SetFlag(FLAG_BLENDED, mode != 0);
	}
	virtual void InitAlphaMaterial() = 0; // after everything else is set
	using TMaterial::Create;
	using TMaterial::SetShader;

	TTextureResource* m_apTextures[4] = {};
	int m_iBlendMode = 0;
};

JPOG_ASSERT_SIZE(TSkinMaterial, 0x54);

class TSysMaterial : public TMaterial
{
public:
	virtual bool Create(int) { return TMaterial::Create(); } // the blend mode, which it ignores
	virtual void SetBlendMode(int mode) { m_iBlendMode = mode; }
	using TMaterial::Create;
	using TMaterial::SetShader;

	TTextureResource* m_apTextures[4] = {};
	int m_iBlendMode = 0;
	float m_afColour[4] = {1.0f, 1.0f, 1.0f, 1.0f};
};

JPOG_ASSERT_SIZE(TSysMaterial, 0x64);

class TTerrainMaterial : public TMaterial
{
public:
	virtual void SetUVMatrix(TMatrix44* matrix, int stage) = 0;
	using TMaterial::SetShader;

	TTextureResource* m_apTextures[3];
};

class TGrassMaterial : public TMaterial
{
public:
	virtual void SetUVMatrix(TMatrix44* matrix) { m_pUVMatrix = matrix; } // our name; nothing uses it
	using TMaterial::SetShader;

	TTextureResource* m_pTexture = nullptr;
	int m_iUnknown44 = 0;
	TMatrix44* m_pUVMatrix = nullptr;
};

JPOG_ASSERT_SIZE(TGrassMaterial, 0x4C);

class TWaterMaterial : public TMaterial
{
public:
	virtual void SetUVMatrix(TMatrix44* matrix) { m_pUVMatrix = matrix; } // our name; nothing uses it
	using TMaterial::SetShader;

	TTextureResource* m_pTexture = nullptr;
	int m_iUnknown44 = 0;
	TMatrix44* m_pUVMatrix = nullptr;
};

JPOG_ASSERT_SIZE(TWaterMaterial, 0x4C);

} // namespace Toshi

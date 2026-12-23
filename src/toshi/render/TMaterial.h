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
// the like implement them. SetBlendMode and GetBlendMode are our names, as the slots have none.
class TSkinMaterial : public TMaterial
{
public:
	virtual void SetBlendMode(int mode) = 0;
	virtual int GetBlendMode() = 0;
	virtual void InitAlphaMaterial() = 0;

	TTextureResource* m_apTextures[4];
};

class TSysMaterial : public TMaterial
{
public:
	virtual void SetBlendMode(int mode) = 0;
	virtual int GetBlendMode() = 0;

	TTextureResource* m_apTextures[4];
};

class TTerrainMaterial : public TMaterial
{
public:
	virtual void SetUVMatrix(TMatrix44* matrix, int stage) = 0;

	TTextureResource* m_apTextures[3];
};

} // namespace Toshi

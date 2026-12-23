#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/render/TMaterial.h"
#include "toshi/render/TMesh.h"
#include "toshi/render/TResource.h"

// Draws single coloured lines (TLineShaderD3D.dll). It only uses the renderer's interface, so it is portable.
namespace Toshi
{

class TLineMaterialHAL;
class TLineShader;
class TLineShaderHAL;
class TRenderD3DInterface;
class TVector3;

class TLineMaterial : public TMaterial
{
public:
	TLineMaterial(const TLineMaterial& other);
	~TLineMaterial() override;

	TClass& GetClass() const override;

	TLineShader* GetShader();
	void SetShader(TLineShader* shader);

	static TClass m_sClass;

protected:
	TLineMaterial();

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

class TLineMesh : public TMesh
{
public:
	TLineMesh(const TLineMesh& other);
	~TLineMesh() override;

	TClass& GetClass() const override;

	TLineMaterial* GetMaterial();
	void SetMaterial(TLineMaterial* material);
	TLineShader* GetShader();
	void SetShader(TLineShader* shader);

	static TClass m_sClass;

protected:
	TLineMesh();
	bool Render() override; // does nothing

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

class TLineShader : public TShader
{
public:
	TLineShader();
	TLineShader(const TLineShader& other);
	~TLineShader() override;

	TClass& GetClass() const override;
	bool Create() override;
	virtual TLineMaterial* CreateMaterial(const char* name) = 0;
	virtual TLineMesh* CreateMesh(const char* name) = 0;
	// The colours are ARGB.
	virtual void RenderLine(TVector3& from, TVector3& to, unsigned int fromColour, unsigned int toColour) = 0;

	static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

// The classes the renderer creates by name.
class TLineMaterialHAL : public TLineMaterial
{
public:
	TLineMaterialHAL();
	TLineMaterialHAL(const TLineMaterialHAL& other);
	~TLineMaterialHAL() override;

	TClass& GetClass() const override;

	TLineShaderHAL* GetShader();

	static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(TLineMaterialHAL, 0x40);

class TLineMeshHAL : public TLineMesh
{
public:
	TLineMeshHAL();
	TLineMeshHAL(const TLineMeshHAL& other);
	~TLineMeshHAL() override;

	TClass& GetClass() const override;

	TLineMaterialHAL* GetMaterial();

	static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(TLineMeshHAL, 0x38);

class TLineShaderHAL : public TLineShader
{
public:
	TLineShaderHAL();
	TLineShaderHAL(const TLineShaderHAL& other);
	~TLineShaderHAL() override;

	TClass& GetClass() const override;
	bool Create() override;
	bool Validate() override;   // always true
	void Invalidate() override; // does nothing
	void OnDestroy() override;
	void Render(TRenderPacket* packet) override; // does nothing
	// Both return null: the shader has neither. Lines are drawn at once.
	TLineMaterial* CreateMaterial(const char* name) override;
	TLineMesh* CreateMesh(const char* name) override;
	void RenderLine(TVector3& from, TVector3& to, unsigned int fromColour, unsigned int toColour) override;

	TRenderD3DInterface* GetRenderer() const;

	static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(TLineShaderHAL, 0x30);

} // namespace Toshi

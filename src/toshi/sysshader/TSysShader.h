#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/render/TMaterial.h"
#include "toshi/render/TResource.h"
#include "toshi/render/TSysMesh.h"
#include "toshi/renderd3d/TOrderTable.h"

// Draws simple meshes with one texture (TSysShaderD3D.dll, the system shader). Only for the x86 build, as it uses
// Direct3D 8. With "high end" on, vertex shaders do it; "light scattering" adds the haze of the distance.
namespace Toshi
{

class TRenderD3DInterface;
class TSysShaderHAL;

class TSysMaterialHAL : public TSysMaterial
{
public:
	enum BlendMode : int // our names
	{
		BLENDMODE_NONE, // writes the depth too
		BLENDMODE_ALPHA,
		BLENDMODE_SUBTRACT,
		BLENDMODE_ADD,
	};
	static constexpr unsigned int FLAG_TWO_SIDED = 0x1;

	TSysMaterialHAL();
	TSysMaterialHAL(const TSysMaterialHAL& other);
	~TSysMaterialHAL() override;

	TClass& GetClass() const override;
	void PreRender() override;
	void PostRender() override;

	TSysShaderHAL* GetShader();
	TRenderD3DInterface* GetRenderer() const;

	static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(TSysMaterialHAL, 0x64);

class TSysMeshHAL : public TSysMesh
{
public:
	TSysMeshHAL();
	TSysMeshHAL(const TSysMeshHAL& other);
	~TSysMeshHAL() override;

	TClass& GetClass() const override;
	bool Render() override;
	void SetZBias(int bias) override;

	unsigned long GetZBias();
	TSysMaterialHAL* GetMaterial();
	TSysShaderHAL* GetShader();

	static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	unsigned long m_uiZBias;
};

JPOG_ASSERT_SIZE(TSysMeshHAL, 0x58);

class TSysShaderHAL : public TSysShader
{
public:
	TSysShaderHAL();
	~TSysShaderHAL() override;

	TClass& GetClass() const override;
	bool Create() override;
	bool Validate() override; // makes the vertex and pixel shaders
	void Invalidate() override;
	bool OnLostDevice() override;
	bool OnResetDevice() override;
	void OnDestroy() override;
	void Flush() override;
	void Render(TRenderPacket* packet) override;
	bool IsLightScattering() override;
	void SetLightScattering(bool enable) override;
	TSysMaterial* CreateMaterial(const char* name) override;
	TSysMesh* CreateMesh(const char* name) override;

	void EnableHighEnd(bool enable); // and light scattering
	bool IsCapableHighEnd();
	bool IsCapableLightScattering();
	void SetVertexShaderScatteringConstants();

	unsigned long GetVertexShaderHandle();
	TOrderTable* GetOrderTable();
	TRenderD3DInterface* GetRenderer() const;

	static const unsigned long SHADERDECL[]; // the layout of a vertex
	static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	TTerrainShader* GetTerrainShader();

	unsigned long m_uiVertexShader;
	unsigned long m_uiScatteringPixelShader;
	unsigned long m_uiScatteringVertexShader;
	bool m_bHighEnd;
	bool m_bLightScattering;
	TOrderTable m_oOrderTable;
	TTerrainShader* m_pTerrainShader;
};

JPOG_ASSERT_SIZE(TSysShaderHAL, 0x84);

} // namespace Toshi

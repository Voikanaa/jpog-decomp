#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/render/TSpriteShader.h"
#include "toshi/renderd3d/TOrderTable.h"

// The sprite shader on Direct3D 8 (TSpriteShaderD3D.dll). Only for the x86 build.
namespace Toshi
{

class TRenderD3DInterface;
class TSpriteShaderHAL;

class TSpriteMaterialHAL : public TSpriteMaterial
{
public:
	TSpriteMaterialHAL();
	TSpriteMaterialHAL(const TSpriteMaterialHAL& other);
	~TSpriteMaterialHAL() override;

	TClass& GetClass() const override;
	void PreRender() override;
	void PostRender() override;

	TSpriteShaderHAL* GetShader();
	TRenderD3DInterface* GetRenderer() const;

	static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(TSpriteMaterialHAL, 0x4C);

class TSpriteMeshHAL : public TSpriteMesh
{
public:
	TSpriteMeshHAL();
	TSpriteMeshHAL(const TSpriteMeshHAL& other);
	~TSpriteMeshHAL() override;

	TClass& GetClass() const override;
	bool Render() override;
	bool Create(unsigned int flags, unsigned short maxVertices, unsigned short maxIndices) override;
	using TSpriteMesh::Create;

	TSpriteMaterialHAL* GetMaterial();
	TSpriteShaderHAL* GetShader();

	static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(TSpriteMeshHAL, 0x6C);

// Draws the meshes in the order they came, unlike TOrderTable.
class TSpriteShaderOrderTable
{
public:
	TSpriteShaderOrderTable(TSpriteShaderHAL* shader, unsigned int maxMaterials, unsigned int maxPackets);
	~TSpriteShaderOrderTable();
	TSpriteShaderOrderTable(const TSpriteShaderOrderTable&) = delete;
	TSpriteShaderOrderTable& operator=(const TSpriteShaderOrderTable&) = delete;

	void Render();
	TRenderPacket* AllocRenderPacket(); // null if it is full

	TSpriteShaderHAL* GetShader();
	unsigned int GetNumRendPackets();
	unsigned int GetMaxRendPackets();

private:
	TSpriteShaderHAL* m_pShader;
	unsigned int m_uiMaxRendPackets;
	unsigned int m_uiNumRendPackets = 0;
	TRenderPacket* m_pRenderPackets;
};

JPOG_ASSERT_SIZE(TSpriteShaderOrderTable, 0x10);

class TSpriteShaderHAL : public TSpriteShader
{
public:
	struct BatchHandle;

	TSpriteShaderHAL();
	~TSpriteShaderHAL() override;

	TClass& GetClass() const override;
	bool Create() override;
	bool Validate() override;
	void Invalidate() override;
	bool OnLostDevice() override; // gives the vertices and indices up
	bool OnResetDevice() override;
	void OnDestroy() override;
	void Flush() override;
	void Render(TRenderPacket* packet) override;

	TSpriteMaterial* CreateMaterial(const char* name) override;
	TSpriteMesh* CreateMesh(const char* name) override;
	TSpriteMesh* CreateMesh(int count, int& size) override;
	void SetMaterial(TSpriteMaterial* material) override;
	void SetColour(const TGUIColour& colour) override;
	void SetFont(TGUIFont* font) override;
	void RenderRectangle(const TVector2& position0, const TVector2& uv0, const TVector2& position1, const TVector2& uv1,
	                     float z) override;
	void BeginMeshGeneration() override;
	void EndMeshGeneration() override;

	// These do nothing.
	void SetAlphaTestEnabled(bool enable) override;
	void SetAlphaBlendEnabled(bool enable) override;
	void SetDepthWriteEnabled(bool enable) override;
	void SetDepthReadEnabled(bool enable) override;
	void SetClipEnabled(bool enable) override;
	void SetAlphaTest(CompareFunction function, float reference) override;
	void SetAlphaBlendMode(BlendMode source, BlendMode destination) override;
	void SetAlphaBlendOp(BlendOp op) override;
	void SetDepthTest(CompareFunction function) override;
	void SetClip(TVector2 min, TVector2 max) override;
	void RenderString(const TWString& text, const TVector2& position) override;
	void RenderString(const TWString& text, const TVector2& position, const TVector2& scale, float z,
	                  float spacing) override;
	void BatchRenderRectangle(BatchHandle& batch, const TVector2& position0, const TVector2& position1, float z,
	                          const TVector2& uv0, const TVector2& uv1);

	TVertexPoolResourceInterface* GetVertexPool();
	TIndexPoolResourceInterface* GetIndexPool();
	unsigned long GetVertexShaderHandle();
	TSpriteShaderOrderTable* GetOrderTable();
	TRenderD3DInterface* GetRenderer() const;

	static const unsigned long SHADERDECL[]; // the layout of a vertex
	static TClass m_sClass;

protected:
	bool SupportsMipMapLODBias();

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	unsigned long m_uiVertexShader;
	bool m_bUseVertexShader = true; // false if the graphics card has none
	TSpriteShaderOrderTable m_oOrderTable;
	TVertexPoolResourceInterface* m_pVertexPool = nullptr;
	TIndexPoolResourceInterface* m_pIndexPool = nullptr;
	bool m_bMipMapLODBias = true;
};

JPOG_ASSERT_SIZE(TSpriteShaderHAL, 0x14C);

} // namespace Toshi

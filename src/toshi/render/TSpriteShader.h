#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/math/TMatrix44.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector4.h"
#include "toshi/render/TIndexPoolResource.h"
#include "toshi/render/TMaterial.h"
#include "toshi/render/TMesh.h"
#include "toshi/render/TResource.h"
#include "toshi/render/TVertexPoolResource.h"

// The sprite shader, which draws the GUI, pictures and movies. These are the parts without Direct3D; the engine
// defines them inline, and TSpriteShaderHAL and the like (TSpriteShaderD3D.dll) add the rest. Most virtuals have no
// name in the original, so those names are ours, as are the members'.
namespace Toshi
{

class TGUIFont;
class TTextureResource;
class TWString;

class TGUIColour
{
public:
	unsigned char m_uiAlpha;
	unsigned char m_uiRed;
	unsigned char m_uiGreen;
	unsigned char m_uiBlue;
};

JPOG_ASSERT_SIZE(TGUIColour, 4);

class TSpriteMaterial : public TMaterial
{
public:
	enum Primitive : int
	{
		PRIMITIVE_TRIANGLES,
		PRIMITIVE_LINES,
	};
	static constexpr int BLEND_ALPHA = 1;
	static constexpr int BLEND_OPAQUE = 6;

	virtual void SetBlendMode(int mode) { m_iBlendMode = mode; }
	virtual void SetPrimitive(Primitive primitive) { m_ePrimitive = primitive; }

	Primitive GetPrimitive() const { return m_ePrimitive; }
	using TMaterial::SetShader;

	TTextureResource* m_pTexture = nullptr; // the game writes it directly

protected:
	Primitive m_ePrimitive = PRIMITIVE_TRIANGLES;
	int m_iBlendMode = 0;
};

JPOG_ASSERT_SIZE(TSpriteMaterial, 0x4C);

// A part of the shader's vertices and indices that is drawn at once.
class TSpriteMesh : public TMesh
{
public:
	static constexpr unsigned int FLAG_LOCKED = 0x8000;

	struct LockBuffer
	{
		TVertexPoolResourceInterface::LockBuffer oVertices;
		TIndexPoolResourceInterface::LockBuffer oIndices;
	};

	bool Validate() override;
	void Invalidate() override;

	virtual bool Create(unsigned int flags, unsigned short maxVertices, unsigned short maxIndices) = 0;
	// The mesh begins where the shader is now, and ends with the numbers of all vertices and indices so far.
	virtual bool Lock(LockBuffer* buffer); // doesn't use the buffer
	virtual void Unlock(unsigned short numVertices, unsigned short numIndices);
	using TMesh::SetMaterial;
	using TMesh::SetShader;
	using TResource::Create;

	unsigned short GetNumIndices() const { return m_uiNumIndices; }
	unsigned short GetFirstIndex() const { return m_uiFirstIndex; }
	TVertexPoolResourceInterface* GetVertexPool() const { return m_pVertexPool; }
	TIndexPoolResourceInterface* GetIndexPool() const { return m_pIndexPool; }
	void SetPools(TVertexPoolResourceInterface* vertices, TIndexPoolResourceInterface* indices)
	{
		m_pVertexPool = vertices;
		m_pIndexPool = indices;
	}
	void SetColours(const TVector4& scale, const TVector4& offset)
	{
		m_oColourScale = scale;
		m_oColourOffset = offset;
	}

protected:
	unsigned int m_uiFlags = 0;
	unsigned short m_uiNumVertices = 0;
	unsigned short m_uiNumIndices = 0;
	TVertexPoolResourceInterface* m_pVertexPool = nullptr; // the shader's
	TIndexPoolResourceInterface* m_pIndexPool = nullptr;
	TVector4 m_oColourScale{1.0f, 1.0f, 1.0f, 1.0f}; // nothing uses them
	TVector4 m_oColourOffset{0.0f, 0.0f, 0.0f, 0.0f};
	unsigned short m_uiFirstVertex = 0;
	unsigned short m_uiFirstIndex = 0;
};

JPOG_ASSERT_SIZE(TSpriteMesh, 0x6C);

class TSpriteShader : public TShader
{
public:
	enum BlendMode : int;
	enum BlendOp : int;
	enum CompareFunction : int;

	// Position, colour and texture coordinates.
	struct Vertex
	{
		float x, y, z;
		unsigned int uiColour; // 0xAARRGGBB
		float u, v;
	};

	TSpriteShader();
	~TSpriteShader() override;

	bool Create() override;

	virtual TSpriteMaterial* CreateMaterial(const char* name) = 0;
	// Visual C++ puts overloads into the vtable in reverse order.
	virtual TSpriteMesh* CreateMesh(const char* name) = 0;
	virtual TSpriteMesh* CreateMesh(int count, int& size) = 0; // `count` meshes that are `size` bytes apart
	// The states have no effect in the game: TSpriteShaderHAL ignores them. The material has the ones that do.
	virtual void SetAlphaTestEnabled(bool enable) = 0;
	virtual void SetAlphaBlendEnabled(bool enable) = 0;
	virtual void SetDepthWriteEnabled(bool enable) = 0;
	virtual void SetDepthReadEnabled(bool enable) = 0;
	virtual void SetClipEnabled(bool enable) = 0;
	virtual void Unknown20(bool enable);
	virtual void SetAlphaTest(CompareFunction function, float reference) = 0;
	virtual void SetAlphaBlendMode(BlendMode source, BlendMode destination) = 0;
	virtual void SetAlphaBlendOp(BlendOp op) = 0;
	virtual void SetDepthTest(CompareFunction function) = 0;
	virtual void SetMaterial(TSpriteMaterial* material);
	virtual void SetColour(const TGUIColour& colour);
	virtual void SetFont(TGUIFont* font);
	virtual void SetClip(TVector2 min, TVector2 max) = 0;
	virtual void SetColourScale(const TVector4& scale);
	virtual void SetColourOffset(const TVector4& offset);
	virtual void SetTransform(const TMatrix44& transform);
	// Everything below is in screen pixels, and between BeginMeshGeneration and EndMeshGeneration.
	virtual void RenderTriangle(const TVector2& position0, const TVector2& uv0, const TVector2& position1,
	                            const TVector2& uv1, const TVector2& position2, const TVector2& uv2, float z);
	virtual void RenderTexturedTriangle(float x0, float y0, float x1, float y1, float x2, float y2, float z, float u0,
	                                    float v0, float u1, float v1, float u2, float v2);
	virtual void RenderRectangle(const TVector2& position0, const TVector2& uv0, const TVector2& position1,
	                             const TVector2& uv1, float z);
	virtual void RenderTexturedRectangle(float x0, float y0, float x1, float y1, float z, float u0, float v0, float u1,
	                                     float v1);
	virtual void RenderLine(const TVector2& from, const TVector2& to, float z);
	virtual void RenderLineBetween(float x0, float y0, float x1, float y1, float z);
	virtual void RenderOutline(const TVector2& corner0, const TVector2& corner1, float z);
	virtual void RenderFilledRectangle(const TVector2& corner0, const TVector2& corner1, float z);
	virtual void RenderString(const TWString& text, const TVector2& position) = 0;
	virtual void RenderString(const TWString& text, const TVector2& position, const TVector2& scale, float z,
	                          float spacing) = 0;
	virtual void BeginMeshGeneration() = 0;
	virtual void EndMeshGeneration() = 0;

	unsigned int GetNumVertices() const { return m_uiNumVertices; }
	unsigned int GetNumIndices() const { return m_uiNumIndices; }

protected:
	static constexpr int NUM_MESHES = 256; // more are made when necessary

	class MeshNode : public TNodeList<MeshNode>::TNode
	{
	public:
		explicit MeshNode(TSpriteMesh* mesh) : m_pMesh(mesh) {}
		TSpriteMesh* m_pMesh;
	};

	void BeginMeshes();
	void EndMeshes();

	unsigned char m_uiStates = 0x4E;
	int m_iAlphaTest = 4;
	float m_fAlphaReference = 1.0f;
	int m_iSourceBlend = 4;
	int m_iDestinationBlend = 5;
	int m_iBlendOp = 0;
	int m_iDepthTest = 4;
	TSpriteMaterial* m_pMaterial = nullptr;
	TGUIColour m_oColour = {0xFF, 0xFF, 0xFF, 0xFF};
	TVector4 m_oColourScale{1.0f, 1.0f, 1.0f, 1.0f};
	TVector4 m_oColourOffset{0.0f, 0.0f, 0.0f, 0.0f};
	TGUIFont* m_pFont = nullptr;
	float m_afClip[4] = {};
	TMatrix44 m_oTransform = TMatrix44::IDENTITY;
	bool m_bNewMesh = false; // something changed that a mesh has only one of
	TNodeList<MeshNode> m_oMeshes;
	MeshNode* m_pCurrentMesh = nullptr; // the end of the list if there is none
	TVertexPoolResourceInterface::LockBuffer m_oVertices = {};
	TIndexPoolResourceInterface::LockBuffer m_oIndices = {};
	unsigned int m_uiNumIndices = 0;
	unsigned int m_uiNumVertices = 0;
	TSpriteMaterial* m_pLineMaterial = nullptr;
	TSpriteMaterial* m_pFillMaterial = nullptr;
	unsigned int m_uiMeshFlags = 0x64; // both change all the time, and the indices are strips
	unsigned short m_uiMaxVertices = 0x1800;
	unsigned short m_uiMaxIndices = 0x2400;

private:
	void AddMesh(TSpriteMesh* mesh);
	void FinishMesh();
	void NextMesh();
	// The mesh with room for that many more, or null.
	TSpriteMesh* GetMesh(unsigned int numVertices, unsigned int numIndices);
	unsigned int GetPackedColour() const;
	void AddStrip(const Vertex* vertices, unsigned int count);
};

JPOG_ASSERT_SIZE(TSpriteShader, 0x128);

} // namespace Toshi

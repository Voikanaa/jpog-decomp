#include "toshi/render/TSpriteShader.h"

#include "toshi/render/TRenderContext.h"
#include "toshi/render/TRenderInterface.h"

#include <algorithm>

namespace Toshi
{

// ---------------------------------------------------------------------------------------------
// TSpriteMesh
// ---------------------------------------------------------------------------------------------

bool TSpriteMesh::Validate()
{
	if (IsValid())
		return true;
	if (m_pVertexPool == nullptr || m_pIndexPool == nullptr)
		return false;
	m_pVertexPool->Validate();
	m_pIndexPool->Validate();
	return TMesh::Validate();
}

void TSpriteMesh::Invalidate()
{
	if (IsValid())
		TMesh::Invalidate();
}

bool TSpriteMesh::Lock(LockBuffer*)
{
	const auto* shader = static_cast<TSpriteShader*>(GetShader());
	m_uiFlags |= FLAG_LOCKED;
	m_uiFirstVertex = static_cast<unsigned short>(shader->GetNumVertices());
	m_uiFirstIndex = static_cast<unsigned short>(shader->GetNumIndices());
	return true;
}

void TSpriteMesh::Unlock(unsigned short numVertices, unsigned short numIndices)
{
	m_uiNumVertices = static_cast<unsigned short>(numVertices - m_uiFirstVertex);
	m_uiNumIndices = static_cast<unsigned short>(numIndices - m_uiFirstIndex);
	m_uiFlags &= ~FLAG_LOCKED;
}

// ---------------------------------------------------------------------------------------------
// TSpriteShader
// ---------------------------------------------------------------------------------------------

TSpriteShader::TSpriteShader() = default;
TSpriteShader::~TSpriteShader() = default;

bool TSpriteShader::Create()
{
	if (!TShader::Create())
		return false;
	int size;
	auto* meshes = reinterpret_cast<unsigned char*>(CreateMesh(NUM_MESHES, size));
	for (int i = 0; i < NUM_MESHES; ++i)
		AddMesh(reinterpret_cast<TSpriteMesh*>(meshes + i * size));
	return true;
}

void TSpriteShader::AddMesh(TSpriteMesh* mesh)
{
	mesh->Create(m_uiMeshFlags, m_uiMaxVertices, m_uiMaxIndices);
	m_oMeshes.InsertTail(new MeshNode(mesh));
}

void TSpriteShader::Unknown20(bool enable)
{
	m_uiStates = static_cast<unsigned char>((m_uiStates & ~0x20) | (enable ? 0x20 : 0));
}

void TSpriteShader::SetMaterial(TSpriteMaterial* material)
{
	m_pMaterial = material;
}

void TSpriteShader::SetColour(const TGUIColour& colour)
{
	m_oColour = colour;
}

void TSpriteShader::SetFont(TGUIFont* font)
{
	m_pFont = font;
}

void TSpriteShader::SetColourScale(const TVector4& scale)
{
	m_bNewMesh = true;
	m_oColourScale = scale;
}

void TSpriteShader::SetColourOffset(const TVector4& offset)
{
	m_bNewMesh = true;
	m_oColourOffset = offset;
}

void TSpriteShader::SetTransform(const TMatrix44& transform)
{
	m_bNewMesh = true;
	m_oTransform = transform;
}

void TSpriteShader::BeginMeshes()
{
	m_pCurrentMesh = m_oMeshes.End();
	m_uiNumIndices = 0;
	m_uiNumVertices = 0;
}

void TSpriteShader::EndMeshes()
{
	FinishMesh();
}

void TSpriteShader::FinishMesh()
{
	if (m_pCurrentMesh == m_oMeshes.End())
		return;
	TSpriteMesh* mesh = m_pCurrentMesh->m_pMesh;
	mesh->Unlock(static_cast<unsigned short>(m_uiNumVertices), static_cast<unsigned short>(m_uiNumIndices));
	if (mesh->GetNumIndices() > 0)
	{
		mesh->Validate();
		mesh->Render();
	}
}

void TSpriteShader::NextMesh()
{
	FinishMesh();
	m_pCurrentMesh = m_pCurrentMesh == m_oMeshes.End() ? m_oMeshes.Begin() : m_pCurrentMesh->Next();
	if (m_pCurrentMesh == m_oMeshes.End())
	{
		AddMesh(CreateMesh(nullptr));
		m_pCurrentMesh = m_oMeshes.End()->Prev();
	}
	TSpriteMesh* mesh = m_pCurrentMesh->m_pMesh;
	mesh->SetMaterial(m_pMaterial);
	mesh->SetColours(m_oColourScale, m_oColourOffset);
	mesh->Lock(nullptr);
	GetRenderer()->GetCurrentRenderContext()->SetModelViewMatrix(m_oTransform);
}

TSpriteMesh* TSpriteShader::GetMesh(unsigned int numVertices, unsigned int numIndices)
{
	if (m_uiNumVertices + numVertices >= m_uiMaxVertices || m_uiNumIndices + numIndices >= m_uiMaxIndices)
		return nullptr;
	if (m_pCurrentMesh == m_oMeshes.End())
		NextMesh();
	else if (m_bNewMesh)
	{
		NextMesh();
		m_bNewMesh = false;
	}
	else if (m_pCurrentMesh->m_pMesh->GetMaterial() != m_pMaterial)
		NextMesh();
	return m_pCurrentMesh->m_pMesh;
}

unsigned int TSpriteShader::GetPackedColour() const
{
	return static_cast<unsigned int>(m_oColour.m_uiAlpha) << 24 | static_cast<unsigned int>(m_oColour.m_uiRed) << 16 |
	       static_cast<unsigned int>(m_oColour.m_uiGreen) << 8 | m_oColour.m_uiBlue;
}

// All figures of a mesh are one strip. Two extra indices give triangles without an area between them.
void TSpriteShader::AddStrip(const Vertex* vertices, unsigned int count)
{
	const TSpriteMesh* mesh = GetMesh(count, count + 2);
	if (mesh == nullptr)
		return;
	std::copy_n(vertices, count, static_cast<Vertex*>(m_oVertices.apStreams[0]) + m_uiNumVertices);
	unsigned short* index = m_oIndices.pIndices + m_uiNumIndices;
	if (mesh->GetFirstIndex() != m_uiNumIndices)
	{
		*index++ = static_cast<unsigned short>(m_uiNumVertices - 1);
		*index++ = static_cast<unsigned short>(m_uiNumVertices);
		m_uiNumIndices += 2;
	}
	for (unsigned int i = 0; i < count; ++i)
		*index++ = static_cast<unsigned short>(m_uiNumVertices + i);
	m_uiNumVertices += count;
	m_uiNumIndices += count;
}

void TSpriteShader::RenderTriangle(const TVector2& position0, const TVector2& uv0, const TVector2& position1,
                                   const TVector2& uv1, const TVector2& position2, const TVector2& uv2, float z)
{
	RenderTexturedTriangle(position0.x, position0.y, position1.x, position1.y, position2.x, position2.y, z, uv0.x,
	                       uv0.y, uv1.x, uv1.y, uv2.x, uv2.y);
}

void TSpriteShader::RenderTexturedTriangle(float x0, float y0, float x1, float y1, float x2, float y2, float z,
                                           float u0, float v0, float u1, float v1, float u2, float v2)
{
	const unsigned int colour = GetPackedColour();
	const Vertex vertices[] = {{x0, y0, z, colour, u0, v0}, {x1, y1, z, colour, u1, v1}, {x2, y2, z, colour, u2, v2}};
	AddStrip(vertices, 3);
}

void TSpriteShader::RenderRectangle(const TVector2& position0, const TVector2& uv0, const TVector2& position1,
                                    const TVector2& uv1, float z)
{
	RenderTexturedRectangle(position0.x, position0.y, position1.x, position1.y, z, uv0.x, uv0.y, uv1.x, uv1.y);
}

void TSpriteShader::RenderTexturedRectangle(float x0, float y0, float x1, float y1, float z, float u0, float v0,
                                            float u1, float v1)
{
	const unsigned int colour = GetPackedColour();
	const Vertex vertices[] = {{x0, y0, z, colour, u0, v0},
	                           {x0, y1, z, colour, u0, v1},
	                           {x1, y0, z, colour, u1, v0},
	                           {x1, y1, z, colour, u1, v1}};
	AddStrip(vertices, 4);
}

void TSpriteShader::RenderLine(const TVector2& from, const TVector2& to, float z)
{
	RenderLineBetween(from.x, from.y, to.x, to.y, z);
}

void TSpriteShader::RenderLineBetween(float x0, float y0, float x1, float y1, float z)
{
	TSpriteMaterial* material = m_pMaterial;
	SetMaterial(m_pLineMaterial);
	if (GetMesh(2, 2) != nullptr)
	{
		const unsigned int colour = GetPackedColour();
		auto* vertices = static_cast<Vertex*>(m_oVertices.apStreams[0]) + m_uiNumVertices;
		vertices[0] = {x0, y0, z, colour, 0.0f, 0.0f};
		vertices[1] = {x1, y1, z, colour, 0.0f, 0.0f};
		m_oIndices.pIndices[m_uiNumIndices] = static_cast<unsigned short>(m_uiNumVertices);
		m_oIndices.pIndices[m_uiNumIndices + 1] = static_cast<unsigned short>(m_uiNumVertices + 1);
		m_uiNumVertices += 2;
		m_uiNumIndices += 2;
	}
	SetMaterial(material);
}

void TSpriteShader::RenderOutline(const TVector2& corner0, const TVector2& corner1, float z)
{
	RenderLineBetween(corner0.x, corner0.y, corner1.x, corner0.y, z);
	RenderLineBetween(corner1.x, corner0.y, corner1.x, corner1.y, z);
	RenderLineBetween(corner1.x, corner1.y, corner0.x, corner1.y, z);
	RenderLineBetween(corner0.x, corner1.y, corner0.x, corner0.y, z);
}

void TSpriteShader::RenderFilledRectangle(const TVector2& corner0, const TVector2& corner1, float z)
{
	TSpriteMaterial* material = m_pMaterial;
	SetMaterial(m_pFillMaterial);
	// The original's texture coordinates are uninitialised, but there is no texture.
	const TVector2 uv(0.0f, 0.0f);
	RenderRectangle(corner0, uv, corner1, uv, z);
	SetMaterial(material);
}

} // namespace Toshi

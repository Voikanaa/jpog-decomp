#pragma once

#include "common/layout.h"
#include "toshi/render/TIndexPoolResource.h"
#include "toshi/render/TMesh.h"
#include "toshi/render/TVertexPoolResource.h"

namespace Toshi
{

class TTerrainDecal;

// A part of the terrain, 16 x 16 elements. The engine defines it inline; the terrain fills it with vertices and
// TTerrainMeshHAL (TTerrainShaderD3D.dll) draws it. The original only has the names of the functions that are pure
// here.
class TTerrainMesh : public TMesh
{
public:
	enum : unsigned int // our names
	{
		FLAG_UNKNOWN_4000 = 0x4000,
		FLAG_LOCKED = 0x8000,
	};

	struct LockBuffer
	{
		TVertexPoolResourceInterface::LockBuffer oVertices;
		TIndexPoolResourceInterface::LockBuffer oIndices;
	};

	TTerrainMesh() = default;

	bool Validate() override
	{
		if (IsValid())
			return true;
		if (m_pVertexPool == nullptr || m_pIndexPool == nullptr)
			return false;
		m_pVertexPool->Validate();
		m_pIndexPool->Validate();
		return TMesh::Validate();
	}
	void Invalidate() override
	{
		Deallocate();
		TMesh::Invalidate();
	}

	virtual bool Unknown11(int, int) { return true; }
	virtual bool Create(unsigned int flags, unsigned short maxVertices, unsigned short maxIndices)
	{
		m_uiFlags = flags;
		m_uiMaxVertices = maxVertices;
		m_uiMaxIndices = maxIndices;
		auto* shader = static_cast<TTerrainShader*>(Parent());
		if (shader->IsHighEndTerrain())
			m_pVertexFactory = shader->GetHighEndVertexFactory();
		else if (!shader->IsTerrainDetailPass())
			m_pVertexFactory = shader->GetLowEndVertexFactory();
		else
			m_pVertexFactory = shader->GetDetailVertexFactory();
		return Allocate() && TMesh::Create();
	}
	virtual bool Lock(LockBuffer* buffer)
	{
		if (!m_pVertexPool->Lock(&buffer->oVertices) || !m_pIndexPool->Lock(&buffer->oIndices))
			return false;
		m_uiFlags |= FLAG_LOCKED;
		return true;
	}
	virtual void Unlock(unsigned short numVertices, unsigned short numIndices)
	{
		m_pVertexPool->Unlock(numVertices);
		m_pIndexPool->Unlock(numIndices);
		m_uiFlags &= ~static_cast<unsigned int>(FLAG_LOCKED);
	}
	virtual bool RenderDecal(TTerrainDecal* decal) = 0;
	virtual TVertexPoolResourceInterface* GetVertexPool() { return m_pVertexPool; }
	virtual TIndexPoolResourceInterface* GetIndexPool() { return m_pIndexPool; }
	// The levels of detail (0 to 3) of this part and its four neighbours. `same` if all are the same. The short forms
	// have two bits for each. (MSVC puts functions with the same name into the vtable in reverse order.)
	virtual void SetLODs(unsigned char own, unsigned char side0, unsigned char side1, unsigned char side2,
	                     unsigned char side3, bool same)
	{
		if (same)
			m_uiLODs = static_cast<unsigned short>(own | own << 2 | own << 4 | own << 6 | own << 8 | LODS_SAME);
		else
			m_uiLODs = static_cast<unsigned short>(own | side0 << 2 | side1 << 4 | side2 << 6 | side3 << 8);
	}
	virtual void SetLODs(unsigned short lods)
	{
		const int own = lods & 3;
		const bool same =
		    (lods >> 2 & 3) == own && (lods >> 4 & 3) == own && (lods >> 6 & 3) == own && (lods >> 8 & 3) == own;
		m_uiLODs = static_cast<unsigned short>(same ? lods | LODS_SAME : lods);
	}
	virtual void GetLODs(unsigned char& own, unsigned char& side0, unsigned char& side1, unsigned char& side2,
	                     unsigned char& side3, bool& same)
	{
		own = m_uiLODs & 3;
		same = (m_uiLODs & LODS_SAME) != 0;
		side0 = same ? own : m_uiLODs >> 2 & 3;
		side1 = same ? own : m_uiLODs >> 4 & 3;
		side2 = same ? own : m_uiLODs >> 6 & 3;
		side3 = same ? own : m_uiLODs >> 8 & 3;
	}
	virtual unsigned short GetLODs() { return m_uiLODs & 0x7FFF; }
	virtual void SetUnknownFlag4000(bool set)
	{
		if (set)
			m_uiFlags |= FLAG_UNKNOWN_4000;
		else
			m_uiFlags &= ~static_cast<unsigned int>(FLAG_UNKNOWN_4000);
	}
	virtual bool Allocate() = 0;
	virtual void Deallocate() = 0;

	void SetPosition(const TVector3& position) { m_oPosition = position; } // our name

	using TMesh::Create;
	using TMesh::SetMaterial;
	using TMesh::SetShader;

protected:
	static constexpr unsigned short LODS_SAME = 0x8000;

	void OnDestroy() override
	{
		Deallocate();
		TMesh::OnDestroy();
	}

	TVector3 m_oPosition; // the corner with the lowest x and z
	unsigned int m_uiFlags = 0;
	unsigned short m_uiLODs = 0;
	unsigned int m_uiMaxVertices = 0;
	unsigned short m_uiMaxIndices = 0;
	TVertexFactoryResourceInterface* m_pVertexFactory;
	TVertexPoolResourceInterface* m_pVertexPool = nullptr;
	TIndexPoolResourceInterface* m_pIndexPool = nullptr;
};

JPOG_ASSERT_SIZE(TTerrainMesh, 0x60);

} // namespace Toshi

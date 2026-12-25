#include "toshi/render/TSysMesh.h"

#include "toshi/render/TRenderInterface.h"

namespace Toshi
{

bool TSysMesh::Validate()
{
	if (IsValid())
		return true;
	// The original crashes if the mesh has a name but no vertices.
	if (m_pVertexPool == nullptr || m_pIndexPool == nullptr)
		return false;
	m_pVertexPool->Validate();
	m_pIndexPool->Validate();
	return TMesh::Validate();
}

void TSysMesh::Invalidate()
{
	if (m_pVertexPool != nullptr && m_pIndexPool != nullptr)
	{
		GetRenderer()->DestroyResource(m_pVertexPool);
		GetRenderer()->DestroyResource(m_pIndexPool);
		m_pVertexPool = nullptr;
		m_pIndexPool = nullptr;
		m_uiFlags = 0;
		m_uiMaxVertices = 0;
		m_uiMaxIndices = 0;
	}
	if (IsValid())
		TMesh::Invalidate();
}

bool TSysMesh::Create(unsigned int, const char* name)
{
	m_oName = name;
	return TMesh::Create();
}

bool TSysMesh::Create(unsigned int flags, unsigned short maxVertices, unsigned short maxIndices)
{
	m_uiFlags = flags;
	m_uiMaxVertices = maxVertices;
	m_uiMaxIndices = maxIndices;

	// The first of the three bits that is set.
	const auto getUsage = [flags](unsigned int first)
	{
		for (unsigned int usage = 1; usage <= 4; usage *= 2)
		{
			if ((flags & first * usage) != 0)
				return usage;
		}
		return 0u;
	};
	TRenderInterface* renderer = GetRenderer();
	auto* vertices = static_cast<TVertexFactoryResourceInterface*>(
	    renderer->GetSystemResource(TRenderInterface::SYSRESOURCE_VFSYSVNDUV1));
	m_pVertexPool = vertices->CreatePool(maxVertices, getUsage(FLAG_VERTICES_1));
	auto* indices =
	    static_cast<TIndexFactoryResourceInterface*>(renderer->GetSystemResource(TRenderInterface::SYSRESOURCE_IFSYS));
	m_pIndexPool =
	    indices->CreatePool(maxIndices, getUsage(FLAG_INDICES_1) | ((flags & FLAG_STRIP) != 0 ? 0x8u : 0x10u));
	return TMesh::Create();
}

bool TSysMesh::Lock(LockBuffer* buffer)
{
	if (!m_pVertexPool->Lock(&buffer->oVertices) || !m_pIndexPool->Lock(&buffer->oIndices))
		return false;
	m_uiFlags |= FLAG_LOCKED;
	return true;
}

void TSysMesh::Unlock(unsigned short numVertices, unsigned short numIndices)
{
	if (numVertices == ALL)
		numVertices = static_cast<unsigned short>(m_pVertexPool->GetNumVertices());
	if (numIndices == ALL)
		numIndices = static_cast<unsigned short>(m_pIndexPool->GetNumIndices());
	m_pVertexPool->Unlock(numVertices);
	m_pIndexPool->Unlock(numIndices);
	m_uiFlags &= ~static_cast<unsigned int>(FLAG_LOCKED);
}

TVertexPoolResourceInterface* TSysMesh::GetVertexPool()
{
	return m_pVertexPool;
}

TIndexPoolResourceInterface* TSysMesh::GetIndexPool()
{
	return m_pIndexPool;
}

} // namespace Toshi

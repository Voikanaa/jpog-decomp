#include "toshi/render/TSkinMesh.h"

#include "toshi/render/TRenderInterface.h"

namespace Toshi
{

bool TSkinMesh::Validate()
{
	if (IsValid())
		return true;
	// The original crashes without vertices.
	if (m_pVertexPool == nullptr)
		return false;
	m_pVertexPool->Validate();
	return TMesh::Validate();
}

void TSkinMesh::Invalidate()
{
	if (IsValid())
		TMesh::Invalidate();
}

bool TSkinMesh::Create(unsigned int flags, unsigned short maxVertices, unsigned int numSubMeshes)
{
	m_uiFlags = flags;
	m_uiMaxVertices = maxVertices;
	m_uiNumSubMeshes = static_cast<unsigned short>(numSubMeshes);
	auto* vertices = static_cast<TVertexFactoryResourceInterface*>(
	    GetRenderer()->GetSystemResource(TRenderInterface::SYSRESOURCE_VFSKIN));
	m_pVertexPool = vertices->CreatePool(maxVertices, 1);
	m_aSubMeshes = new SubMesh[m_uiNumSubMeshes];
	return TMesh::Create();
}

bool TSkinMesh::Lock(TVertexPoolResourceInterface::LockBuffer* buffer)
{
	if (!m_pVertexPool->Lock(buffer))
		return false;
	m_uiFlags |= FLAG_LOCKED;
	return true;
}

void TSkinMesh::Unlock(unsigned short numVertices)
{
	if (numVertices == ALL)
		numVertices = static_cast<unsigned short>(m_pVertexPool->GetNumVertices());
	m_pVertexPool->Unlock(numVertices);
	m_uiFlags &= ~FLAG_LOCKED;
}

TVertexPoolResourceInterface* TSkinMesh::GetVertexPool()
{
	return m_pVertexPool;
}

void TSkinMesh::OnDestroy()
{
	if (m_pVertexPool != nullptr)
		GetRenderer()->DestroyResource(m_pVertexPool);
	m_pVertexPool = nullptr;
	if (m_aSubMeshes != nullptr)
	{
		for (unsigned int i = m_uiNumSubMeshes; i-- > 0;)
		{
			if (m_aSubMeshes[i].pIndexPool != nullptr)
				GetRenderer()->DestroyResource(m_aSubMeshes[i].pIndexPool);
		}
		delete[] m_aSubMeshes;
	}
	m_aSubMeshes = nullptr;
	m_uiFlags = 0;
	m_uiMaxVertices = 0;
	m_uiNumSubMeshes = 0;
	TMesh::OnDestroy();
}

} // namespace Toshi

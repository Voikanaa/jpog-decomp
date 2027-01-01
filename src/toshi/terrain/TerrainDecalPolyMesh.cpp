#include "toshi/terrain/TerrainDecalPolyMesh.h"

#include "toshi/kernel/memory/TMemory.h"
#include "toshi/render/TMaterial.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/terrain/TTerrainInterface.h"
#include "toshi/terrain/TerrainDecalVertex.h"

#include <new>

using namespace Toshi;

namespace jpog
{

TerrainDecalPolyMesh* TerrainDecalPolyMesh::Make()
{
	return new (tmalloc(sizeof(TerrainDecalPolyMesh), nullptr, -1)) TerrainDecalPolyMesh;
}

void TerrainDecalPolyMesh::Destroy()
{
	if (m_pMesh != nullptr)
		m_pMesh->DestroyResource();
	Remove();
	tfree(this);
}

void TerrainDecalPolyMesh::Create(short numPolys, int zBias, TMaterial* material)
{
	const auto numVertices = static_cast<unsigned short>(numPolys * 3);
	TResource* shader = TRenderInterface::GetInterface()->GetSystemResource(TRenderInterface::SYSRESOURCE_SHSYS);
	m_pMesh = static_cast<TSysShader*>(shader)->CreateMesh(nullptr);
	m_pMesh->Create(TSysMesh::FLAG_VERTICES_1 | TSysMesh::FLAG_INDICES_1, numVertices, numVertices);
	material->SetFlag(1, true);
	m_pMesh->SetMaterial(material);
	m_pMesh->SetZBias(zBias);
	m_pMesh->Lock(&m_oBuffer);
	m_pIndices = m_oBuffer.oIndices.pIndices;
	m_pVertices = m_oBuffer.oVertices.apStreams[0];
}

bool TerrainDecalPolyMesh::HasSpace() const
{
	return m_pMesh->GetMaxVertices() - m_uiNumVertices >= 3;
}

void TerrainDecalPolyMesh::Add(const TTerrainDecal::APoly& poly, const TTerrainInterface& terrain)
{
	for (int i = 0; i < 3; i++)
	{
		const TVector2& position = poly.m_aPositions[i];
		const float y = -terrain.GetLODHeight(position.x, position.y) - 0.05f;
		// The original expects that the mesh could be locked; we check it.
		if (m_pVertices != nullptr && m_pIndices != nullptr)
		{
			static_cast<TerrainDecalVertex*>(m_pVertices)[m_uiNumVertices] = {
			    position.x, y, position.y, poly.m_auiValues[i], poly.m_aUVs[i].x, poly.m_aUVs[i].y};
			m_pIndices[m_uiNumIndices] = static_cast<unsigned short>(m_uiNumVertices);
		}
		m_uiNumIndices++;
		m_uiNumVertices++;
	}
}

void TerrainDecalPolyMesh::Unlock()
{
	m_pMesh->Unlock(static_cast<unsigned short>(m_uiNumVertices), static_cast<unsigned short>(m_uiNumIndices));
}

void TerrainDecalPolyMesh::Render()
{
	m_pMesh->Render();
}

} // namespace jpog

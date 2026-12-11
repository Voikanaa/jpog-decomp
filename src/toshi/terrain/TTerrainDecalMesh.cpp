#include "toshi/terrain/TTerrainDecalMesh.h"

#include "toshi/kernel/memory/TMemory.h"
#include "toshi/render/TResource.h"

namespace Toshi
{

TMaterial* TTerrainDecalMesh::sm_pAltMaterial = nullptr;
TMaterial* TTerrainDecalMesh::sm_pNormMaterial = nullptr;
TSysMesh** TTerrainDecalMesh::sm_apMeshes = nullptr;
bool TTerrainDecalMesh::sm_bCreated = false;

TTerrainDecalMesh::TTerrainDecalMesh() : m_uiExitMask(0), m_ui8BlockMask(0)
{
}

TTerrainDecalMesh::~TTerrainDecalMesh()
{
	Remove();
}

TTerrainDecalMesh& TTerrainDecalMesh::operator=(const TTerrainDecalMesh& other)
{
	TNode::operator=(other);
	m_uiExitMask = other.m_uiExitMask;
	m_ui8BlockMask = other.m_ui8BlockMask;
	return *this;
}

unsigned int TTerrainDecalMesh::GetExitMask()
{
	return m_uiExitMask;
}

unsigned char TTerrainDecalMesh::GetBlockMask()
{
	return m_ui8BlockMask;
}

void TTerrainDecalMesh::SetMasks(unsigned int exitMask, unsigned char blockMask)
{
	m_uiExitMask = exitMask;
	m_ui8BlockMask = blockMask;
}

void TSTDCALL TTerrainDecalMesh::SetMaterials(TMaterial* normal, TMaterial* alternative)
{
	sm_pNormMaterial = normal;
	sm_pAltMaterial = alternative;
}

void TSTDCALL TTerrainDecalMesh::Destroy()
{
	if (!sm_bCreated)
		return;
	sm_bCreated = false;
	for (int i = 0; i < 16; i++)
		sm_apMeshes[i]->DestroyResource();
	tfree(sm_apMeshes);
	sm_apMeshes = nullptr;
	sm_pNormMaterial = nullptr;
	sm_pAltMaterial = nullptr;
}

} // namespace Toshi

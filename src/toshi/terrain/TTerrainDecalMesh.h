#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/containers/TGenericDList.h"

namespace Toshi
{

class TMaterial;
class TSysMesh;

// The decals of one terrain section drawn as a single mesh (TTerrainInterface.dll). Each terrain
// section holds one (TTerrainSection::GetDecalMesh). So far only the masks are reimplemented, not
// the mesh itself.
class TTerrainDecalMesh : public TGenericDList::TNode
{
public:
	TTerrainDecalMesh();
	// Unlinks the mesh from its list.
	~TTerrainDecalMesh();
	TTerrainDecalMesh& operator=(const TTerrainDecalMesh& other);

	unsigned int GetExitMask();
	unsigned char GetBlockMask();
	void SetMasks(unsigned int exitMask, unsigned char blockMask);

	// The materials the decal meshes are drawn with.
	static void TSTDCALL SetMaterials(TMaterial* normal, TMaterial* alternative);
	// Destroys the meshes made by Create and forgets the materials.
	static void TSTDCALL Destroy();

private:
	static TMaterial* sm_pAltMaterial;
	static TMaterial* sm_pNormMaterial;
	static TSysMesh** sm_apMeshes;
	static bool sm_bCreated;

	unsigned int m_uiExitMask;
	unsigned char m_ui8BlockMask;
};

JPOG_ASSERT_SIZE(TTerrainDecalMesh, 0x10);

} // namespace Toshi

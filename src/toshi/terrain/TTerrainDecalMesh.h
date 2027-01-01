#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/containers/TGenericDList.h"

namespace Toshi
{

class TMaterial;
class TSysMesh;
class TTerrainSection;

// The decals of one terrain section drawn as a single mesh (TTerrainInterface.dll). Each terrain
// section holds one (TTerrainSection::GetDecalMesh).
//
// The decals, for example roads, are in up to four blocks of 8 x 8 elements. A block is drawn as four triangles around
// its centre. The exit mask has a bit for each of them: which of two parts of the texture it has.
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
	// Makes the meshes that all sections share, one for each combination of exits.
	static void TSTDCALL Create();
	void Render(TTerrainSection* section);
	// Destroys the meshes made by Create and forgets the materials.
	static void TSTDCALL Destroy();

private:
	static TMaterial* sm_pAltMaterial;
	static TMaterial* sm_pNormMaterial;
	static TSysMesh** sm_apMeshes;
	static bool sm_bCreated;

	unsigned int m_uiExitMask;    // 4 bits for each block
	unsigned char m_ui8BlockMask; // the blocks there are; from bit 4 on, those with the alternative material
};

JPOG_ASSERT_SIZE(TTerrainDecalMesh, 0x10);

} // namespace Toshi

#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/containers/TGenericDList.h"
#include "toshi/terrain/TTerrainDecalMesh.h"

namespace jpog
{
class TerrainQuadTree;
}

namespace jpog
{
struct TerrainActivation;
}

namespace Toshi
{

class TAABox;
class TMaterial;
class TPlane;
class TShadowFieldBuffer;
class TStrataFieldBuffer;
class TTerrainDecal;
class TTerrainDecalSection;
class TTerrainGrassMesh;
class TTerrainInterface;
class TTerrainMeshEx;
class TVector3;

// One 16x16 element section of the terrain (TTerrainInterface.dll); the interface keeps them in
// an array, row by row. A section knows its height bounds, its level of detail and the buffers
// and meshes cached for it while it is active.
//
// Levels of detail go from 0 (most detailed) to 3. The LOD state packs the section's own level
// (bits 0-1), those of its four neighbours (bits 2-9: -z, +x, +z, -x), the highest level it may
// be drawn at (bits 10-11) and, from bit 12, the value of sm_ui32Counter when it was computed:
// a state stamped before the current counter is out of date.
class TTerrainSection : public TGenericDList::TNode
{
public:
	// Our names for the flags.
	enum : unsigned int
	{
		FLAG_GRASS = 0x100,
		FLAG_DIRTY = 0x200,
		SYSTEM_FLAGS = 0x3ff, // the bits SetSystemFlags may change
	};

	TTerrainSection();
	// Destroys the decal sections.
	~TTerrainSection();

	void GetPos(unsigned int& x, unsigned int& z) const;
	void SetPos(unsigned int x, unsigned int z);
	void GetBounds(signed char& low, signed char& high) const;
	void SetBounds(signed char low, signed char high);
	// The section's box: 16x16 wide, with the vertical centre and extent from ComputeBounds.
	void GetBox(TAABox& box) const;
	float GetHighestPoint() const { return m_fCentreY - m_fExtentY; } // our name; up is negative
	// The heights of the section's 17x17 elements, plus a margin of 2 above.
	void ComputeBounds(TTerrainInterface* terrain);
	// `mask` and `enabled` select planes by bit; the result is `mask` without the planes the box is
	// entirely in front of, or -1 when it is entirely behind one.
	int SectionFrustumCheck(TPlane* planes, unsigned int count, int mask, int enabled);

	unsigned int GetFlags() const;
	void SetFlags(unsigned int flags);
	void AddFlags(unsigned int flags);
	void SetDirty(bool dirty);
	bool HasGrass();
	void SetGrass(bool grass);

	unsigned int GetTimeStamp() const;
	void SetTimeStamp(unsigned int stamp);
	// Whether the section was activated since the terrain last moved on (its stamp is current).
	bool IsActivated() const;

	TTerrainSection* NextSection() const;
	// Pushes the section on the front of a singly linked list.
	void InsertInList(TTerrainSection** head);

	TStrataFieldBuffer* GetStrataBuffer() const;
	void SetStrataBuffer(TStrataFieldBuffer* buffer);
	TShadowFieldBuffer* GetShadowBuffer() const;
	void SetShadowBuffer(TShadowFieldBuffer* buffer);
	TTerrainMeshEx* GetMeshList() const;
	void SetMeshList(TTerrainMeshEx* meshes);
	TTerrainGrassMesh* GetGrassMesh() const;
	void SetGrassMesh(TTerrainGrassMesh* mesh);
	TTerrainDecalMesh& GetDecalMesh();

	signed char GetLOD();
	void SetLOD(signed char lod);
	signed char GetHighestPossibleLOD();
	// The lowest of the section's level and its neighbours'.
	signed char GetHighestCurrentLOD();
	unsigned int IsLODUpdatedSelf() const;
	unsigned int IsLODUpdatedOthers() const;
	// The level of detail for a viewer at `eye`, from the distance to the section and its height;
	// `highest` receives the highest level allowed. Cached until sm_ui32Counter moves on.
	signed char ComputeLOD(TVector3& eye, signed char& highest);
	// The LOD state bits 0-11 for the section and its neighbours (see the class comment).
	unsigned short ComputePackedLOD(TTerrainInterface& terrain, TVector3& eye);
	// Moves the counter on, which makes every LOD state out of date.
	static void TSTDCALL TickLODCounter(TTerrainInterface& terrain);
	static void TSTDCALL ResetCounter(TTerrainInterface& terrain);

	// A decal section for the decal, unless the decal's bounds miss the section.
	TTerrainDecalSection* CreateDecalSection(TTerrainDecal* decal);
	// The first decal over the section with the material.
	TTerrainDecal* GetDecalWithMaterial(TMaterial* material);
	void InvalidateDecals();
	void RenderDecals();

	TTERRAIN_DATA static unsigned int sm_ui32Counter;

private:
	friend class TTerrainInterface;
	friend struct jpog::TerrainActivation;
	friend class ::jpog::TerrainQuadTree;

	// Changes the bits in SYSTEM_FLAGS only.
	void SetSystemFlags(unsigned int flags);

	float m_fCentreY;   // set by ComputeBounds, like the two below
	float m_fExtentY;   // half the height of the box
	float m_fMinHeight; // the lowest element
	TTerrainSection* m_pNextSection;
	unsigned int m_uiLODState;
	unsigned int m_uiFlags;
	unsigned int m_uiTimeStamp;
	TStrataFieldBuffer* m_pStrataBuffer;
	TShadowFieldBuffer* m_pShadowBuffer;
	TTerrainMeshEx* m_pMeshList;
	signed char m_iBoundsLow;
	signed char m_iBoundsHigh;
	unsigned char m_ui8PosX; // in sections
	unsigned char m_ui8PosZ;
	TDList<TTerrainDecalSection> m_oDecalSections;
	TTerrainGrassMesh* m_pGrassMesh;
	TTerrainDecalMesh m_oDecalMesh;
};

JPOG_ASSERT_SIZE(TTerrainSection, 0x50);

} // namespace Toshi

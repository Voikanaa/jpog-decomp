#pragma once

// Per-section data the terrain interface keeps in small caches (TTerrainInterface.dll). None of
// these types has exports; the layouts come from the code that fills them.

#include "common/layout.h"
#include "toshi/kernel/containers/TGenericDList.h"
#include "toshi/kernel/containers/TQList.h"

namespace Toshi
{

class TGrassMesh;
class TTerrainMesh;
class TTerrainSection;

// The header shared by the strata and shadow buffers: a node in the interface's free or used list
// (most recently used first), the section it belongs to and the level of detail it was computed
// for (0xff when free).
class TTerrainFieldBuffer : public TGenericDList::TNode
{
public:
	unsigned char m_ui8SectionX;
	unsigned char m_ui8SectionZ;
	unsigned char m_ui8LOD;
	TTerrainSection* m_pSection;
};

JPOG_ASSERT_SIZE(TTerrainFieldBuffer, 0x10);

// Which ground a section has: one byte per element of its 17x17 grid (TTerrainInterface::ComputeStrataBuffer).
class TStrataFieldBuffer : public TTerrainFieldBuffer
{
public:
	static constexpr unsigned int SIZE = 17;

	unsigned char m_aui8Strata[SIZE * SIZE];
};

JPOG_ASSERT_SIZE(TStrataFieldBuffer, 0x134);

// How the light falls on a section: two bytes per element of its grid, in two planes
// (TTerrainInterface::ComputeShadowBuffer fills the first 16x16 of each).
class TShadowFieldBuffer : public TTerrainFieldBuffer
{
public:
	static constexpr unsigned int SIZE = 17;

	unsigned char m_aui8Sunlight[SIZE * SIZE];
	unsigned char m_aui8Strengths[SIZE * SIZE]; // of the detail texture, less on slopes
};

JPOG_ASSERT_SIZE(TShadowFieldBuffer, 0x254);

// An entry of the interface's vertex cache (TTerrainInterface::s_oTTerrainVertexCache): three
// slots, each with the vertex cache stamp it was filled at. IncreaseVertexCacheTStamp clears the
// stamps when the stamp counter wraps.
class TTerrainVertexCache
{
public:
	struct Slot
	{
		unsigned int m_uiValue;
		unsigned int m_uiTimeStamp;
	};

	Slot m_aSlots[3];
};

JPOG_ASSERT_SIZE(TTerrainVertexCache, 0x18);

// An element of a section set (TTerrainInterface::GetSectionSetSphere). The interface keeps
// discarded elements for reuse (DiscardSectionList); neither touches the list's count.
class TTerrainSectionSetElem : public TQList<TTerrainSectionSetElem>::TNode
{
public:
	float m_fWeight; // 1
	TTerrainSection* m_pSection;
};

JPOG_ASSERT_SIZE(TTerrainSectionSetElem, 0x10);

// A mesh for a part of the terrain, from the interface's mesh cache: in its free list, or linked to its section.
class TTerrainMeshEx : public TGenericDList::TNode
{
public:
	TTerrainSection* m_pSection = nullptr;
	TTerrainMesh* m_pMesh = nullptr;
	TTerrainMeshEx* m_pNextInSection = nullptr;
};

JPOG_ASSERT_SIZE(TTerrainMeshEx, 0x14);
JPOG_ASSERT_OFFSET(TTerrainMeshEx, m_pSection, 0x08);
JPOG_ASSERT_OFFSET(TTerrainMeshEx, m_pNextInSection, 0x10);

// The same for the grass.
class TTerrainGrassMesh : public TGenericDList::TNode
{
public:
	TGrassMesh* m_pMesh = nullptr;
	TTerrainSection* m_pSection = nullptr;
	unsigned int m_uiTimeStamp = 0; // cleared with the sections' when the activation stamp wraps
};

JPOG_ASSERT_SIZE(TTerrainGrassMesh, 0x14);

} // namespace Toshi

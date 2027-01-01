#include "toshi/terrain/TTerrainSection.h"

#include "toshi/kernel/math/TAABox.h"
#include "toshi/kernel/math/TPlane.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/memory/TMemory.h"
#include "toshi/render/TTerrainMesh.h"
#include "toshi/terrain/THeightField.h"
#include "toshi/terrain/TTerrainBuffers.h"
#include "toshi/terrain/TTerrainDecal.h"
#include "toshi/terrain/TTerrainDecalSection.h"
#include "toshi/terrain/TTerrainInterface.h"

#include <new>

namespace Toshi
{

namespace
{

constexpr unsigned int LOD_MASK = 0x3;
constexpr unsigned int HIGHEST_SHIFT = 10;
constexpr unsigned int HIGHEST_MASK = 0x3u << HIGHEST_SHIFT;
constexpr unsigned int NEIGHBOURS_MASK = 0xffc; // the neighbours and the highest level
constexpr unsigned int PACKED_MASK = 0x3ff;     // the five levels
constexpr unsigned int STAMP_MASK = 0xfffff000;
constexpr unsigned int COUNTER_STEP = 0x2000;
constexpr unsigned int PACKED_STAMP_STEP = 0x1000;

constexpr float SECTION_HALF_SIZE = 8.0f;
constexpr float BOUNDS_MARGIN = 2.0f;

float SectionCentre(unsigned char pos)
{
	return static_cast<float>(pos * 16 + 8);
}

} // namespace

unsigned int TTerrainSection::sm_ui32Counter = COUNTER_STEP;

TTerrainSection::TTerrainSection()
    : m_uiLODState(0), m_uiFlags(0), m_uiTimeStamp(0), m_pStrataBuffer(nullptr), m_pShadowBuffer(nullptr),
      m_pMeshList(nullptr), m_iBoundsLow(-1), m_iBoundsHigh(-1), m_pGrassMesh(nullptr)
{
}

TTerrainSection::~TTerrainSection()
{
	while (TTerrainDecalSection* decalSection = m_oDecalSections.Head())
	{
		TDList<TTerrainDecalSection>::Remove(decalSection);
		decalSection->~TTerrainDecalSection();
		tfree(decalSection);
	}
}

void TTerrainSection::GetPos(unsigned int& x, unsigned int& z) const
{
	x = m_ui8PosX;
	z = m_ui8PosZ;
}

void TTerrainSection::SetPos(unsigned int x, unsigned int z)
{
	m_ui8PosX = static_cast<unsigned char>(x);
	m_ui8PosZ = static_cast<unsigned char>(z);
}

void TTerrainSection::GetBounds(signed char& low, signed char& high) const
{
	low = m_iBoundsLow;
	high = m_iBoundsHigh;
}

void TTerrainSection::SetBounds(signed char low, signed char high)
{
	m_iBoundsLow = low;
	m_iBoundsHigh = high;
}

void TTerrainSection::GetBox(TAABox& box) const
{
	const float x = SectionCentre(m_ui8PosX);
	const float z = SectionCentre(m_ui8PosZ);
	box.SetBox(x, m_fCentreY, z, SECTION_HALF_SIZE, m_fExtentY, SECTION_HALF_SIZE);
}

void TTerrainSection::ComputeBounds(TTerrainInterface* terrain)
{
	const unsigned int x0 = m_ui8PosX * 16u;
	const unsigned int z0 = m_ui8PosZ * 16u;
	const THeightField* field = terrain->m_pHeightField;

	float highest = field->GetHeight(x0, z0);
	float lowest = highest;
	for (unsigned int z = z0; z < z0 + 17; z++)
	{
		for (unsigned int x = x0; x < x0 + 17; x++)
		{
			const float height = field->GetHeight(x, z);
			if (height > highest)
				highest = height;
			else if (height < lowest)
				lowest = height;
		}
	}

	const float top = highest + BOUNDS_MARGIN;
	const float centre = -(top + lowest) * 0.5f;
	m_fCentreY = centre;
	m_fExtentY = top + centre;
	m_fMinHeight = lowest;
}

int TTerrainSection::SectionFrustumCheck(TPlane* planes, unsigned int count, int mask, int enabled)
{
	const float x = SectionCentre(m_ui8PosX);
	const float z = SectionCentre(m_ui8PosZ);
	TAABox box(x, m_fCentreY, z, SECTION_HALF_SIZE, m_fExtentY, SECTION_HALF_SIZE);

	int result = mask;
	const unsigned int active = static_cast<unsigned int>(enabled & mask);
	unsigned int bit = 1;
	for (unsigned int i = 0; i < count; i++, bit += bit)
	{
		if ((bit & active) == 0)
			continue;
		const TPlane::PlaneComparison side = box.ComparePlane(planes[i]);
		if (side == TPlane::PlaneComparison_Positive)
			result ^= static_cast<int>(bit);
		else if (side == TPlane::PlaneComparison_Negative)
			return -1;
	}
	return result;
}

unsigned int TTerrainSection::GetFlags() const
{
	return m_uiFlags;
}

void TTerrainSection::SetFlags(unsigned int flags)
{
	m_uiFlags = flags;
}

void TTerrainSection::AddFlags(unsigned int flags)
{
	m_uiFlags |= flags;
}

void TTerrainSection::SetSystemFlags(unsigned int flags)
{
	m_uiFlags = (m_uiFlags | SYSTEM_FLAGS) & (flags | ~SYSTEM_FLAGS);
}

void TTerrainSection::SetDirty(bool dirty)
{
	if (dirty)
		SetSystemFlags(m_uiFlags | FLAG_DIRTY);
	else
		SetSystemFlags(m_uiFlags & ~FLAG_DIRTY);
}

bool TTerrainSection::HasGrass()
{
	return (m_uiFlags & FLAG_GRASS) != 0;
}

void TTerrainSection::SetGrass(bool grass)
{
	if (grass)
		AddFlags(FLAG_GRASS);
	else
		SetFlags(m_uiFlags & ~FLAG_GRASS);
}

unsigned int TTerrainSection::GetTimeStamp() const
{
	return m_uiTimeStamp;
}

void TTerrainSection::SetTimeStamp(unsigned int stamp)
{
	m_uiTimeStamp = stamp;
}

bool TTerrainSection::IsActivated() const
{
	return m_uiTimeStamp == TTerrainInterface::ms_pTerrainInterface->m_uiActivationStamp;
}

TTerrainSection* TTerrainSection::NextSection() const
{
	return m_pNextSection;
}

void TTerrainSection::InsertInList(TTerrainSection** head)
{
	m_pNextSection = *head;
	*head = this;
}

TStrataFieldBuffer* TTerrainSection::GetStrataBuffer() const
{
	return m_pStrataBuffer;
}

void TTerrainSection::SetStrataBuffer(TStrataFieldBuffer* buffer)
{
	m_pStrataBuffer = buffer;
}

TShadowFieldBuffer* TTerrainSection::GetShadowBuffer() const
{
	return m_pShadowBuffer;
}

void TTerrainSection::SetShadowBuffer(TShadowFieldBuffer* buffer)
{
	m_pShadowBuffer = buffer;
}

TTerrainMeshEx* TTerrainSection::GetMeshList() const
{
	return m_pMeshList;
}

void TTerrainSection::SetMeshList(TTerrainMeshEx* meshes)
{
	m_pMeshList = meshes;
}

TTerrainGrassMesh* TTerrainSection::GetGrassMesh() const
{
	return m_pGrassMesh;
}

void TTerrainSection::SetGrassMesh(TTerrainGrassMesh* mesh)
{
	m_pGrassMesh = mesh;
}

TTerrainDecalMesh& TTerrainSection::GetDecalMesh()
{
	return m_oDecalMesh;
}

signed char TTerrainSection::GetLOD()
{
	return static_cast<signed char>(m_uiLODState & LOD_MASK);
}

void TTerrainSection::SetLOD(signed char lod)
{
	m_uiLODState = (m_uiLODState & NEIGHBOURS_MASK) | static_cast<unsigned int>(lod) | sm_ui32Counter;
}

signed char TTerrainSection::GetHighestPossibleLOD()
{
	return static_cast<signed char>((m_uiLODState & HIGHEST_MASK) >> HIGHEST_SHIFT);
}

signed char TTerrainSection::GetHighestCurrentLOD()
{
	signed char lowest = static_cast<signed char>(m_uiLODState & LOD_MASK);
	for (unsigned int shift = 2; shift <= 8; shift += 2)
	{
		const signed char lod = static_cast<signed char>((m_uiLODState >> shift) & LOD_MASK);
		if (lod < lowest)
			lowest = lod;
	}
	return lowest;
}

unsigned int TTerrainSection::IsLODUpdatedSelf() const
{
	return sm_ui32Counter <= (m_uiLODState & STAMP_MASK);
}

unsigned int TTerrainSection::IsLODUpdatedOthers() const
{
	return sm_ui32Counter < (m_uiLODState & STAMP_MASK);
}

signed char TTerrainSection::ComputeLOD(TVector3& eye, signed char& highest)
{
	if ((m_uiLODState & STAMP_MASK) >= sm_ui32Counter)
	{
		highest = static_cast<signed char>((m_uiLODState & HIGHEST_MASK) >> HIGHEST_SHIFT);
		return static_cast<signed char>(m_uiLODState & LOD_MASK);
	}

	const TVector3 centre(SectionCentre(m_ui8PosX), m_fCentreY, SectionCentre(m_ui8PosZ));
	const bool mountain = m_fExtentY >= TTerrainInterface::sm_fMountainBounds;
	const float low = mountain ? TTerrainInterface::sm_fLowMountLODDist : TTerrainInterface::sm_fLowLODDist;
	const float lev2 = mountain ? TTerrainInterface::sm_fLev2MountLODDist : TTerrainInterface::sm_fLev2LODDist;
	const float distanceSq = TVector3::DistanceSq(eye, centre);

	// The comparisons are written so that a NaN takes the same branch as in the original.
	const float bottom = m_fCentreY - m_fExtentY;
	unsigned int lod;
	if (bottom < 0.0f && m_fCentreY + m_fExtentY > 0.0f)
	{
		// The box crosses height 0: down to level 0, unless it is entirely above the water.
		if (bottom + TTerrainInterface::sm_fWaterHeight >= 0.0f)
		{
			lod = 3;
			highest = 3;
		}
		else if (!(low * low >= distanceSq))
		{
			lod = 2;
			highest = static_cast<signed char>(low > 0.0f ? (lev2 > 0.0f ? 0 : 1) : 2);
		}
		else if (!(lev2 * lev2 >= distanceSq))
		{
			lod = 1;
			highest = lev2 > 0.0f ? 0 : 1;
		}
		else
		{
			lod = 0;
			highest = 0;
		}
	}
	else if (!(m_fExtentY >= TTerrainInterface::sm_fLowLODHeightChange) || !(2.0f * m_fExtentY + m_fMinHeight >= 0.0f))
	{
		lod = 3;
		highest = 3;
	}
	else if (!(low * low >= distanceSq))
	{
		lod = 3;
		highest = static_cast<signed char>(low > 0.0f ? (lev2 > 0.0f ? 1 : 2) : 3);
	}
	else if (!(lev2 * lev2 >= distanceSq))
	{
		lod = 2;
		highest = lev2 > 0.0f ? 1 : 2;
	}
	else
	{
		lod = 1;
		highest = 1;
	}

	unsigned int state = (m_uiLODState & NEIGHBOURS_MASK) | lod | sm_ui32Counter;
	if (static_cast<int>(lod) < static_cast<int>((state & HIGHEST_MASK) >> HIGHEST_SHIFT))
		state = (state & ~HIGHEST_MASK) | (static_cast<unsigned int>(highest) << HIGHEST_SHIFT);
	m_uiLODState = state;
	return static_cast<signed char>(lod);
}

unsigned short TTerrainSection::ComputePackedLOD(TTerrainInterface& terrain, TVector3& eye)
{
	if ((m_uiLODState & STAMP_MASK) > sm_ui32Counter)
		return static_cast<unsigned short>(m_uiLODState & PACKED_MASK);

	const THeightField* field = terrain.m_pHeightField;
	TTerrainSection* sections = terrain.m_pSections;
	const unsigned int width = field->GetFieldSectionsX();
	const unsigned int height = field->GetFieldSectionsZ();
	const unsigned int x = m_ui8PosX;
	const unsigned int z = m_ui8PosZ;
	const unsigned int left = x == 0 ? 0 : x - 1;
	const unsigned int right = x + 1 >= width ? width - 1 : x + 1;
	const unsigned int back = z == 0 ? 0 : z - 1;
	const unsigned int front = z + 1 >= height ? height - 1 : z + 1;

	// The calls are in the original's order: a neighbour clamped to this section must see the
	// state the earlier calls left.
	signed char highest[5];
	const signed char lods[5] = {
	    ComputeLOD(eye, highest[0]),
	    sections[back * width + x].ComputeLOD(eye, highest[1]),
	    sections[z * width + right].ComputeLOD(eye, highest[2]),
	    sections[front * width + x].ComputeLOD(eye, highest[3]),
	    sections[z * width + left].ComputeLOD(eye, highest[4]),
	};

	signed char lowest = highest[0];
	for (signed char value : highest)
	{
		if (value < lowest)
			lowest = value;
	}

	unsigned int packed = static_cast<unsigned int>(lowest) << HIGHEST_SHIFT;
	for (unsigned int i = 0; i < 5; i++)
		packed |= static_cast<unsigned int>(lods[i]) << (2 * i);
	m_uiLODState = (sm_ui32Counter + PACKED_STAMP_STEP) | packed;
	return static_cast<unsigned short>(packed);
}

TTerrainDecalSection* TTerrainSection::CreateDecalSection(TTerrainDecal* decal)
{
	// Mesh decals go on every section they are given; the others only where their bounds overlap
	// the section (a NaN bound below counts as no overlap).
	if ((decal->m_uiFlags & TTerrainDecal::TYPE_MASK) != TTerrainDecal::TYPE_MESH)
	{
		const float x0 = static_cast<float>(m_ui8PosX * 16);
		const float z0 = static_cast<float>(m_ui8PosZ * 16);
		const float x1 = static_cast<float>(m_ui8PosX * 16 + 16);
		const float z1 = static_cast<float>(m_ui8PosZ * 16 + 16);
		if (x0 > decal->m_oMax.x || z0 > decal->m_oMax.y || !(x1 >= decal->m_oMin.x) || !(z1 >= decal->m_oMin.y))
			return nullptr;
	}
	void* memory = tmalloc(sizeof(TTerrainDecalSection), nullptr, -1);
	TTerrainDecalSection* decalSection = memory != nullptr ? new (memory) TTerrainDecalSection(this, decal) : nullptr;
	m_oDecalSections.InsertTail(decalSection);
	return decalSection;
}

TTerrainDecal* TTerrainSection::GetDecalWithMaterial(TMaterial* material)
{
	for (TTerrainDecalSection* decalSection = m_oDecalSections.Head(); decalSection != nullptr;
	     decalSection = m_oDecalSections.Next(decalSection))
	{
		if (decalSection->m_pDecal->m_pMaterial == material)
			return decalSection->m_pDecal;
	}
	return nullptr;
}

void TTerrainSection::InvalidateDecals()
{
	for (TTerrainDecalSection* decalSection = m_oDecalSections.Head(); decalSection != nullptr;
	     decalSection = m_oDecalSections.Next(decalSection))
		decalSection->Invalidate();
}

void TSTDCALL TTerrainSection::TickLODCounter(TTerrainInterface& terrain)
{
	// The original first tests an unexported global that nothing in the DLL writes (always 0).
	const unsigned int previous = sm_ui32Counter;
	sm_ui32Counter += COUNTER_STEP;
	if (sm_ui32Counter < previous)
	{
		ResetCounter(terrain);
		sm_ui32Counter = COUNTER_STEP;
	}
}

void TSTDCALL TTerrainSection::ResetCounter(TTerrainInterface& terrain)
{
	const THeightField* field = terrain.m_pHeightField;
	for (unsigned int z = 0; z < field->GetFieldSectionsZ(); z++)
	{
		for (unsigned int x = 0; x < field->GetFieldSectionsX(); x++)
			terrain.m_pSections[z * field->GetFieldSectionsX() + x].m_uiLODState = 0;
	}
}

void TTerrainSection::RenderDecals()
{
	for (TTerrainDecalSection* decalSection = m_oDecalSections.Head(); decalSection != nullptr;
	     decalSection = m_oDecalSections.Next(decalSection))
	{
		TTerrainDecal* decal = decalSection->GetDecal();
		if (decal->GetType() == TTerrainDecal::TYPE_MESH)
		{
			for (TTerrainMeshEx* entry = m_pMeshList; entry != nullptr; entry = entry->m_pNextInSection)
				entry->m_pMesh->RenderDecal(decal);
		}
		else
		{
			decalSection->Render();
		}
	}
}

} // namespace Toshi

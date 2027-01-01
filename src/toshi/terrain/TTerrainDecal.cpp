#include "toshi/terrain/TTerrainDecal.h"

#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TPlane.h"
#include "toshi/kernel/memory/TMemory.h"
#include "toshi/terrain/THeightField.h"
#include "toshi/terrain/TTerrainDecalSection.h"
#include "toshi/terrain/TTerrainInterface.h"
#include "toshi/terrain/TTerrainSection.h"

#include <new>

namespace Toshi
{

TQList<TTerrainDecal::APoly> TTerrainDecal::m_oPolyFreeList;

TTerrainDecal::TTerrainDecal(TTerrainInterface* terrain, unsigned int flags, TVector2* positions, TVector2* uvs,
                             signed char count, TMaterial* material, const TVector3& colour, int zBias, float alpha,
                             TLightingNode* lightingNode)
    : m_pPositions(nullptr), m_pUVs(nullptr), m_iNumPoints(0), m_pMaterial(material), m_pTerrain(terrain),
      m_oColour(colour), m_fAlpha(alpha), m_oMin(TMath::MAXFLOAT, TMath::MAXFLOAT),
      m_oMax(TMath::MINFLOAT, TMath::MINFLOAT), m_iZBias(zBias), m_uiFlags(flags & ~TYPE_SNAPPED),
      m_pLightingNode(lightingNode), m_pSections(nullptr)
{
	m_pPositions = static_cast<TVector2*>(tmalloc(count * 16, nullptr, -1));
	m_pUVs = m_pPositions + count;

	for (short i = 0; i < count; i++)
	{
		TVector2& position = m_pPositions[i];
		position = positions[i];
		// Quirk `decal-snapped`. Never true: the constructor has just cleared TYPE_SNAPPED from the flags.
		if ((m_uiFlags & TYPE_MASK) == TYPE_SNAPPED)
		{
			position.x = static_cast<float>(TMath::FloorToInt(position.x));
			position.y = static_cast<float>(TMath::FloorToInt(position.y));
		}
		m_pUVs[i] = uvs[i];

		// Onto the height field (a NaN x goes to its far edge, a NaN z to 0).
		const unsigned int sizeX = m_pTerrain->GetHeightField()->GetFieldSizeX();
		if (position.x < 0.0f)
			position.x = 0.0f;
		else if (!(static_cast<double>(sizeX) > position.x))
			position.x = static_cast<float>(sizeX - 1);
		const unsigned int sizeZ = m_pTerrain->GetHeightField()->GetFieldSizeZ();
		if (!(position.y >= 0.0f))
			position.y = 0.0f;
		else if (!(static_cast<double>(sizeZ) > position.y))
			position.y = static_cast<float>(sizeZ - 1);

		if (!(position.x >= m_oMin.x))
			m_oMin.x = position.x;
		if (position.x > m_oMax.x)
			m_oMax.x = position.x;
		if (!(position.y >= m_oMin.y))
			m_oMin.y = position.y;
		if (position.y > m_oMax.y)
			m_oMax.y = position.y;
	}
	m_iNumPoints = count;

	// One plane per edge, facing inwards (for a counter-clockwise polygon). Built from the
	// points as given, before they were moved onto the field.
	TPlane* planes = static_cast<TPlane*>(tmalloc(count * 16, nullptr, -1));
	for (short i = 0, previous = static_cast<short>(count - 1); i < m_iNumPoints; previous = i, i++)
	{
		const TVector2 edge = positions[i] - positions[previous];
		TVector2 normal(-edge.y, edge.x);
		normal.Normalise();
		const float distance = TVector2::DotProduct(positions[i], normal);
		planes[i].x = normal.x;
		planes[i].y = 0.0f;
		planes[i].z = normal.y;
		planes[i].d = distance;
	}
	TTerrainSection* sections;
	terrain->CullTerrain(planes, static_cast<unsigned int>(m_iNumPoints), &sections, (1u << (m_iNumPoints & 31)) - 1,
	                     nullptr, 0);
	if (planes != nullptr)
		tfree(planes);

	for (TTerrainSection* section = sections; section != nullptr; section = section->NextSection())
	{
		if (TTerrainDecalSection* decalSection = section->CreateDecalSection(this))
		{
			decalSection->m_pNextInDecal = m_pSections;
			m_pSections = decalSection;
		}
	}
}

TTerrainDecal::TTerrainDecal(TTerrainInterface* terrain, unsigned int flags, const TVector2& centre,
                             const TVector2& size, TMaterial* material, const TVector3& colour, int zBias, float alpha,
                             TLightingNode* lightingNode)
    : m_pPositions(nullptr), m_pUVs(nullptr), m_iNumPoints(0), m_pMaterial(material), m_pTerrain(terrain),
      m_oColour(colour), m_fAlpha(alpha), m_oMin(TMath::MAXFLOAT, TMath::MAXFLOAT),
      m_oMax(TMath::MINFLOAT, TMath::MINFLOAT), m_iZBias(zBias), m_uiFlags(flags), m_pLightingNode(lightingNode),
      m_pSections(nullptr)
{
	// The original leaves the triangle count (m_oPolys) uninitialised here; ours is 0.
	const float scaleX = 1.0f / size.x;
	const float scaleZ = 1.0f / size.y;
	const float left = -0.5f * size.x + centre.x;
	const float back = -0.5f * size.y + centre.y;
	const float right = size.x + left;
	const float front = size.y + back;
	m_oUVMatrix.Set(scaleX, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, scaleZ, 0.0f, 0.0f, -(scaleX * left),
	                -(scaleZ * back), 0.0f, 1.0f);

	TPlane planes[4] = {
	    TPlane(1.0f, 0.0f, 0.0f, left),
	    TPlane(-1.0f, 0.0f, 0.0f, -right),
	    TPlane(0.0f, 0.0f, 1.0f, back),
	    TPlane(0.0f, 0.0f, -1.0f, -front),
	};
	// Quirk `decal-rectangle`: without bounds, only TYPE_MESH gets sections.
	TTerrainSection* sections;
	terrain->CullTerrain(planes, 4, &sections, 0xf, nullptr, 0);

	for (TTerrainSection* section = sections; section != nullptr; section = section->NextSection())
	{
		if (TTerrainDecalSection* decalSection = section->CreateDecalSection(this))
		{
			decalSection->m_pNextInDecal = m_pSections;
			m_pSections = decalSection;
		}
	}
}

TTerrainDecal::~TTerrainDecal()
{
	TTerrainDecalSection* section = m_pSections;
	ClearPolyList();
	while (section != nullptr)
	{
		TTerrainDecalSection* next = section->m_pNextInDecal;
		section->~TTerrainDecalSection();
		tfree(section);
		section = next;
	}
	if (m_pPositions != nullptr)
		tfree(m_pPositions);
}

unsigned int TTerrainDecal::GetType()
{
	return m_uiFlags & TYPE_MASK;
}

unsigned int TTerrainDecal::GetFlags()
{
	return m_uiFlags;
}

float TTerrainDecal::GetAlpha()
{
	return m_fAlpha;
}

void TTerrainDecal::SetAlpha(float alpha)
{
	m_fAlpha = alpha;
	Invalidate();
}

void TTerrainDecal::SetZBias(int bias)
{
	m_iZBias = bias;
	Invalidate();
}

void TTerrainDecal::SetColour(const TVector3& colour)
{
	m_oColour = colour;
	Invalidate();
}

void TTerrainDecal::SetMaterial(TMaterial* material)
{
	m_pMaterial = material;
	Invalidate();
}

void TTerrainDecal::SetLightingNode(TLightingNode* node)
{
	m_pLightingNode = node;
}

void TTerrainDecal::Invalidate()
{
	for (TTerrainDecalSection* section = m_pSections; section != nullptr; section = section->m_pNextInDecal)
		section->Invalidate();
}

unsigned int TTerrainDecal::GetNumPolys()
{
	return m_uiNumPolys;
}

TQList<TTerrainDecal::APoly>& TTerrainDecal::GetPolyList()
{
	return m_oPolys;
}

void TTerrainDecal::AddTriangeToPolyList(TVector2& position0, TVector2& position1, TVector2& position2, TVector2& uv0,
                                         TVector2& uv1, TVector2& uv2, unsigned int value0, unsigned int value1,
                                         unsigned int value2)
{
	APoly* poly = m_oPolyFreeList.PopFront();
	if (poly == nullptr)
	{
		void* memory = tmalloc(sizeof(APoly), nullptr, -1);
		poly = memory != nullptr ? static_cast<APoly*>(new (memory) TQList<APoly>::TNode) : nullptr;
	}
	poly->m_aPositions[0] = position0;
	poly->m_aPositions[1] = position1;
	poly->m_aPositions[2] = position2;
	poly->m_aUVs[0] = uv0;
	poly->m_aUVs[1] = uv1;
	poly->m_aUVs[2] = uv2;
	poly->m_auiValues[0] = value0;
	poly->m_auiValues[1] = value1;
	poly->m_auiValues[2] = value2;
	m_oPolys.PushFront(poly);
	++m_uiNumPolys;
	Invalidate();
}

void TTerrainDecal::RemoveTrisWithMatchingPos2(TVector2& position)
{
	for (TQList<APoly>::Iterator it = m_oPolys.Begin(); it != m_oPolys.End();)
	{
		APoly* poly = it.Get();
		++it;
		if (poly->m_aPositions[1].IsEqual(position))
		{
			m_oPolys.Remove(poly);
			--m_uiNumPolys;
			m_oPolyFreeList.PushFront(poly);
		}
	}
	Invalidate();
}

void TTerrainDecal::ClearPolyList()
{
	while (APoly* poly = m_oPolys.PopFront())
		m_oPolyFreeList.PushFront(poly);
	m_uiNumPolys = 0;
}

void TSTDCALL TTerrainDecal::ClearPolyFreeList()
{
	while (APoly* poly = m_oPolyFreeList.PopFront())
		tfree(poly);
}

} // namespace Toshi

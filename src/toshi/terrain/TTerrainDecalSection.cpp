#include "toshi/terrain/TTerrainDecalSection.h"

#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/memory/TMemory.h"
#include "toshi/render/TResource.h"
#include "toshi/terrain/TTerrainDecal.h"
#include "toshi/terrain/TTerrainSection.h"

#include <utility>

namespace Toshi
{

namespace
{

constexpr int MAX_CLIPPED_POINTS = 16;

// A mesh of a TYPE_POLYS decal section (not exported; built by Render). Destroying it destroys
// the mesh's resource.
struct MeshNode : TGenericDList::TNode
{
	TResource* m_pMesh;
	unsigned char m_aUnknownC[0x40];

	void Destroy()
	{
		if (m_pMesh != nullptr)
			m_pMesh->DestroyResource();
		Remove();
		tfree(this);
	}
};

// The two ways the original computes the signed distance to a plane: with a single plane, and
// with several (the roundings differ).
float SinglePlaneDistance(const TVector2& point, const TVector3& plane)
{
	return (point.x * plane.x - plane.z) + point.y * plane.y;
}

float PlaneDistance(const TVector2& point, const TVector3& plane)
{
	return (point.x * plane.x + point.y * plane.y) - plane.z;
}

// One Sutherland-Hodgman step: the points on the positive side of the plane, plus a new point
// where each edge crosses it.
template <float (*Distance)(const TVector2&, const TVector3&)>
void ClipToPlane(const TVector2* positions, const TVector2* uvs, signed char count, TVector2* outPositions,
                 TVector2* outUVs, signed char& outCount, const TVector3& plane)
{
	outCount = 0;
	signed char previous = static_cast<signed char>(count - 1);
	for (signed char i = 0; i < count; previous = i, i++)
	{
		const float previousDistance = Distance(positions[previous], plane);
		const float distance = Distance(positions[i], plane);
		// The product's sign as the original's x87 registers give it (they cannot underflow);
		// a NaN counts as a crossing.
		if (!(static_cast<double>(previousDistance) * distance >= 0.0))
		{
			const float t = distance / (distance - previousDistance);
			outPositions[outCount].Lerp(positions[i], positions[previous], t);
			outUVs[outCount].Lerp(uvs[i], uvs[previous], t);
			outCount++;
		}
		if (distance >= 0.0f)
		{
			outPositions[outCount] = positions[i];
			outUVs[outCount] = uvs[i];
			outCount++;
		}
	}
}

} // namespace

TVector2 TTerrainDecalSection::s_avGeomBuffer[BUFFER_SIZE];
TVector2 TTerrainDecalSection::s_avUVBuffer[BUFFER_SIZE];

TTerrainDecalSection::TTerrainDecalSection(TTerrainSection* section, TTerrainDecal* decal)
    : m_pNextInDecal(nullptr), m_bBuilt(false), m_pSection(section), m_iNumMeshes(0), m_ppMeshes(nullptr),
      m_pDecal(decal), m_ui8LOD(0)
{
	if (section != nullptr)
		m_ui8LOD = static_cast<unsigned char>(section->GetLOD());
}

TTerrainDecalSection::~TTerrainDecalSection()
{
	if (IsLinked())
		Remove();
	Invalidate();
}

TTerrainDecal* TTerrainDecalSection::GetDecal()
{
	return m_pDecal;
}

TMaterial* TTerrainDecalSection::GetMaterial()
{
	return m_pDecal->m_pMaterial;
}

void TTerrainDecalSection::Invalidate()
{
	for (signed char i = 0; i < m_iNumMeshes; i++)
		m_ppMeshes[i]->DestroyResource();
	tfree(m_ppMeshes);
	m_ppMeshes = nullptr;
	m_iNumMeshes = 0;

	while (TGenericDList::TNode* node = m_oMeshNodes.Head())
	{
		TDList<TGenericDList::TNode>::Remove(node);
		static_cast<MeshNode*>(node)->Destroy();
	}
	m_bBuilt = false;
}

float TSTDCALL TTerrainDecalSection::DistPointTo2DPlane(TVector2* point, TVector3* plane)
{
	return PlaneDistance(*point, *plane);
}

bool TSTDCALL TTerrainDecalSection::ClipPolygon2D(TVector2* positions, TVector2* uvs, signed char count,
                                                  TVector2* outPositions, TVector2* outUVs, signed char& outCount,
                                                  TVector3* planes, signed char planeCount)
{
	if (planeCount < 2)
	{
		ClipToPlane<SinglePlaneDistance>(positions, uvs, count, outPositions, outUVs, outCount, planes[0]);
		return outCount > 0;
	}

	// Between planes the polygon goes back and forth between two buffers.
	TVector2 positionBuffers[2][MAX_CLIPPED_POINTS];
	TVector2 uvBuffers[2][MAX_CLIPPED_POINTS];
	ClipToPlane<PlaneDistance>(positions, uvs, count, positionBuffers[0], uvBuffers[0], outCount, planes[0]);
	if (outCount == 0)
		return false;

	int source = 0;
	int destination = 1;
	for (int plane = 1; plane < planeCount - 1; plane++)
	{
		ClipToPlane<PlaneDistance>(positionBuffers[source], uvBuffers[source], outCount, positionBuffers[destination],
		                           uvBuffers[destination], outCount, planes[plane]);
		if (outCount == 0)
			return false;
		std::swap(source, destination);
	}

	ClipToPlane<PlaneDistance>(positionBuffers[source], uvBuffers[source], outCount, outPositions, outUVs, outCount,
	                           planes[planeCount - 1]);
	return outCount > 0;
}

void TTerrainDecalSection::AddClippedPolyToBuffer(short& positionCount, short& uvCount, signed char count)
{
	if (count == 3)
	{
		positionCount += 3;
		uvCount += 3;
		return;
	}
	if (count < 3)
		return;

	// A fan from the first point, written over the polygon.
	const int triangles = count - 2;
	TVector2 fan[(MAX_CLIPPED_POINTS - 2) * 3];
	for (TVector2* buffer : {s_avGeomBuffer, s_avUVBuffer})
	{
		short& end = buffer == s_avGeomBuffer ? positionCount : uvCount;
		const int first = end;
		for (int i = 0; i < triangles; i++)
		{
			fan[i * 3] = buffer[first];
			fan[i * 3 + 1] = buffer[first + i + 1];
			fan[i * 3 + 2] = buffer[first + i + 2];
		}
		for (int i = 0; i < triangles * 3; i++)
			buffer[end++] = fan[i];
	}
}

void TTerrainDecalSection::BuildMeshesFromPolyList()
{
	Invalidate();
}

void TTerrainDecalSection::SortDecalsByMaterial()
{
}

} // namespace Toshi

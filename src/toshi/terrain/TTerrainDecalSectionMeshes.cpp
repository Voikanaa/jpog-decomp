// How the sections of decals build their meshes and draw them.

#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TMatrix44.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/math/TVector4.h"
#include "toshi/kernel/memory/TMemory.h"
#include "toshi/render/TMaterial.h"
#include "toshi/render/TRenderContext.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/render/TSceneObject.h"
#include "toshi/render/TSysMesh.h"
#include "toshi/terrain/THeightField.h"
#include "toshi/terrain/TTerrainDecal.h"
#include "toshi/terrain/TTerrainDecalSection.h"
#include "toshi/terrain/TTerrainInterface.h"
#include "toshi/terrain/TTerrainSection.h"
#include "toshi/terrain/TerrainDecalPolyMesh.h"
#include "toshi/terrain/TerrainDecalVertex.h"
#include "toshi/terrain/Truncation.h"

#include <utility>

using jpog::TerrainDecalPolyMesh;
using jpog::TerrainDecalVertex;
using jpog::TruncateLow32;
using jpog::TruncateThroughDouble;

using namespace Toshi;

namespace jpog
{

// Parts of TTerrainDecalSection's functions. The original has them inline.
struct DecalMeshes
{
	static bool BuildPolyMeshes(TTerrainDecalSection& section); // false if there are no triangles
	static void BuildSnappedMesh(TTerrainDecalSection& section);
	static void ClipAndAdd(TTerrainDecalSection& section, TVector3* planes, signed char planeCount,
	                       short& positionCount, short& uvCount);
	static void FinishMesh(TTerrainDecalSection& section, TSysMesh* mesh, int numVertices, int numIndices);
};

bool DecalMeshes::BuildPolyMeshes(TTerrainDecalSection& section)
{
	while (TerrainDecalPolyMesh* mesh = section.m_oPolyMeshes.Head())
	{
		TDList<TerrainDecalPolyMesh>::Remove(mesh);
		mesh->Destroy();
	}
	if (section.m_pDecal->m_oPolys.IsEmpty())
		return false;

	unsigned int numLeft = section.m_pDecal->m_uiNumPolys;
	const auto start = [&]
	{
		TerrainDecalPolyMesh* mesh = TerrainDecalPolyMesh::Make();
		mesh->Create(static_cast<short>(numLeft), section.m_pDecal->m_iZBias, section.m_pDecal->m_pMaterial);
		return mesh;
	};
	const auto finish = [&](TerrainDecalPolyMesh* mesh)
	{
		mesh->Unlock();
		section.m_oPolyMeshes.InsertHead(mesh);
	};
	TerrainDecalPolyMesh* mesh = start();
	for (auto poly = section.m_pDecal->m_oPolys.Begin(); poly != section.m_pDecal->m_oPolys.End(); ++poly)
	{
		if (!mesh->HasSpace())
		{
			finish(mesh);
			mesh = start();
		}
		mesh->Add(*poly, *section.m_pDecal->m_pTerrain);
		numLeft--;
	}
	finish(mesh);
	section.m_bBuilt = true;
	return true;
}

// A grid over the bounds of the polygon, with the texture coordinates of the points that are in its corners (or of the
// first point).
void DecalMeshes::BuildSnappedMesh(TTerrainDecalSection& section)
{
	const TVector2* points = section.m_pDecal->m_pPositions;
	float minX = points[0].x;
	float maxX = minX;
	float minZ = points[0].y;
	float maxZ = minZ;
	int corner00 = 0; // x, z: 0 is the smallest, 1 the largest
	int corner10 = 0;
	int corner01 = 0;
	int corner11 = 0;
	for (int i = 1; i < 4; i++)
	{
		const float x = points[i].x;
		const float z = points[i].y;
		minX = x < minX ? x : minX;
		maxX = x > maxX ? x : maxX;
		minZ = z < minZ ? z : minZ;
		maxZ = z > maxZ ? z : maxZ;
		if (minX == x)
		{
			if (minZ == z)
				corner00 = i;
			if (maxZ == z)
				corner01 = i;
		}
		if (maxX == x)
		{
			if (maxZ == z)
				corner11 = i;
			if (minZ == z)
				corner10 = i;
		}
	}
	const TVector2* uvs = section.m_pDecal->m_pUVs;
	section.BuildMeshesQuickClip(TruncateThroughDouble(minX), TruncateThroughDouble(minZ), TruncateThroughDouble(maxX),
	                             TruncateThroughDouble(maxZ), uvs[corner00], uvs[corner10], uvs[corner01],
	                             uvs[corner11]);
}

void DecalMeshes::ClipAndAdd(TTerrainDecalSection& section, TVector3* planes, signed char planeCount,
                             short& positionCount, short& uvCount)
{
	signed char count = 0;
	// The original uses the number of positions for both.
	if (section.ClipPolygon2D(section.m_pDecal->m_pPositions, section.m_pDecal->m_pUVs, section.m_pDecal->m_iNumPoints,
	                          &section.s_avGeomBuffer[positionCount], &section.s_avUVBuffer[positionCount], count,
	                          planes, planeCount))
		section.AddClippedPolyToBuffer(positionCount, uvCount, count);
}

void DecalMeshes::FinishMesh(TTerrainDecalSection& section, TSysMesh* mesh, int numVertices, int numIndices)
{
	mesh->Unlock(static_cast<unsigned short>(numVertices), static_cast<unsigned short>(numIndices));
	mesh->SetMaterial(section.m_pDecal->m_pMaterial);
	mesh->SetZBias(section.m_pDecal->m_iZBias);
}

} // namespace jpog

namespace Toshi
{

using jpog::DecalMeshes;

namespace
{

constexpr unsigned int SECTION_SIZE = 16;
constexpr unsigned int MAX_TRIANGLES = 341; // of one mesh
constexpr float DIAGONAL = 0.7f;            // both parts of the normal of a cell's diagonal

// Flags of a decal. The names are ours.
enum : unsigned int
{
	FLAG_COLOURED = 1, // has the decal's colour, otherwise it is white
	FLAG_UNKNOWN_2 = 2,
};

TSysMesh* CreateMesh()
{
	TResource* shader = TRenderInterface::GetInterface()->GetSystemResource(TRenderInterface::SYSRESOURCE_SHSYS);
	return static_cast<TSysShader*>(shader)->CreateMesh(nullptr);
}

unsigned int ToByte(float value)
{
	return static_cast<unsigned int>(TruncateThroughDouble(value * 255.0f));
}

unsigned int GetWhite(float alpha)
{
	return ToByte(alpha) << 24 | 0xFFFFFF;
}

// The colour is limited to 1, the alpha isn't.
unsigned int GetColour(const TVector3& colour, float alpha)
{
	const auto limit = [](float value) { return 1.0f >= value ? value : 1.0f; };
	return ToByte(alpha) << 24 | ToByte(limit(colour.x)) << 16 | ToByte(limit(colour.y)) << 8 | ToByte(limit(colour.z));
}

// Puts the lights of a node into place, and the old ones back.
class NodeLights
{
public:
	explicit NodeLights(const TLightingNode* node) : m_pNode(node)
	{
		if (node == nullptr)
			return;
		m_pRenderer = node->GetRenderer();
		m_pContext = m_pRenderer->GetCurrentRenderContext();
		m_oDirection = m_pRenderer->GetLightDirectionMatrix();
		m_oColour = m_pRenderer->GetLightColourMatrix();
		m_oAmbient = m_pContext->GetAmbientColour();
		m_pRenderer->SetLightDirectionMatrix(node->GetLightDirectionMatrix());
		m_pRenderer->SetLightColourMatrix(node->GetLightColourMatrix());
		m_pContext->SetAmbientColour(node->GetAmbientColour());
	}
	void Restore()
	{
		if (m_pNode == nullptr)
			return;
		m_pRenderer->SetLightDirectionMatrix(m_oDirection);
		m_pRenderer->SetLightColourMatrix(m_oColour);
		m_pContext->SetAmbientColour(m_oAmbient);
	}

private:
	const TLightingNode* m_pNode;
	TRenderInterface* m_pRenderer = nullptr;
	TRenderContext* m_pContext = nullptr;
	TMatrix44 m_oDirection;
	TMatrix44 m_oColour;
	TVector4 m_oAmbient;
};

} // namespace

void TTerrainDecalSection::Render()
{
	NodeLights lights(m_pDecal->m_pLightingNode);
	if (m_pSection != nullptr)
	{
		const auto lod = static_cast<unsigned char>(m_pSection->GetLOD());
		if (m_ui8LOD != lod)
		{
			Invalidate();
			m_ui8LOD = lod;
		}
	}
	if (!m_bBuilt)
	{
		switch (m_pDecal->m_uiFlags & TTerrainDecal::TYPE_MASK)
		{
		case TTerrainDecal::TYPE_TESSELATED:
			Tesselate();
			break;
		case TTerrainDecal::TYPE_FLAT:
			NoTesselate();
			break;
		case TTerrainDecal::TYPE_SNAPPED:
			DecalMeshes::BuildSnappedMesh(*this);
			break;
		case TTerrainDecal::TYPE_POLYS:
			// Quirk `decal-lights`: without triangles the lights of the node stay.
			if (!DecalMeshes::BuildPolyMeshes(*this))
				return;
			break;
		default:
			break;
		}
	}
	for (signed char i = 0; i < m_iNumMeshes; i++)
		m_ppMeshes[i]->Render();
	for (TerrainDecalPolyMesh* mesh = m_oPolyMeshes.Head(); mesh != nullptr; mesh = m_oPolyMeshes.Next(mesh))
		mesh->Render();
	lights.Restore();
}

void TTerrainDecalSection::Tesselate()
{
	short positionCount = 0;
	short uvCount = 0;
	unsigned int sectionX;
	unsigned int sectionZ;
	m_pSection->GetPos(sectionX, sectionZ);
	sectionX *= SECTION_SIZE;
	sectionZ *= SECTION_SIZE;

	// The cells of the section that the decal touches.
	const auto getFirst = [](float section, float min) { return min > section ? TruncateLow32(min - section) : 0; };
	const auto getEnd = [](unsigned int section, float max)
	{
		return static_cast<float>(section + SECTION_SIZE) > max ? TruncateLow32(max - static_cast<float>(section)) + 1
		                                                        : SECTION_SIZE;
	};
	const unsigned int firstX = getFirst(static_cast<float>(sectionX), m_pDecal->m_oMin.x);
	const unsigned int endX = getEnd(sectionX, m_pDecal->m_oMax.x);
	const unsigned int firstZ = getFirst(static_cast<float>(sectionZ), m_pDecal->m_oMin.y);
	const unsigned int endZ = getEnd(sectionZ, m_pDecal->m_oMax.y);

	for (unsigned int z = firstZ; z < endZ; z++)
	{
		const float z0 = static_cast<float>(sectionZ + z);
		const float z1 = static_cast<float>(sectionZ + z + 1);
		for (unsigned int x = firstX; x < endX; x++)
		{
			const float x0 = static_cast<float>(sectionX + x);
			const float x1 = static_cast<float>(sectionX + x + 1);
			// The two triangles of the cell. Every other cell has the other diagonal.
			if (((x ^ z) & 1) == 0)
			{
				TVector3 first[] = {
				    {1.0f, 0.0f, x0}, {-DIAGONAL, DIAGONAL, z0 * DIAGONAL + -DIAGONAL * x0}, {0.0f, -1.0f, -z1}};
				DecalMeshes::ClipAndAdd(*this, first, 3, positionCount, uvCount);
				TVector3 second[] = {
				    {0.0f, 1.0f, z0}, {-1.0f, 0.0f, -x1}, {DIAGONAL, -DIAGONAL, x0 * DIAGONAL + z0 * -DIAGONAL}};
				DecalMeshes::ClipAndAdd(*this, second, 3, positionCount, uvCount);
			}
			else
			{
				TVector3 first[] = {
				    {1.0f, 0.0f, x0}, {0.0f, 1.0f, z0}, {-DIAGONAL, -DIAGONAL, -DIAGONAL * x1 + z0 * -DIAGONAL}};
				DecalMeshes::ClipAndAdd(*this, first, 3, positionCount, uvCount);
				TVector3 second[] = {
				    {-1.0f, 0.0f, -x1}, {0.0f, -1.0f, -z1}, {DIAGONAL, DIAGONAL, z0 * DIAGONAL + DIAGONAL * x1}};
				DecalMeshes::ClipAndAdd(*this, second, 3, positionCount, uvCount);
			}
		}
	}
	BuildMeshes(positionCount);
}

void TTerrainDecalSection::NoTesselate()
{
	unsigned int x;
	unsigned int z;
	m_pSection->GetPos(x, z);
	x *= SECTION_SIZE;
	z *= SECTION_SIZE;
	TVector3 planes[] = {{1.0f, 0.0f, static_cast<float>(x)},
	                     {-1.0f, 0.0f, -static_cast<float>(x + SECTION_SIZE)},
	                     {0.0f, 1.0f, static_cast<float>(z)},
	                     {0.0f, -1.0f, -static_cast<float>(z + SECTION_SIZE)}};
	short positionCount = 0;
	short uvCount = 0;
	DecalMeshes::ClipAndAdd(*this, planes, 4, positionCount, uvCount);
	// Quirk `decal-flat`: without a polygon it isn't built, so the next Render tries again.
	if (positionCount != 0)
		BuildMeshes(positionCount);
}

void TTerrainDecalSection::BuildMeshes(int count)
{
	const TTerrainInterface* terrain = m_pDecal->m_pTerrain;
	if (count > 0)
	{
		unsigned int numTriangles = static_cast<unsigned short>(count / 3);
		m_iNumMeshes = static_cast<signed char>((numTriangles + MAX_TRIANGLES - 1) / MAX_TRIANGLES);
		m_ppMeshes = static_cast<TSysMesh**>(tmalloc(m_iNumMeshes * static_cast<int>(sizeof(TSysMesh*)), nullptr, -1));
		const unsigned int colour = (m_pDecal->m_uiFlags & FLAG_COLOURED) != 0
		                                ? GetColour(m_pDecal->m_oColour, m_pDecal->m_fAlpha)
		                                : GetWhite(m_pDecal->m_fAlpha);
		int source = 0;
		for (signed char i = 0; i < m_iNumMeshes; i++)
		{
			const unsigned int numHere = numTriangles > MAX_TRIANGLES ? MAX_TRIANGLES : numTriangles;
			numTriangles -= numHere;
			const int numVertices = static_cast<int>(numHere * 3);
			TSysMesh* mesh = CreateMesh();
			m_ppMeshes[i] = mesh;
			mesh->Create(TSysMesh::FLAG_VERTICES_1 | TSysMesh::FLAG_INDICES_1, static_cast<unsigned short>(numVertices),
			             static_cast<unsigned short>(numVertices));
			TSysMesh::LockBuffer buffer = {};
			mesh->Lock(&buffer);
			mesh->SetUnknown51((m_pDecal->m_uiFlags & FLAG_UNKNOWN_2) != 0);
			auto* vertices = static_cast<TerrainDecalVertex*>(buffer.oVertices.apStreams[0]);
			unsigned short* indices = buffer.oIndices.pIndices;
			// Quirk `decal-lock`. Differs: checks it.
			const bool isLocked = vertices != nullptr && indices != nullptr;
			for (int vertex = 0; vertex < numVertices; vertex++, source++)
			{
				const TVector2& position = s_avGeomBuffer[source];
				const TVector2& uv = s_avUVBuffer[source];
				// Quirk `decal-height`: a point between the elements gets the height of the element before it.
				const float height = terrain->GetLODHeight(static_cast<float>(TMath::FloorToInt(position.x)),
				                                           static_cast<float>(TMath::FloorToInt(position.y)));
				if (isLocked)
					vertices[vertex] = {position.x, -height, position.y, colour, uv.x, uv.y};
			}
			for (int index = 0; isLocked && index < numVertices; index++)
				indices[index] = static_cast<unsigned short>(index);
			DecalMeshes::FinishMesh(*this, mesh, numVertices, numVertices);
		}
	}
	m_bBuilt = true;
}

void TTerrainDecalSection::BuildMeshesQuickClip(int x0, int z0, int x1, int z1, const TVector2& uv00,
                                                const TVector2& uv10, const TVector2& uv01, const TVector2& uv11)
{
	const TTerrainInterface* terrain = m_pDecal->m_pTerrain;
	const THeightField* field = terrain->GetHeightField();
	if (static_cast<unsigned int>(x0) >= field->GetFieldSizeX() ||
	    static_cast<unsigned int>(z0) >= field->GetFieldSizeZ() || x1 <= 0 || z1 <= 0)
		return;
	const int sizeX = x1 - x0;
	const int sizeZ = z1 - z0;
	if (sizeX <= 0 || sizeZ <= 0)
		return;

	// The original also limits these to the bounds, which they come from, and checks that there is at least one vertex.
	const int countX = sizeX + 1;
	const int countZ = sizeZ + 1;
	m_iNumMeshes = 1;
	m_ppMeshes = static_cast<TSysMesh**>(tmalloc(sizeof(TSysMesh*), nullptr, -1));
	const unsigned int colour = (m_pDecal->m_uiFlags & FLAG_COLOURED) != 0
	                                ? GetColour(m_pDecal->m_oColour, m_pDecal->m_fAlpha)
	                                : GetWhite(m_pDecal->m_fAlpha);
	const float stepX = 1.0f / static_cast<float>(sizeX);
	const float stepZ = 1.0f / static_cast<float>(sizeZ);
	// Quirk `decal-size`: nothing splits a mesh whose numbers don't fit into 16 bits. Differs: writes no more than
	// that.
	const auto numVertices = static_cast<unsigned short>(countX * countZ);
	const auto numIndices = static_cast<unsigned short>((countZ - 1) * (countX + 1) * 2);
	TSysMesh* mesh = CreateMesh();
	m_ppMeshes[0] = mesh;
	mesh->Create(TSysMesh::FLAG_VERTICES_1 | TSysMesh::FLAG_INDICES_1 | TSysMesh::FLAG_STRIP, numVertices, numIndices);
	TSysMesh::LockBuffer buffer = {};
	mesh->Lock(&buffer);
	mesh->SetUnknown51((m_pDecal->m_uiFlags & FLAG_UNKNOWN_2) != 0);

	auto* vertices = static_cast<TerrainDecalVertex*>(buffer.oVertices.apStreams[0]);
	int vertex = 0;
	for (int z = z0; z <= z1; z++)
	{
		const float alongZ = static_cast<float>(z - z0) * stepZ;
		TVector2 uv0;
		TVector2 uv1;
		uv0.Lerp(uv00, uv01, alongZ);
		uv1.Lerp(uv10, uv11, alongZ);
		for (int x = x0; x <= x1; x++)
		{
			TVector2 uv;
			uv.Lerp(uv0, uv1, static_cast<float>(x - x0) * stepX);
			const float height = terrain->GetLODHeight(static_cast<float>(x), static_cast<float>(z));
			// Quirk `decal-lock`. Differs: checks it.
			if (vertices != nullptr && vertex < numVertices)
				vertices[vertex++] = {static_cast<float>(x), -0.1f - height, static_cast<float>(z), colour, uv.x, uv.y};
		}
	}

	// A strip, with the first vertex of each row and the last one of the next row twice.
	unsigned short* indices = buffer.oIndices.pIndices;
	int index = 0;
	const auto add = [&](int value)
	{
		if (indices != nullptr && index < numIndices)
			indices[index++] = static_cast<unsigned short>(value);
	};
	for (int row = 0; row < countZ - 1; row++)
	{
		const int first = row * countX;
		add(first);
		for (int x = 0; x < countX; x++)
		{
			add(first + x);
			add(first + x + countX);
		}
		add(first + 2 * countX - 1);
	}
	DecalMeshes::FinishMesh(*this, mesh, numVertices, numIndices);
	m_bBuilt = true;
}

} // namespace Toshi

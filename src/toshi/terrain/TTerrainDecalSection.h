#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/containers/TGenericDList.h"
#include "toshi/kernel/math/TVector2.h"

namespace jpog
{
class TerrainDecalPolyMesh;
}

namespace Toshi
{

class TMaterial;
class TSysMesh;
class TTerrainDecal;
class TTerrainSection;
class TVector3;

// The part of a TTerrainDecal over one terrain section (TTerrainInterface.dll): it clips the
// decal's polygon to the section and keeps the meshes built from it. Linked into the section's
// list and, through m_pNextInDecal, into the decal's. It builds the meshes when it is first drawn.
class TTerrainDecalSection : public TGenericDList::TNode
{
public:
	~TTerrainDecalSection();

	// Clips a polygon (positions and texture coordinates, `count` points) to the 2D planes
	// (x * normal.x + y * normal.y >= d, `planeCount` of them), writing the result and its size.
	// False when nothing is left. At most 16 points at any stage.
	static bool TSTDCALL ClipPolygon2D(TVector2* positions, TVector2* uvs, signed char count, TVector2* outPositions,
	                                   TVector2* outUVs, signed char& outCount, TVector3* planes,
	                                   signed char planeCount);
	// x * plane.x + y * plane.y - plane.z.
	static float TSTDCALL DistPointTo2DPlane(TVector2* point, TVector3* plane);

protected:
	friend class TTerrainDecal;
	friend class TTerrainSection;

	TTerrainDecalSection(TTerrainSection* section, TTerrainDecal* decal);

	TTerrainDecal* GetDecal();
	TMaterial* GetMaterial();
	// Destroys the meshes; they are built again when next drawn.
	void Invalidate();
	void Render();

private:
	enum : unsigned int
	{
		BUFFER_SIZE = 2000,
	};

	// Splits the polygon of `count` points at the end of the buffers into a fan of triangles in
	// its place, and moves both counts past them.
	void AddClippedPolyToBuffer(short& positionCount, short& uvCount, signed char count);
	// Along the triangles of the terrain, or as one polygon.
	void Tesselate();
	void NoTesselate();
	// From the first `count` points in the buffers.
	void BuildMeshes(int count);
	// A grid from (x0, z0) to (x1, z1), with the texture coordinates of its corners.
	void BuildMeshesQuickClip(int x0, int z0, int x1, int z1, const TVector2& uv00, const TVector2& uv10,
	                          const TVector2& uv01, const TVector2& uv11);
	void BuildMeshesFromPolyList();
	void SortDecalsByMaterial();

	// Ours; parts of the functions above and of Render.
	void ClipAndAdd(TVector3* planes, signed char planeCount, short& positionCount, short& uvCount);
	void FinishMesh(TSysMesh* mesh, int numVertices, int numIndices);
	void BuildSnappedMesh();
	bool BuildPolyMeshes(); // false if there are no triangles

	// Clipped triangles, shared by every decal section while its meshes are built.
	static TVector2 s_avGeomBuffer[BUFFER_SIZE];
	static TVector2 s_avUVBuffer[BUFFER_SIZE];

	TTerrainDecalSection* m_pNextInDecal;
	bool m_bBuilt;
	TTerrainSection* m_pSection;
	signed char m_iNumMeshes;
	TSysMesh** m_ppMeshes;
	TTerrainDecal* m_pDecal;
	unsigned char m_ui8LOD;                           // the section's level of detail the meshes were built for
	TDList<jpog::TerrainDecalPolyMesh> m_oPolyMeshes; // of TYPE_POLYS
};

JPOG_ASSERT_SIZE(TTerrainDecalSection, 0x2c);

} // namespace Toshi

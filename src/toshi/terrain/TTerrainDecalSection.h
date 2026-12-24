#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/containers/TGenericDList.h"
#include "toshi/kernel/math/TVector2.h"

namespace Toshi
{

class TMaterial;
class TResource;
class TTerrainDecal;
class TTerrainSection;
class TVector3;

// The part of a TTerrainDecal over one terrain section (TTerrainInterface.dll): it clips the
// decal's polygon to the section and keeps the meshes built from it. Linked into the section's
// list and, through m_pNextInDecal, into the decal's. The mesh building and drawing are not
// reimplemented yet (they need the renderer).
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

private:
	enum : unsigned int
	{
		BUFFER_SIZE = 2000,
	};

	// Splits the polygon of `count` points at the end of the buffers into a fan of triangles in
	// its place, and moves both counts past them.
	void AddClippedPolyToBuffer(short& positionCount, short& uvCount, signed char count);
	void BuildMeshesFromPolyList();
	void SortDecalsByMaterial();

	// Clipped triangles, shared by every decal section while its meshes are built.
	static TVector2 s_avGeomBuffer[BUFFER_SIZE];
	static TVector2 s_avUVBuffer[BUFFER_SIZE];

	TTerrainDecalSection* m_pNextInDecal;
	bool m_bBuilt;
	TTerrainSection* m_pSection;
	signed char m_iNumMeshes;
	TResource** m_ppMeshes;
	TTerrainDecal* m_pDecal;
	unsigned char m_ui8LOD;                    // the section's level of detail the meshes were built for
	TDList<TGenericDList::TNode> m_oMeshNodes; // TYPE_POLYS meshes
};

JPOG_ASSERT_SIZE(TTerrainDecalSection, 0x2c);

} // namespace Toshi

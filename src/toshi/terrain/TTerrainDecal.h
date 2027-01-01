#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/containers/TQList.h"
#include "toshi/kernel/math/TMatrix44.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector3.h"

namespace jpog
{
struct DecalMeshes;
}

namespace Toshi
{

class TLightingNode;
class TMaterial;
class TTerrainDecalSection;
class TTerrainInterface;

// A decal laid over the terrain (TTerrainInterface.dll): a convex polygon (or a rectangle) in the
// x/z plane with its texture coordinates, split into one TTerrainDecalSection per terrain section
// it touches. Created and destroyed by TTerrainInterface::CreateDecal/DestroyDecal.
//
// The type (bits 28-30 of the flags, our names): TYPE_TESSELATED follows the terrain's triangles,
// TYPE_FLAT is one polygon per section, TYPE_MESH is drawn by the section's meshes and TYPE_POLYS
// from a list of triangles (AddTriangeToPolyList).
class TTerrainDecal
{
public:
	enum : unsigned int
	{
		TYPE_MASK = 0x70000000,
		TYPE_TESSELATED = 0x00000000,
		TYPE_FLAT = 0x10000000,
		TYPE_SNAPPED = 0x20000000, // corners rounded down to whole units (see the constructor)
		TYPE_MESH = 0x30000000,
		TYPE_POLYS = 0x40000000,
	};

	// One triangle of a TYPE_POLYS decal.
	class APoly : public TQList<APoly>::TNode
	{
	public:
		TVector2 m_aPositions[3];
		TVector2 m_aUVs[3];
		unsigned int m_auiValues[3];
	};

	unsigned int GetType();
	unsigned int GetFlags();
	float GetAlpha();
	void SetAlpha(float alpha);
	void SetZBias(int bias);
	void SetColour(const TVector3& colour);
	void SetMaterial(TMaterial* material);
	void SetLightingNode(TLightingNode* node);
	// Rebuilds the meshes of every section of the decal when next drawn.
	void Invalidate();

	unsigned int GetNumPolys();
	TQList<APoly>& GetPolyList();
	void AddTriangeToPolyList(TVector2& position0, TVector2& position1, TVector2& position2, TVector2& uv0,
	                          TVector2& uv1, TVector2& uv2, unsigned int value0, unsigned int value1,
	                          unsigned int value2);
	// Removes the triangles whose second position is `position`.
	void RemoveTrisWithMatchingPos2(TVector2& position);
	void ClearPolyList();
	// Frees the triangles kept for reuse.
	static void TSTDCALL ClearPolyFreeList();

protected:
	friend class TTerrainDecalSection;
	friend class TTerrainInterface;
	friend class TTerrainSection;
	friend struct jpog::DecalMeshes;

	// A polygon of `count` points (x/z) and texture coordinates. Points outside the height field
	// are moved onto its edge.
	TTerrainDecal(TTerrainInterface* terrain, unsigned int flags, TVector2* positions, TVector2* uvs, signed char count,
	              TMaterial* material, const TVector3& colour, int zBias, float alpha, TLightingNode* lightingNode);
	// A rectangle of `size` centred on `centre`, textured once over it.
	TTerrainDecal(TTerrainInterface* terrain, unsigned int flags, const TVector2& centre, const TVector2& size,
	              TMaterial* material, const TVector3& colour, int zBias, float alpha, TLightingNode* lightingNode);
	~TTerrainDecal();

private:
	static TQList<APoly> m_oPolyFreeList;

	TVector2* m_pPositions; // the polygon's, in one allocation with m_pUVs
	TVector2* m_pUVs;
	signed char m_iNumPoints;
	TMaterial* m_pMaterial;
	TTerrainInterface* m_pTerrain;
	TVector3 m_oColour;
	float m_fAlpha;
	TVector2 m_oMin; // the polygon's bounds (x, z)
	TVector2 m_oMax;
	int m_iZBias;
	unsigned int m_uiFlags;
	TLightingNode* m_pLightingNode;
	TMatrix44 m_oUVMatrix;             // rectangles: world x/z to texture coordinates
	TTerrainDecalSection* m_pSections; // linked through TTerrainDecalSection::m_pNextInDecal
	TQList<APoly> m_oPolys;
	unsigned int m_uiNumPolys = 0;
};

JPOG_ASSERT_SIZE(TTerrainDecal::APoly, 0x44);
JPOG_ASSERT_SIZE(TTerrainDecal, 0x90);

} // namespace Toshi

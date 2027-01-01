#pragma once

#include "common/layout.h"
#include "toshi/kernel/containers/TGenericDList.h"
#include "toshi/render/TSysMesh.h"
#include "toshi/terrain/TTerrainDecal.h"

namespace Toshi
{
class TTerrainInterface;
}

namespace jpog
{

// A mesh of a TYPE_POLYS decal section, made from the decal's list of triangles. The original has no exports for it.
class TerrainDecalPolyMesh : public Toshi::TGenericDList::TNode
{
public:
	static TerrainDecalPolyMesh* Make();
	// Destroys the mesh too.
	void Destroy();

	// Creates and locks the mesh, for up to `numPolys` triangles.
	void Create(short numPolys, int zBias, Toshi::TMaterial* material);
	bool HasSpace() const;
	void Add(const Toshi::TTerrainDecal::APoly& poly, const Toshi::TTerrainInterface& terrain);
	void Unlock();
	void Render();

private:
	TerrainDecalPolyMesh() = default;

	Toshi::TSysMesh* m_pMesh = nullptr;
	unsigned int m_uiNumVertices = 0;
	unsigned int m_uiNumIndices = 0;
	Toshi::TSysMesh::LockBuffer m_oBuffer = {};
	unsigned short* m_pIndices = nullptr;
	void* m_pVertices = nullptr;
};

JPOG_ASSERT_SIZE(TerrainDecalPolyMesh, 0x4C);

} // namespace jpog

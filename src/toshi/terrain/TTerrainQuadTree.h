#pragma once

// The culling quad tree of the terrain interface (TTerrainInterface::m_pQuadTree). The original
// has no exports for it: its constructor, destructor, update and cull are internal functions of
// TTerrainInterface.dll, so ours live in namespace jpog.

#include "common/layout.h"
#include "toshi/kernel/math/TAABox.h"

namespace Toshi
{
class TPlane;
class TTerrainInterface;
class TTerrainSection;
} // namespace Toshi

namespace jpog
{

class TerrainQuadTree
{
public:
	// A node: the box around its children and up to four children, sections when the node is on
	// the lowest level (SECTIONS in m_uiFlags), nodes otherwise. Children are in the order
	// (x, z) = (0, 0), (1, 0), (0, 1), (1, 1); missing ones (at the field's edges) are null.
	struct Node
	{
		static constexpr unsigned int SECTIONS = 0x80000000;

		Toshi::TAABox m_oBox;
		unsigned int m_uiFlags;
		Node* m_pParent;
		void* m_apChildren[4];
	};

	// Builds the tree over the terrain's sections (its height field and sections must exist) and
	// computes every box. The nodes are stored level by level, the root first; the terrain must be
	// larger than 2x2 sections.
	explicit TerrainQuadTree(Toshi::TTerrainInterface* terrain);
	~TerrainQuadTree();

	TerrainQuadTree(const TerrainQuadTree&) = delete;
	TerrainQuadTree& operator=(const TerrainQuadTree&) = delete;

	// Recomputes the bounds of the sections in [x0, x1) x [z0, z1) and the boxes above them.
	void Update(unsigned int x0, unsigned int z0, unsigned int x1, unsigned int z1);
	// See TTerrainInterface::CullTerrain.
	void Cull(Toshi::TPlane* planes, unsigned int planeCount, Toshi::TTerrainSection** sections, unsigned int planeMask,
	          Toshi::TPlane* extraPlanes, int extraMask);

private:
	struct CullContext;

	static void UpdateNode(Node* node);
	static void CullNode(const CullContext& context, Node* node, unsigned int mask);

	unsigned int m_uiNodeCount;
	Toshi::TTerrainInterface* m_pTerrain;
	Node* m_pNodes;
};

JPOG_ASSERT_SIZE(TerrainQuadTree::Node, 0x30);

} // namespace jpog

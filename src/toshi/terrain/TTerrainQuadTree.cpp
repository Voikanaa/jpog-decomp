#include "toshi/terrain/TTerrainQuadTree.h"

#include "toshi/kernel/math/TPlane.h"
#include "toshi/kernel/memory/TMemory.h"
#include "toshi/terrain/THeightField.h"
#include "toshi/terrain/TTerrainInterface.h"
#include "toshi/terrain/TTerrainSection.h"

#include <new>

namespace jpog
{

using Toshi::TAABox;
using Toshi::THeightField;
using Toshi::TPlane;
using Toshi::TTerrainSection;

struct TerrainQuadTree::CullContext
{
	TPlane* m_pPlanes;
	unsigned int m_uiPlaneCount;
	TTerrainSection** m_ppSections;
	TPlane* m_pExtraPlanes;
	int m_iExtraMask;
};

TerrainQuadTree::TerrainQuadTree(Toshi::TTerrainInterface* terrain)
{
	m_pTerrain = terrain;
	const THeightField* field = terrain->GetHeightField();

	// One node per 2x2 group of the level below, up to a single root.
	unsigned int count = 0;
	for (unsigned int w = field->GetFieldSectionsX(), h = field->GetFieldSectionsZ(); w != 1 || h != 1;)
	{
		w = (w + 1) >> 1;
		h = (h + 1) >> 1;
		count += w * h;
	}
	m_uiNodeCount = count;
	m_pNodes = static_cast<Node*>(::tmalloc(static_cast<int>(count * sizeof(Node)), nullptr, -1));
	if (m_pNodes == nullptr)
		return;
	for (unsigned int i = 0; i < count; i++)
	{
		Node* node = new (&m_pNodes[i]) Node;
		node->m_uiFlags = 0;
		node->m_pParent = nullptr;
		for (void*& child : node->m_apChildren)
			child = nullptr;
	}

	// The lowest level (at the end of the array) holds the sections.
	const unsigned int sectionsX = field->GetFieldSectionsX();
	const unsigned int sectionsZ = field->GetFieldSectionsZ();
	unsigned int w = (sectionsX + 1) >> 1;
	unsigned int h = (sectionsZ + 1) >> 1;
	const unsigned int parentW = (w + 1) >> 1;
	Node* children = m_pNodes + m_uiNodeCount - h * w;
	Node* current = children - ((h + 1) >> 1) * parentW;
	for (unsigned int z = 0; z < sectionsZ; z++)
	{
		for (unsigned int x = 0; x < sectionsX; x++)
		{
			Node* node = children + (z >> 1) * w + (x >> 1);
			node->m_apChildren[(x & 1) | (z & 1) * 2] = terrain->GetSection(x, z);
			node->m_pParent = current + (z >> 2) * parentW + (x >> 2);
			node->m_uiFlags = Node::SECTIONS;
		}
	}

	// Then each level of nodes, up to the root.
	unsigned int parentWidth;
	unsigned int parentHeight;
	do
	{
		parentWidth = (w + 1) >> 1;
		parentHeight = (h + 1) >> 1;
		const unsigned int grandWidth = (parentWidth + 1) >> 1;
		Node* grand = current == m_pNodes ? nullptr : current - ((parentHeight + 1) >> 1) * grandWidth;
		Node* child = children;
		for (unsigned int z = 0; z < h; z++)
		{
			for (unsigned int x = 0; x < w; x++)
			{
				Node* parent = current + (z >> 1) * parentWidth + (x >> 1);
				parent->m_apChildren[(x & 1) | (z & 1) * 2] = child++;
				parent->m_pParent = grand == nullptr ? nullptr : grand + (z >> 2) * grandWidth + (x >> 2);
				parent->m_uiFlags = 0;
			}
		}
		children = current;
		current = grand;
		w = parentWidth;
		h = parentHeight;
	} while (parentWidth != 1 || parentHeight != 1);

	Update(0, 0, sectionsX, sectionsZ);
}

TerrainQuadTree::~TerrainQuadTree()
{
	if (m_pNodes != nullptr)
		::tfree(m_pNodes);
}

void TerrainQuadTree::Update(unsigned int x0, unsigned int z0, unsigned int x1, unsigned int z1)
{
	const THeightField* field = m_pTerrain->GetHeightField();
	unsigned int w = field->GetFieldSectionsX();
	unsigned int h = field->GetFieldSectionsZ();
	Node* level = m_pNodes + m_uiNodeCount;
	for (unsigned int z = z0; z < z1; z++)
	{
		for (unsigned int x = x0; x < x1; x++)
			m_pTerrain->GetSection(x, z)->ComputeBounds(m_pTerrain);
	}
	while (w != 1 || h != 1)
	{
		x0 >>= 1;
		z0 >>= 1;
		x1 = (x1 + 1) >> 1;
		z1 = (z1 + 1) >> 1;
		w = (w + 1) >> 1;
		h = (h + 1) >> 1;
		level -= w * h;
		for (unsigned int z = z0; z < z1; z++)
		{
			for (unsigned int x = x0; x < x1; x++)
				UpdateNode(level + z * w + x);
		}
	}
}

void TerrainQuadTree::UpdateNode(Node* node)
{
	TAABox boxes[4];
	unsigned int count = 0;
	if ((node->m_uiFlags & Node::SECTIONS) == 0)
	{
		for (void* child : node->m_apChildren)
		{
			if (child != nullptr)
				boxes[count++] = static_cast<Node*>(child)->m_oBox;
		}
	}
	else
	{
		for (void* child : node->m_apChildren)
		{
			if (child != nullptr)
				static_cast<TTerrainSection*>(child)->GetBox(boxes[count++]);
		}
	}
	node->m_oBox.BoxUnion(boxes, count);
}

void TerrainQuadTree::Cull(TPlane* planes, unsigned int planeCount, TTerrainSection** sections, unsigned int planeMask,
                           TPlane* extraPlanes, int extraMask)
{
	*sections = nullptr;
	if (m_pNodes == nullptr)
		return;
	const CullContext context = {planes, planeCount, sections, extraPlanes, extraMask};
	CullNode(context, m_pNodes, planeMask);
}

void TerrainQuadTree::CullNode(const CullContext& context, Node* node, unsigned int mask)
{
	// The last child is handled by the loop rather than by recursion.
	for (;;)
	{
		if (mask == 0)
		{
			// Entirely inside: every section below is visible.
			if ((node->m_uiFlags & Node::SECTIONS) != 0)
			{
				for (void* child : node->m_apChildren)
				{
					if (auto* section = static_cast<TTerrainSection*>(child))
					{
						section->SetSystemFlags(section->GetFlags() & ~0x3fu);
						section->InsertInList(context.m_ppSections);
					}
				}
				return;
			}
			for (int i = 0; i < 3; i++)
			{
				if (node->m_apChildren[i] != nullptr)
					CullNode(context, static_cast<Node*>(node->m_apChildren[i]), 0);
			}
			node = static_cast<Node*>(node->m_apChildren[3]);
			if (node == nullptr)
				return;
			continue;
		}

		// Planes the box is entirely in front of are dropped from the mask; behind one, it is culled.
		unsigned int plane = 0;
		unsigned int bit = 1;
		for (; plane < context.m_uiPlaneCount; plane++, bit <<= 1)
		{
			if ((bit & mask) == 0)
				continue;
			const TPlane::PlaneComparison side = node->m_oBox.ComparePlane(context.m_pPlanes[plane]);
			if (side == TPlane::PlaneComparison_Positive)
				mask ^= bit;
			else if (side == TPlane::PlaneComparison_Negative)
				break;
		}
		if (plane != context.m_uiPlaneCount)
			return;

		if ((node->m_uiFlags & Node::SECTIONS) != 0)
		{
			for (void* child : node->m_apChildren)
			{
				auto* section = static_cast<TTerrainSection*>(child);
				if (section == nullptr)
					continue;
				int result =
				    section->SectionFrustumCheck(context.m_pPlanes, context.m_uiPlaneCount, static_cast<int>(mask), -1);
				if (result < 0)
					continue;
				if ((context.m_iExtraMask & result) != 0)
				{
					result = section->SectionFrustumCheck(context.m_pExtraPlanes, context.m_uiPlaneCount, result,
					                                      context.m_iExtraMask);
					if (result < 0)
						continue;
				}
				section->SetSystemFlags((section->GetFlags() & ~0x3fu) | static_cast<unsigned int>(result));
				section->InsertInList(context.m_ppSections);
			}
			return;
		}
		for (int i = 0; i < 3; i++)
		{
			if (node->m_apChildren[i] != nullptr)
				CullNode(context, static_cast<Node*>(node->m_apChildren[i]), mask);
		}
		node = static_cast<Node*>(node->m_apChildren[3]);
		if (node == nullptr)
			return;
	}
}

} // namespace jpog

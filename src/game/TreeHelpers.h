#pragma once

#include "game/ATreeManager.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/kernel/math/TVector3.h"

// For the files of ATreeManager: the places of its cache, and how trees move.

namespace jpog
{

constexpr int TREE_CACHE_SIZE = 32; // sections in each direction

inline unsigned int GetTreeCellIndex(int sectionX, int sectionZ)
{
	constexpr int MASK = TREE_CACHE_SIZE - 1;
	return static_cast<unsigned int>((sectionX & MASK) + (sectionZ & MASK) * TREE_CACHE_SIZE);
}

struct TreeWind
{
	Toshi::TVector3 axis; // the trees turn around it, in their own coordinates; z is 0
	float strength;
};

TreeWind GetTreeWind(const Toshi::TVector3& position);

// An upright model (`half` is x and w of that rotation) that leans with the wind, before it gets its direction.
Toshi::TQuaternion GetLeaningTree(float half, const Toshi::TVector3& axis, float sway, float strength);

// Whether a tree is in the cell of 8x8 metres, or on its edge.
inline bool IsTreeInCell(const Toshi::TVector3& position, float left, float top)
{
	return position.x >= left && position.x <= left + 8.0f && position.z >= top && position.z <= top + 8.0f;
}

// Parts of ATreeManager::OnUpdate.
struct TreeAnimator
{
	static bool Update(ATreeManager& manager, TreeAnimation& animation, float deltaTime); // false when it is over
	// Something walks past one of the first trees of the section; false if the tree doesn't move.
	static bool Swing(ATreeManager& manager, ATreeManager::ATreeNode& tree, TreeAnimation& animation, int number);
};

} // namespace jpog

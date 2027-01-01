#pragma once

#include "common/abi.h"
#include "toshi/kernel/containers/TQList.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/kernel/math/TVector3.h"

namespace Toshi
{
class TCString;
} // namespace Toshi

// Has all trees (SimJP.exe). Not written yet: only what finished code uses.
class ATreeManager
{
public:
	enum TREEGROUP : int // our name
	{
		TREEGROUP_NONE = 4
	};

	enum TREETYPE : int // our names
	{
		TREETYPE_PALEO,
		TREETYPE_MODERN
	};

	enum TREEANIMATIONTYPE : int // our names
	{
		TREEANIMATION_REMOVE = 2,
		TREEANIMATION_UNIT = 3 // something large walks past
	};

	class ATreeNode : public Toshi::TQList<ATreeNode>::TNode
	{
	public:
		~ATreeNode() { Remove(); }

		// Our names.
		Toshi::TVector3 m_vPosition;
		Toshi::TQuaternion m_oRotation;
		float m_fScale;
		signed char m_iDirection; // 127 is half a turn
		unsigned char m_uiType;
	};

	// A tree between the corners; false if there is none.
	bool GetType1PointInRegion(int left, int top, int right, int bottom, Toshi::TVector3& position);
	bool GetNextType1PointInRegion(Toshi::TVector3& position);
	// Moves the trees at a place; `from` and `direction` are those of what does it.
	int GetVisibleTreeCount(); // when they were drawn last
	void ApplyAnimation(unsigned int x, unsigned int z, TREEANIMATIONTYPE type, float strength,
	                    const Toshi::TVector3& from, const Toshi::TVector3& direction, float);
	void ResetCacheRegion(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom, bool);
	void CalcSteepness(unsigned int sectionX, unsigned int sectionZ);
	void ReduceDensity(unsigned int x, unsigned int z, unsigned int amount);
	// In the whole park. The trees only change their looks with `isShown`.
	void ReduceEntireDensity(unsigned int amount, bool isShown);
	void IncreaseEntireDensity(unsigned int amount, bool isShown);

	// The trees of a cell of 8x8.
	void PlaceTrees(unsigned int x, unsigned int z, TREETYPE type);
	void RemoveTrees(unsigned int x, unsigned int z);
	void SetInvalidColour(unsigned int x, unsigned int z); // until ResetInvalidColour
	void ResetInvalidColour();

	// These give trees that aren't in the park yet, or null.
	TREEGROUP GetTreeGroupEnum(const Toshi::TCString& name);
	ATreeNode* CreateTreeNodeFromGroup(TREEGROUP group, unsigned int seed, const Toshi::TVector3& position);
	ATreeNode* CreateTreeNodeByTreeName(const Toshi::TCString& name, const Toshi::TVector3& position);

	void AddBuildingTrees(Toshi::TQList<ATreeNode>& trees);
	void RemoveBuildingTrees(Toshi::TQList<ATreeNode>& trees);
};

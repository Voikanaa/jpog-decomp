#pragma once

#include "common/abi.h"
#include "game/ATreeDistribution.h"
#include "game/AUnitProxy.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/kernel/containers/TManagedPtr.h"
#include "toshi/kernel/containers/TQList.h"
#include "toshi/kernel/math/TPlane.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/strings/TCString.h"

#include <deque>
#include <list>
#include <memory>
#include <vector>

class AFireParticles;
class AGeom;
class ASimJPHeightFieldGeneration;
struct AInstanceNode;

namespace Toshi
{
class TLightingNode;
class TScene;
} // namespace Toshi

namespace jpog
{

// A section of the park whose trees are in the cache, or an empty place of it. Places repeat every 32 sections.
struct TreeCell
{
	int x = 0;
	int z = 0;
	bool isFilled = false;
	bool isVisible = false; // drawn in this frame
};

// Trees of 8x8 metres that move.
struct TreeAnimation
{
	static constexpr int MAX_KNOCKS = 4; // only the first trees of the cell

	int x;
	int z;
	int type; // ATreeManager::TREEANIMATIONTYPE
	float time;
	float strength;
	float radius; // of what knocks against them
	Toshi::TVector3 from;
	Toshi::TVector3 direction;
	float knockTimes[MAX_KNOCKS]; // or negative
	Toshi::TVector3 knockAxes[MAX_KNOCKS];
};

// A section that burns, with up to three fires.
struct BurningTrees
{
	static constexpr int MAX_FIRES = 3;

	int x;
	int z;
	float time = 0.0f;
	AFireParticles* fires[MAX_FIRES] = {};
};

struct TreeAnimator;

} // namespace jpog

namespace jpog::test
{
struct TreeAccess;
} // namespace jpog::test

// Has all trees (SimJP.exe). The terrain knows which cells of 8x8 metres have trees, this class how dense they are. The
// trees themselves follow from that and from Data/TreeDist.ini: they are made again when a section of 16x16 metres
// comes into view, and only exist as long as no other one needs its place in the cache. There are two types of points
// for trees; those of type 2 (ferns) were given up: they are read, but never drawn.
class ATreeManager : public Toshi::TTask
{
	JPOG_DECLARE_GAME_CLASS()

	friend struct jpog::TreeAnimator;
	friend struct jpog::test::TreeAccess;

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
		TREEANIMATION_NONE = 0,
		TREEANIMATION_GROW = 1,
		TREEANIMATION_REMOVE = 2,
		TREEANIMATION_UNIT = 3 // something large walks past
	};

	enum TREEGLOBALANIMATIONTYPE : int // our names
	{
		TREEGLOBALANIMATION_WIND,
		TREEGLOBALANIMATION_NONE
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

	// Where an island's trees would be, for its picture in the menu: a bit for each cell.
	class ATreeRegionsPreview
	{
	public:
		// Without any trees. The sizes are those of the island, in metres.
		ATreeRegionsPreview(int width, int depth, ASimJPHeightFieldGeneration* heights);
		ATreeRegionsPreview(const ATreeRegionsPreview&) = delete;
		ATreeRegionsPreview& operator=(const ATreeRegionsPreview&) = delete;

		bool IsSet(int x, int z) const; // in metres
		void Set(int x, int z);
		void Clear();

		ASimJPHeightFieldGeneration* m_pHeights;

	private:
		unsigned int GetGroup(int x, int z) const;
		unsigned int GetMask(int x, int z) const;

		int m_iWidth; // in groups of 4x4 cells
		int m_iHeight;
		std::vector<unsigned short> m_aBits;
	};

	ATreeManager();
	ATreeManager(const ATreeManager&) = delete;
	ATreeManager& operator=(const ATreeManager&) = delete;
	~ATreeManager() override;

	bool Create() override;
	using TTask::Create;
	void OnActivate() override;
	void OnDeactivate() override;
	bool Initialise(); // a new park: plants the trees
	bool Destroy();

	// Plants trees on the terrain of `manager`, or only marks them in the preview if that is null.
	static void TSTDCALL GenererateTreeRegions(ATreeManager* manager, unsigned int seed, int width, int depth,
	                                           ATreeRegionsPreview* preview, int clumpingPoints, int clumpingDistance,
	                                           float chanceOutsideClump, float chanceOnFlatGround,
	                                           float chanceOnSteepGround, float chanceHigh, float noise);

	// A tree between the corners; false if there is none. Finds only those in the cache.
	bool GetType1PointInRegion(int left, int top, int right, int bottom, Toshi::TVector3& position);
	bool GetNextType1PointInRegion(Toshi::TVector3& position);
	Toshi::TQList<ATreeNode>& GetType1InUISquare(int x, int z);
	int GetVisibleTreeCount();                        // when they were drawn last; counts each twice
	float GetTreeMagnitude(int x, int z, int radius); // how dense they are, from 0 to 1

	// Moves the trees at a place; `from` and `direction` are those of what does it. A strength of 0 or less is the
	// usual one.
	void ApplyAnimation(unsigned int x, unsigned int z, TREEANIMATIONTYPE type, float strength,
	                    const Toshi::TVector3& from, const Toshi::TVector3& direction, float radius);
	void ApplyGlobalAnimation(float deltaTime, TREEGLOBALANIMATIONTYPE type, float strength); // ignores the strength
	void BurnTrees(unsigned int x, unsigned int z);

	// The trees of these sections are made again.
	void ResetEntireCache();
	void ResetCachePos(unsigned int x, unsigned int z, bool);
	void ResetCacheRegion(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom, bool);
	void ReinitTreeFadeDists();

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

	void Render(Toshi::TPlane* planes, unsigned int count);  // draws nothing: RenderScene does
	void RenderScene(Toshi::TScene& scene);                  // called by the ATreeSceneNode
	static Toshi::TLightingNode* TSTDCALL GetLightingNode(); // always null

	static int sm_iDefaultNoOfClumpingPoints;
	static int sm_iDefaultClumpingDist;
	static float sm_fDefaultChanceOfTreesOutsideClump;
	static float sm_fDefaultChanceOfTreesOnFlatGround;
	static float sm_fDefaultChanceOfTreesOnSteepGround;
	static float sm_fDefaultNoise;
	static float sm_fDefaultChanceOfAppearingHigh; // unused

protected:
	bool OnUpdate(float deltaTime) override;
	void UpdateBurningTrees(float deltaTime);

private:
	static constexpr int NUM_TREE_TYPES = 16;
	static constexpr int NUM_GROUPS = 3;
	static constexpr int NUM_ANGLES = 256;

	void CreateTreeData(); // reads Data/Trees.ini and loads the models
	ATreeNode* CreateTree(const Toshi::TCString& name);
	void CreateSteepnessBuffer();
	void CreateDensityBuffer();
	void InitializeSteepnessBuffer();
	void InitializeDensityBuffer();

	void FillCache(unsigned int x, unsigned int z, unsigned int cell); // with the trees of a section
	void FillType1Cache(unsigned int cell, unsigned short squareX, unsigned short squareZ);
	void FillType2Cache(unsigned int cell, unsigned short squareX, unsigned short squareZ); // does nothing
	void EmptyCache(unsigned int cell);

	void UpdateDinos(float deltaTime); // tells those that eat plants how much forest there is
	void PlayTreeKnockSound(ATreeNode& tree);

	// Draws the sections in a square that can be seen.
	void CheckVis(float x, float z, float halfWidth, float halfDepth, Toshi::TPlane* planes, unsigned int clipFlags);
	void RenderTreeList(Toshi::TQList<ATreeNode>& trees);
	bool IsVisible(Toshi::TPlane* planes, unsigned int count, const Toshi::TVector3& centre, float radius); // unused
	// These do nothing.
	void CheckVis(Toshi::TQList<ATreeNode>* trees, unsigned int, unsigned int);
	void SetAllVisibleTo(Toshi::TQList<ATreeNode>* trees, unsigned int cell, bool isVisible);
	void ResetVisibleTrees();
	void RenderCollisionBoxes(int, int, int, int);

	void QuickRotateQuatAroundPOSZ(Toshi::TQuaternion& rotation, float angle);
	void QuickRotateQuatAroundPOSZPackedAngle(Toshi::TQuaternion& rotation, signed char angle); // 127 is half a turn
	void QuickRotateQuatAroundPOSZSinCos(Toshi::TQuaternion& rotation, float sin, float cos);   // of half the angle

	static Toshi::TLightingNode* m_pLightingNode;
	static const AGeom* const ms_cpTreeCollisionGeom; // null

	ATreeDistribution m_oDistribution;
	// Of each type of tree
	Toshi::TCString m_asNames[NUM_TREE_TYPES];
	float m_afSways[NUM_TREE_TYPES] = {}; // in the wind
	float m_afRadii[NUM_TREE_TYPES] = {};
	AInstanceNode* m_apModels[NUM_TREE_TYPES] = {};
	Toshi::TCString m_asType2Names[1];
	Toshi::TCString m_asGroups[NUM_GROUPS];
	std::vector<unsigned char> m_aGroupTypes[NUM_GROUPS];

	// The cache
	std::unique_ptr<ATreeNode[]> m_pNodes;
	Toshi::TQList<ATreeNode> m_oFreeNodes;
	std::vector<jpog::TreeCell> m_aCells;
	std::unique_ptr<Toshi::TQList<ATreeNode>[]> m_pTrees; // of the cells
	std::vector<unsigned int> m_aVisibleCells;

	std::vector<unsigned char> m_aSteepness; // of each section; unused
	unsigned int m_uiSteepnessWidth = 0;
	std::vector<unsigned char> m_aDensities; // of each cell of 8x8
	unsigned int m_uiDensityWidth = 0;
	int m_iInvalidX = -1; // section
	int m_iInvalidZ = -1;

	Toshi::TQuaternion m_oUpright; // the models lie on their backs
	float m_afSines[NUM_ANGLES];   // of half the packed angles; the cosines are 64 later
	float m_fPackedToAngle;
	float m_fAngleToPacked;

	std::list<jpog::TreeAnimation> m_oAnimations;
	std::list<jpog::BurningTrees> m_oBurningTrees;
	std::vector<Toshi::TQList<ATreeNode>*> m_aBuildingTrees;
	std::deque<Toshi::TManagedPtr<AUnitProxy>> m_oDinosaurs; // that wait for UpdateDinos
	float m_fDinosaurTime = 10.0f;                           // until they are put there again

	// GetType1PointInRegion
	int m_iRegionTop = 0;
	int m_iRegionRight = 0;
	int m_iRegionBottom = 0;
	int m_iRegionX = 0;
	int m_iRegionZ = 0;
	int m_iRegionCell = -1; // -1 at the end
	Toshi::TQList<ATreeNode>::Iterator m_oRegionTree;

	Toshi::TPlane m_aPlanes[6]; // of what can be seen; they look inwards
	Toshi::TScene* m_pScene = nullptr;
};

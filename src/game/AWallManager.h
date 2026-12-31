#pragma once

#include "common/abi.h"
#include "game/AWallUnitNode.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/math/TPlane.h"
#include "toshi/kernel/math/TSphere.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/strings/TCString.h"

#include <array>
#include <cstddef>
#include <memory>
#include <vector>

namespace Toshi
{
class AWallSceneNode;
class TFile;
class TGFXFileInstanceObject;
class TPCString;
class TScene;
} // namespace Toshi

class AGeom;
class APrimWallManagerPlugin;
class ASaveData;
class AUnitFactoryUnitType;

namespace jpog
{
class WallNodes;
class WallRenderCache;
struct WallLoader;
namespace test
{
struct WallManagerAccess;
}
} // namespace jpog

// Has all fences of the park (SimJP.exe): sections of 8 with posts between them. A fence goes from place to place of a
// grid of 24, so three sections long, and has a corner or a crossing only there. Everything on this grid is at the
// centre of the terrain's cells of 8, where a post is; the sections are on the lines between the cells.
class AWallManager : public Toshi::TObject
{
public:
	enum WALLSIZE : int // our names
	{
		WALLSIZE_SMALL,
		WALLSIZE_MEDIUM,
		WALLSIZE_LARGE,
		WALLSIZE_NONE
	};

	enum WALLADDON_TYPE : int // our names
	{
		WALLADDON_GATE,
		WALLADDON_VENT,
		WALLADDON_HATCHERY,
		WALLADDON_SAFARI,
		WALLADDON_NONE
	};

	// Goes through the sections near a rectangle, in the terrain's units.
	class AreaIterator
	{
	public:
		AreaIterator() = default; // the end
		AreaIterator(const AWallManager& walls, int left, int top, int right, int bottom);

		AreaIterator& operator++();
		AWallUnitNode& operator*() const { return *m_apWalls[static_cast<std::size_t>(m_iIndex)]; }
		bool operator==(const AreaIterator& other) const = default;

	private:
		void GoToNextCell(); // or to the end
		bool FindWalls();    // those that belong to the cell

		const AWallManager* m_pManager = nullptr;
		int m_iLeft = 0;
		int m_iRight = 0;
		int m_iBottom = 0;
		int m_iX = -1;
		int m_iZ = -1;
		std::array<AWallUnitNode*, 2> m_apWalls = {};
		int m_iNumWalls = 0;
		int m_iIndex = 0;
	};

	AWallManager();
	AWallManager(const AWallManager&) = delete;
	AWallManager& operator=(const AWallManager&) = delete;
	~AWallManager() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	static AWallManager* TSTDCALL GetWallManager(); // or null
	bool Create();
	void Destroy();
	void ReinitWallFadeDists();

	// Finds fences. Positions are in the terrain's units.

	AWallUnitNode* GetWall(AUnit* unit); // or null
	// The section or building at a place. Without `isAny`, from the centre of a cell in a direction; otherwise near the
	// place. GetNextWall gives the next one of the last search.
	AWallUnitNode* GetWall(int x, int z, eWallDirEnum direction, bool isAny) const;
	AWallUnitNode* GetNextWall() const;
	AWallUnitNode* GetPost(int x, unsigned int z) const;
	void GetJoiningPosts(AWallUnitNode* wall, AWallUnitNode*& first, AWallUnitNode*& second) const; // can be null
	AWallUnitNode* GetAddonAtPos(int x, int z) const;
	AWallUnitNode* GetAddonConnectedToPost(const AWallUnitNode* post) const;
	// The closest one of the first posts that a search in growing squares finds. Dinosaurs only break straight parts.
	AWallUnitNode* GetClosestPost(int x, int z, int radius, bool onlyBreakable, bool preferNonElectric);
	AWallUnitNode* GetClosestDinoBreakWall(const Toshi::TVector3& position, int radius); // rather not an electric one
	AWallUnitNode* GetClosestWall(const Toshi::TVector3& position, int radius, bool onlyElectric, bool onlyBreakable);
	AWallUnitNode* GetClosestAddon(const Toshi::TVector3& position, int radius);
	AreaIterator AreaIteratorBegin(int left, int top, int right, int bottom);
	const AreaIterator& AreaIteratorEnd() const;
	bool FindRayIntersect(const Toshi::TVector3& origin, const Toshi::TVector3& direction, float maxDistance,
	                      AWallUnitNode*& wall, float& distance);
	const AGeom* GetCollisionGeom() const; // of all fences, or null

	// Breaking fences

	void BreakWall(AUnit& wall, AUnit* breaker); // the breaker can go through
	// The three sections between two places of the grid. The breaker can be null.
	void BreakWallSection(const Toshi::TVector3& position, AUnit* breaker);
	void SetFenceExclusionZone(AUnit& wall, bool isSet); // whether units keep away

	// Whole fences: all that is connected to a post

	// The section with the lowest health. If a section is missing, a node that isn't in the park stands for it;
	// or the post next to it, if `stopAtBroken`.
	AWallUnitNode* FindWeakestWall(AWallUnitNode* post, bool stopAtBroken);
	void UpgradeWall(AWallUnitNode* post, bool onlyElectricity, bool isElectric, bool isPaid, bool toLargest);
	int GetUpgradeCost(AWallUnitNode* post, bool toLargest);
	void PerformMaitenence(AWallUnitNode* wall); // repairs it, or builds what FindWeakestWall found missing
	int GetMaintenenceCost(AWallUnitNode* wall);
	void SetSurroundingElectricity(AWallUnitNode* post, bool isOn); // only close to it
	void SetAllSizes(WALLSIZE size);

	// Building and removing

	// Builds a fence, as far as there is a way that is at most `maxLengthScale` times as long as the shortest one.
	bool CreateWall(WALLSIZE size, Toshi::TVector3 from, Toshi::TVector3 to, float maxLengthScale);
	void DestroyWall(AWallUnitNode* wall, bool removeFromPosts, bool isBroken); // a section takes a building's place
	void DestroyPost(AWallUnitNode* post, bool withWalls);
	// Puts a building in the place of a section: `unit`, or a new one. Returns its node.
	AWallUnitNode* ChangeWallIntoAddon(AWallUnitNode* wall, WALLADDON_TYPE type, bool isTurned, AUnit* unit);
	AWallUnitNode* AddWall(WALLTYPE type, const Toshi::TVector3& position, const Toshi::TVector3& facing);
	AWallUnitNode* AddPost(WALLTYPE type, const Toshi::TVector3& position, const Toshi::TVector3& facing);
	AWallUnitNode* AddAddon(AUnitBuilding* unit, WALLTYPE type, const Toshi::TVector3& position,
	                        const Toshi::TVector3& facing);
	void DestroyAllUnits();
	void SafeDestroyAllPosts(); // one after the other, with what is connected
	void RefreshWallHeights(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom);
	void ResetAllPostHeights();
	// Whether a post can have these exits: bits as in AWallUnitNode::GetExits.
	bool IsValidJoin(unsigned int exits, unsigned int newExits) const;

	static void TSTDCALL ClearUpgradeFlag();
	static bool TSTDCALL UpgradeDone(); // since ClearUpgradeFlag

	int GetNumWallsAllowed();
	int GetWallCount();
	void SetCurWallType(WALLSIZE size); // of new parts
	WALLSIZE GetCurWallSize() const;
	WALLSIZE GetWallSectionSize(const Toshi::TPCString& name); // of the unit
	WALLADDON_TYPE GetWallAddonType(const Toshi::TPCString& name);
	AUnitFactoryUnitType* GetTypeInfoForAddon(WALLADDON_TYPE type);
	const char* GetIniNameForAddon(WALLADDON_TYPE type);
	const Toshi::TQList<AWallUnitNode>* GetPostList(); // one list for each square of 64
	int GetPostListTotalLength();
	int GetPostListWidth();
	void CheckIfValid(); // does nothing

	// Saving: a binary file with the parts, but without the buildings

	bool Serialise(ASaveData& data);
	bool Deserialise(ASaveData& data);
	void WriteSaveData(Toshi::TFile* file);
	void ReadSaveData(Toshi::TFile* file); // of the first version
	void ReadSaveDataV11(Toshi::TFile* file);

	// Drawing. The fences of each block of 32x32 are only looked up again when it is dirty.

	void SetRenderBufDirty(unsigned int x, unsigned int z);
	void SetRenderBufDirty(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom);
	void PrecacheModel(WALLTYPE type); // does nothing
	void RenderScene(Toshi::TScene& scene);
	void Render(Toshi::TPlane* planes, unsigned int clipFlags);
	void RenderModel(AWallUnitNode* wall);
	// Lights a part as what can't be built. There are four at most; null as the wall removes the light from all of
	// them.
	void SetSelectedWall(AWallUnitNode* wall, int index);
	Toshi::TGFXFileInstanceObject* GetWallModel(unsigned int type);
	static Toshi::TScene* TSTDCALL GetScene(); // that RenderScene got last
	static float TSTDCALL GetModelYRot(eWallDirEnum direction);

	static const Toshi::TCString sm_aszWallNames[WALLTYPE_COUNT]; // the unit types and models
	static const Toshi::TSphere sm_aszWallVisSpheres[WALLTYPE_COUNT];

private:
	friend class AWallLayingState;
	friend class jpog::WallRenderCache;
	friend struct jpog::WallLoader;
	friend struct jpog::test::WallManagerAccess;

	class ARenderList; // what a block shows

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void InsertNewWallNode(AWallUnitNode& node);
	void SortWalls();

	AWallUnitNode* CreateWallUnit(const Toshi::TVector2& start, eWallDirEnum from, eWallDirEnum direction,
	                              unsigned int exits, bool isPaid);
	AWallUnitNode* CreatePostUnit(const Toshi::TVector2& position, eWallDirEnum from, eWallDirEnum direction,
	                              unsigned int exits);
	void PlaceGateOverSafariNetwork(Toshi::TVector2& position);
	void RemoveWallDirFromPost(eWallDirEnum direction, const Toshi::TVector3& wallPosition, AWallUnitNode* post);
	void RecalcPost(AWallUnitNode* post);
	WALLTYPE GetPostType(unsigned int exits, Toshi::TVector3& facing, Toshi::TCString& name);
	WALLTYPE CalcTypeOfFence(eWallDirEnum direction, Toshi::TCString& name);
	void SetPostHeight(AWallUnitNode* post);
	void SetFenceHeight(AWallUnitNode* wall);
	// Collects the straight parts of a new fence to update the ways of units around them.
	void RecalcPathfinding(Toshi::TVector2& position, eWallDirEnum direction, bool isLast);

	eWallDirEnum GetDirection(const Toshi::TVector2& from, const Toshi::TVector2& to);
	void AddExit(unsigned int& exits, eWallDirEnum direction);
	bool IsWallOn45DegAngle(unsigned int exits) const; // the opposite, in fact
	void ConvertEnumDirToVector(eWallDirEnum direction, Toshi::TVector3& vector);
	unsigned char RotateExitsFromTop(unsigned char exits, eWallDirEnum direction);

	void FillCache(ARenderList& list, unsigned int left, unsigned int top, unsigned int right, unsigned int bottom);
	void CullQuadTree(float x, float z, float halfWidth, float halfDepth, Toshi::TPlane* planes,
	                  unsigned int clipFlags);
	void RenderCollisionBox(const AWallUnitNode& wall); // does nothing

	static int m_uiBlockWidth;
	static int m_uiWallLength;
	static int m_uiPostSize;
	static bool sm_bUpgradeDone;
	friend class AMission;
	static Toshi::TScene* m_pScene;
	static AWallManager* sm_pThis;
	static float sm_fModelYRot[WALLDIR_COUNT];
	static const unsigned int sm_uiRenderTerToCacheShift;
	static const unsigned int sm_uiRenderCacheWidthShift;
	static const unsigned int sm_uiRenderCacheWidth;
	static const unsigned int sm_uiRenderCacheWidthMask;

	std::unique_ptr<jpog::WallNodes> m_pNodes;
	WALLSIZE m_eSize = WALLSIZE_SMALL;
	std::array<int, WALLSIZE_NONE> m_aiBuildCost = {};
	int m_iNumWallsAllowed = 100;
	bool m_bHasBrokenPost = false;
	AWallUnitNode m_oMissingWall; // see FindWeakestWall

	// The straight part that RecalcPathfinding has collected.
	bool m_bHasStraightPart = false;
	eWallDirEnum m_eStraightDir = WALLDIR_POSZ;
	Toshi::TVector2 m_oStraightStart;

	std::unique_ptr<APrimWallManagerPlugin> m_pPrim;
	std::unique_ptr<AGeom> m_pGeom;

	std::array<Toshi::TGFXFileInstanceObject*, WALLTYPE_COUNT> m_apModels = {};
	std::unique_ptr<jpog::WallRenderCache> m_pRenderCache;
};

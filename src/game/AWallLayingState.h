#pragma once

#include "common/layout.h"
#include "game/AScrollingState.h"
#include "game/AWallBlockPath.h"
#include "game/AWallManager.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector3.h"

#include <memory>

class AAnimatableObject;

namespace Toshi
{
class TResource;
}

// The player builds fences (SimJP.exe): chooses the start, then the end, which is the start of the next fence. Models
// of the posts and sections show the way between them.
class AWallLayingState : public AScrollingState
{
	JPOG_DECLARE_GAME_CLASS()

public:
	explicit AWallLayingState(AWallManager::WALLSIZE size, AWallUnitNode* start = nullptr); // else of the start's size
	~AWallLayingState() override;

	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	bool OnUpdate(float deltaTime) override;
	void OnInsertion() override;
	void OnRemoval() override;
	void OnActivate() override;
	void OnDeactivate() override;
	void Render() override; // does nothing

private:
	class ACursorNode : public Toshi::TNodeList<ACursorNode>::TNode
	{
	public:
		explicit ACursorNode(std::unique_ptr<AAnimatableObject> object);
		~ACursorNode();

		std::unique_ptr<AAnimatableObject> m_pObject;
	};
	using Cursors = Toshi::TNodeList<ACursorNode>;

	void HideCursors();
	void DestroyWall();
	void GetCurSelectedWallNode();
	void GetStartPoint();
	void UpdateStatus();
	void ReCheckUnitObstructions();
	void CalcCosts(bool onlyDraw); // the original's drawing is empty
	void DrawCost(int x, int z);   // does nothing
	void SetAllLightingNodes(Toshi::TNodeList<ACursorNode>& cursors, Toshi::TResource* lights);
	void GetCurSelectedAddonNode(); // does nothing

	Toshi::TVector3 m_vStart;
	Toshi::TVector3 m_vEnd;
	bool m_bHasStart = false;
	AWallBlockPath m_oPath;
	float m_fMaxLengthScale = 1.8f;
	bool m_bIsValid = false; // there is a way
	bool m_bIsAffordable = false;
	bool m_bHasMoved = false; // the mouse, to another cell
	bool m_bTooMany = false;
	bool m_bIsFirstFence = false; // so there is nothing to delete
	bool m_bIsObstructed = false; // by a unit
	float m_fCheckInterval = 0.15f;
	float m_fTimeToCheck = 0.0f;
	Toshi::TLString m_oName;
	int m_iSectionCost = 0;
	int m_iCost = 0;
	int m_iNumSections = 0; // that aren't there yet
	unsigned int m_auiUnused[2];
	AWallManager::WALLSIZE m_eSize;
	Toshi::TVector3 m_vTarget;
	AWallUnitNode* m_pWall = nullptr; // that the player points at
	int m_iUnused = 0;
	int m_iCellX = -1;
	int m_iCellZ = -1;
	Cursors m_oFreePosts;
	Cursors m_oFreeSections;
	Cursors m_oFreeDiagonalSections; // there are never any
	Cursors m_oPosts;
	Cursors m_oSections;
	Cursors m_oDiagonalSections;
};

JPOG_ASSERT_SIZE(AWallLayingState, 0x178);

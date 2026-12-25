#pragma once

#include "common/layout.h"
#include "game/AScrollingState.h"
#include "game/AWallManager.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector3.h"

#include <memory>

namespace Toshi
{
class TTerrainDecal;
}

// The player chooses where a gate goes in a fence (SimJP.exe). It shows the cells that the gate needs.
class AGatePlacementState : public AScrollingState
{
	JPOG_DECLARE_GAME_CLASS()

public:
	explicit AGatePlacementState(AWallManager::WALLADDON_TYPE type);
	~AGatePlacementState() override;

	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	bool OnUpdate(float deltaTime) override;
	void OnActivate() override;
	void OnDeactivate() override;

	// A fence has to go on straight behind the post, without another gate next to it.
	bool CanGateBePlacedBesideThisPost(AWallUnitNode* post);

private:
	bool CanPlace(int x, int z, eWallDirEnum direction); // it doesn't look at these, but at the chosen section
	void PlaceGate(Toshi::TVector3& position);
	void MakeViewingVentRoadPointCursors();
	void MakeSafariDepotRoadPointCursors();
	void CreatePlacementCursor(const Toshi::TVector3& position, const Toshi::TVector3& facing, bool isValid);

	AWallManager::WALLADDON_TYPE m_eType;
	Toshi::TVector3 m_vTarget; // the cell that the player points at
	Toshi::TVector3 m_vWallFacing;
	unsigned int m_uiNumRoadPoints;
	std::unique_ptr<Toshi::TVector2[]> m_pRoadPoints; // where roads can come to the building
	AWallUnitNode* m_pWall = nullptr;                 // which the gate replaces, or null
	std::unique_ptr<Toshi::TTerrainDecal*[]> m_ppRoadPointDecals;
	int m_iCellX = -1;
	int m_iCellZ = -1;
	int m_aiUnused[4] = {}; // the cell again, twice
	Toshi::TVector3 m_vGateFacing;
	Toshi::TVector3 m_vGatePosition;
	bool m_bIsTurned = false;
	bool m_bIsValid = false;
	bool m_bCanPlace = false; // no building or road is in the way
	unsigned int m_uiNumCursorDecals;
	std::unique_ptr<Toshi::TTerrainDecal*[]> m_ppCursorDecals;
};

JPOG_ASSERT_SIZE(AGatePlacementState, 0xC8);

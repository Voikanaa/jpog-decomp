#pragma once

#include "game/ABuildPlacementState.h"
#include "game/AWallManager.h"
#include "toshi/kernel/math/TVector3.h"

// The player puts a building into a fence, such as a gate (SimJP.exe).
class AWallAddonPlacementState : public ABuildPlacementState
{
	JPOG_DECLARE_GAME_CLASS()

public:
	AWallAddonPlacementState(AWallManager::WALLADDON_TYPE type, const char* unitType);
	~AWallAddonPlacementState() override;

protected:
	AUnitBuilding* PlaceThing(bool& isDone) override;
	bool DeterminePosition(const Toshi::TVector3& position) override; // at the closest fence
	void CalculateBlockFlags() override;
	bool LoadTraits() override;
	void RotateThing(int quarters) override; // to the other side of the fence

private:
	AWallUnitNode* FindClosestWallPoint(const Toshi::TVector3& position); // null if there is none near

	AWallManager::WALLADDON_TYPE m_eType;
	bool m_bIsTurned = false;
	AWallUnitNode* m_pWall = nullptr;
	Toshi::TVector3 m_vCentreOffset; // from the fence
	// The cells where the fence goes through the building.
	int m_aiWallPointX[6] = {};
	int m_aiWallPointY[6] = {};
	int m_iNumWallPoints = 0;
};

JPOG_ASSERT_SIZE(AWallAddonPlacementState, 0x18C);

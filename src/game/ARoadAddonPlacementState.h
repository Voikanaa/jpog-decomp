#pragma once

#include "game/ABuildPlacementState.h"
#include "toshi/kernel/strings/TCStringPool.h"

struct AInstanceNode;

// The player puts something next to a road, such as a bin (SimJP.exe). The model shows where it would stand.
class ARoadAddonPlacementState : public ABuildPlacementState
{
	JPOG_DECLARE_GAME_CLASS()

public:
	explicit ARoadAddonPlacementState(const char* unitType);
	~ARoadAddonPlacementState() override;

	void OnRemoval() override;

protected:
	AUnitBuilding* PlaceThing(bool& isDone) override; // always null
	void CalculateBlockFlags() override;
	bool LoadTraits() override;
	bool CanRotateThing() override;
	void RotateThing(int quarters) override; // does nothing

private:
	void LoadModel();
	void SetModelVisible(bool isVisible, bool isForced);

	AInstanceNode* m_pModel = nullptr;
	bool m_bIsModelVisible = false;
	int m_iAddonType; // of the ARoadNetwork; -1 for none
	Toshi::TPCString m_sModel;
};

JPOG_ASSERT_SIZE(ARoadAddonPlacementState, 0x150);

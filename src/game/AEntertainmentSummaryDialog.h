#pragma once

#include "game/AStructureSummaryDialog.h"

// The list of the buildings and safaris that show dinosaurs: how much visitors enjoy them (SimJP.exe).
class AEntertainmentSummaryDialog : public AStructureSummaryDialog
{
	JPOG_DECLARE_GAME_CLASS()

public:
	AEntertainmentSummaryDialog();
	~AEntertainmentSummaryDialog() override;

protected:
	bool ShowBuilding(AUnitBuilding* building) override;
	int GetNumColumns() override;
	void SetRowData(AUnitBuilding* building, PPropertyValue** columns) override;
};

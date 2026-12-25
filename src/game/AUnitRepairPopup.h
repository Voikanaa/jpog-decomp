#pragma once

#include "game/AUnitDialog.h"
#include "game/DeclareClass.h"

// What repairing the selected unit costs (SimJP.exe).
class AUnitRepairPopup : public AUnitDialog
{
	JPOG_DECLARE_GAME_CLASS()

public:
	AUnitRepairPopup();
	~AUnitRepairPopup() override;

protected:
	explicit AUnitRepairPopup(const char* name); // without fields
};

// The same for something that is cleaned too, with how important that is.
class AUnitCleanPopup : public AUnitRepairPopup
{
	JPOG_DECLARE_GAME_CLASS()

public:
	AUnitCleanPopup();
	~AUnitCleanPopup() override;
};

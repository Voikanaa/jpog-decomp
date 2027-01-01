#pragma once

#include "game/AUnitStaffDialog.h"
#include "game/DeclareClass.h"

// The dialog of a cleaner (Units.dll).
class AUnitCleanerDialog : public AUnitStaffDialog
{
public:
	AUnitCleanerDialog();
	~AUnitCleanerDialog() override;

	JPOG_DECLARE_GAME_CLASS()
};

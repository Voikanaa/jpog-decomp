#pragma once

#include "game/AUnitDialog.h"
#include "game/DeclareClass.h"

// A dialog about a member of the staff (SimJP.exe).
class AUnitStaffDialog : public AUnitDialog
{
	JPOG_DECLARE_GAME_CLASS()

public:
	explicit AUnitStaffDialog(const char* name);
	explicit AUnitStaffDialog(AUnitFactoryUnitType* type);
	~AUnitStaffDialog() override;

protected:
	void UpdateFields() override;
};

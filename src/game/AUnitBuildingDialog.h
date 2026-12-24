#pragma once

#include "game/AGameDialog.h"

// The dialog of a building (SimJP.exe). Not written yet: only what finished code uses.
class AUnitBuildingDialog : public AGameDialog
{
public:
	void ShowMaintenancePopup(bool isShown);

	static Toshi::TClass m_sClass;
};

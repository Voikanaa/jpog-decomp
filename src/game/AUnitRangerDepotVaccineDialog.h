#pragma once

#include "common/layout.h"
#include "game/AUnitDialog.h"
#include "game/DeclareClass.h"

// The vaccines a ranger station can use (SimJP.exe): the ones that research has found are lit.
class AUnitRangerDepotVaccineDialog : public AUnitDialog
{
	JPOG_DECLARE_GAME_CLASS()

public:
	AUnitRangerDepotVaccineDialog();
	~AUnitRangerDepotVaccineDialog() override;

protected:
	void UpdateFields() override;

private:
	static constexpr int VACCINE_COUNT = 6; // for all diseases but the first

	Toshi::TGUIWidget* m_apIcons[VACCINE_COUNT] = {};
	Toshi::TGUIWidget* m_apNames[VACCINE_COUNT] = {};
	int m_aiUnused[4] = {}; // our name; undefined in the original
};

JPOG_ASSERT_SIZE(AUnitRangerDepotVaccineDialog, 0xAC);

#pragma once

#include "game/AUnitDialog.h"
#include "game/AUnitDinosaur.h"
#include "game/DeclareClass.h"

namespace Toshi
{
class TGUITextureSection;
class TGUIWidget;
} // namespace Toshi

// The values of a dinosaur: its species, health, vaccines and disease, or what it died of (SimJP.exe).
class AUnitDinosaurDialog : public AUnitDialog
{
	JPOG_DECLARE_GAME_CLASS()

public:
	AUnitDinosaurDialog();
	~AUnitDinosaurDialog() override;

protected:
	void UpdateFields() override;

private:
	// Our names. Without the first disease, which has no vaccine.
	Toshi::TGUIWidget* m_apVaccineIcons[DISEASE_COUNT - 1];
	Toshi::TGUIWidget* m_apVaccineNames[DISEASE_COUNT - 1];
	Toshi::TGUIWidget* m_pDiseaseIcon; // or of the cause of death
	Toshi::TGUIWidget* m_pLivePanel;
	Toshi::TGUIWidget* m_pDeadPanel;
	Toshi::TGUITextureSection* m_apCauseOfDeathIcons[AUnitDinosaur::KILL_CAUSE_COUNT] = {};
};

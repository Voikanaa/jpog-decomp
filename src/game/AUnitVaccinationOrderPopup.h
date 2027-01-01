#pragma once

#include "common/layout.h"
#include "game/ADiseaseManager.h"
#include "game/AUnitDialog.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/strings/TCString.h"

class PGUIButton;
class PGUIToggleButton;

namespace Toshi
{
class TGUIActionEvent;
class TGUIFocusChangeEvent;
class TGUIScreen;
class TGUITextureSection;
class TGUIWidget;
} // namespace Toshi

// Asks which vaccine the rangers give to a dinosaur, or to all of its species (SimJP.exe).
class AUnitVaccinationOrderPopup : public AUnitDialog
{
	JPOG_DECLARE_GAME_CLASS()

public:
	AUnitVaccinationOrderPopup();
	~AUnitVaccinationOrderPopup() override;

	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	bool OnActivate() override;
	bool OnUpdate(float deltaTime) override;

protected:
	struct _AVaccineInfo
	{
		DISEASE_TYPES m_eDisease; // our name
	};

	void SetVaccineAvailable(DISEASE_TYPES disease, bool isAvailable);
	void UpdateAvailableVaccines();
	void UpdateVaccineList();
	void UpdateContextButtons();                    // and the costs next to them
	int GetArrayPosOf(DISEASE_TYPES disease) const; // the row, or -1
	_AVaccineInfo& GetVaccineInfoAt(int row);

	bool OnActionEvent(PGUIButton* button, Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnActionEvent(AUnitVaccinationOrderPopup* popup, PGUIButton* button,
	                                   Toshi::TGUIActionEvent* event);
	bool OnVaccinateButtonEvent(PGUIButton* button, Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnVaccinateButtonEvent(AUnitVaccinationOrderPopup* popup, PGUIButton* button,
	                                            Toshi::TGUIActionEvent* event);
	bool OnScreenFocusChange(Toshi::TGUIScreen* screen, Toshi::TGUIFocusChangeEvent* event); // does nothing
	static bool TSTDCALL OnScreenFocusChangeHandler(AUnitVaccinationOrderPopup* popup, Toshi::TGUIScreen* screen,
	                                                Toshi::TGUIFocusChangeEvent* event);

private:
	static const int sciNumGuiVaccinesSupported = 6; // the rows of the dialog
	static const _AVaccineInfo scoDefaultVaccineInfo;
	static const Toshi::TCString scoNotSickTextureName;
	static const Toshi::TCString scoSickTextureName;

	void AddDisease(DISEASE_TYPES disease);
	void RemoveDisease(DISEASE_TYPES disease);

	void SelectRow(int row); // -1 for none
	void DisableRow(int row);
	void SetHasDisease(int row, bool hasDisease, bool isVisible);
	void SetVaccineButtonName(int row, DISEASE_TYPES disease, bool isVisible);
	void SetVaccineRemainingLabel(int row, float time, bool isVisible); // less than 0 is for ever
	void SetVaccineCost(int row, float cost, bool isVisible);
	bool IsVaccineSelected(int row);

	bool EnableUnitButton() const;
	bool EnableSpeciesButton() const;
	// The living dinosaurs of the unit's species.
	void GetSpeciesNum(int& unvaccinated, int& total, DISEASE_TYPES disease);
	void HandleVaccinateUnitCommand();
	void HandleVaccinateSpeciesCommand();
	void VaccinateUnit(AUnit* unit);
	void VaccinateSpecies(AUnitFactoryUnitType* species);
	void AddVaccinateTarget(AUnit* unit, bool isOneOfMany);
	void DisplayOutOfMoneyDialog();

	using ButtonListener = Toshi::TListener<AUnitVaccinationOrderPopup, PGUIButton, Toshi::TGUIActionEvent>;

	ButtonListener m_aoUnusedListeners[sciNumGuiVaccinesSupported];
	Toshi::TListener<AUnitVaccinationOrderPopup, Toshi::TGUIScreen, Toshi::TGUIFocusChangeEvent> m_oFocusListener;
	int m_iVaccineCount = 0;
	int m_iIconParameter;
	int m_iSelectedRow = -1;
	DISEASE_TYPES m_eSelectedDisease = DISEASE_FLU; // none
	float m_fSelectedCost = 0.0f;
	int m_iSpeciesTotal = 0;
	int m_iSpeciesUnvaccinated = 0;
	_AVaccineInfo m_aVaccines[DISEASE_COUNT] = {};
	// The last of each isn't used; the dialog owns them.
	PGUIToggleButton* m_apVaccineButtons[DISEASE_COUNT];
	Toshi::TGUIWidget* m_apRemainingLabels[DISEASE_COUNT];
	Toshi::TGUIWidget* m_apCostLabels[DISEASE_COUNT];
	Toshi::TGUIWidget* m_pUnitCostEquation;
	Toshi::TGUIWidget* m_pUnitTotalCost;
	Toshi::TGUIWidget* m_pSpeciesCostEquation;
	Toshi::TGUIWidget* m_pSpeciesTotalCost;
	PGUIButton* m_pVaccinateUnit;
	PGUIButton* m_pVaccinateSpecies;
	PGUIButton* m_pCancel;
	ButtonListener m_aoVaccineListeners[DISEASE_COUNT];
	ButtonListener m_oVaccinateUnitListener;
	ButtonListener m_oVaccinateSpeciesListener;
	ButtonListener m_oCancelListener;
	Toshi::TGUITextureSection* m_pNotSickTexture;
	Toshi::TGUITextureSection* m_pSickTexture;
};

JPOG_ASSERT_SIZE(AUnitVaccinationOrderPopup, 0x270);

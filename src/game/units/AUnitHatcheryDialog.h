#pragma once

#include "game/AGameController.h"
#include "game/AUnitBuildingDialog.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/TLocale.h"

class ADinoInfo;
class AGUIRenderModel;
class PGUISliderBar;

namespace jpog
{

// Of the park's AGameController. Each program defines it.
Toshi::TEmitter<AGameController, AGameController::FlushDinosaurModelsEvent>& GetFlushDinosaurModelsEmitter();

} // namespace jpog

// The dialog of the hatchery, with the species that it hatches (Units.dll).
class AUnitHatcheryDialog : public AUnitBuildingDialog
{
public:
	AUnitHatcheryDialog();
	~AUnitHatcheryDialog() override;

	JPOG_DECLARE_GAME_CLASS()

protected:
	bool OnActivate() override;
	bool OnDeactivate() override;
	void UpdateFields() override;

	static constexpr int MAX_NUMBER = 5; // our name
	static Toshi::TLString sm_aoNumberNames[];

private:
	// Nothing uses it: -1 is "unlimited", or something like that.
	static void TSTDCALL TranslateNumber(const PPropertyValue& value, PPropertyValue& text);
	static bool TSTDCALL OnFlushDinosaurModelsResponse(AUnitHatcheryDialog* dialog, AGameController* controller,
	                                                   AGameController::FlushDinosaurModelsEvent* event);

	Toshi::TGUIWidget* m_pInfoPanel; // our names
	Toshi::TGUIWidget* m_pCostLabel;
	Toshi::TGUIWidget* m_pDNALabel;
	Toshi::TGUIWidget* m_pLifespanLabel;
	Toshi::TGUIWidget* m_pPopulationLabel;
	Toshi::TGUIWidget* m_pPreview;
	PGUISliderBar* m_pRating;
	Toshi::TGUIWidget* m_pProgress;
	Toshi::TGUIWidget* m_pSpeciesLabel;
	AGUIRenderModel* m_pModel;
	const ADinoInfo* m_pShownSpecies = nullptr;
	Toshi::TListener<AUnitHatcheryDialog, AGameController, AGameController::FlushDinosaurModelsEvent> m_oFlushListener;
};

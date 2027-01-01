#pragma once

#include "game/AHudElement.h"
#include "game/AUnitSelection.h"
#include "game/DeclareClass.h"
#include "game/FollowedUnit.h"
#include "toshi/kernel/TEvent.h"

// The name of the selected unit, or of the one that the pointer is at (SimJP.exe, not exported; our names, except for
// the class).
class AUnitLabelHudElement : public AWidgetHudElement
{
public:
	AUnitLabelHudElement();
	~AUnitLabelHudElement() override;

	bool Init() override;
	void SetHudVisibility(AGUIGameHUD::HUDComponents components) override;

	void Connect(AUnitSelection& selection);

protected:
	void Imp_Update(float deltaTime) override;

	JPOG_DECLARE_GAME_CLASS()

	using SelectionListener =
	    Toshi::TListener<AUnitLabelHudElement, AUnitSelection, AUnitSelection::UnitSelectionEvent>;

	void ShowName();

	static bool TSTDCALL OnSelection(AUnitLabelHudElement* element, AUnitSelection* selection,
	                                 AUnitSelection::UnitSelectionEvent* event);
	static bool TSTDCALL OnTarget(AUnitLabelHudElement* element, AUnitSelection* selection,
	                              AUnitSelection::UnitSelectionEvent* event);

	Toshi::TGUIWidget* m_pMessage = nullptr;
	jpog::FollowedUnit m_oUnit;
	SelectionListener m_oSelectionListener;
	SelectionListener m_oTargetListener;
};

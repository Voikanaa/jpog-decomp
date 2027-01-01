#pragma once

#include "game/AHudElement.h"
#include "game/AUnitSelection.h"
#include "game/DeclareClass.h"
#include "game/FollowedUnit.h"
#include "toshi/gui/TGUIWidget.h"
#include "toshi/kernel/TEvent.h"

class PGUISliderBar;

namespace Toshi
{
class TGUITextureSection;
} // namespace Toshi

// Bars for how the selected unit is, or the one that the pointer is at (SimJP.exe, not exported; our names, except for
// the class).
class AUnitStatsHudElement : public AWidgetHudElement
{
public:
	AUnitStatsHudElement();
	~AUnitStatsHudElement() override;

	bool Init() override;
	void SetHudVisibility(AGUIGameHUD::HUDComponents components) override;

	void Connect(AUnitSelection& selection);

protected:
	void Imp_Update(float deltaTime) override;

	JPOG_DECLARE_GAME_CLASS()

	using SelectionListener =
	    Toshi::TListener<AUnitStatsHudElement, AUnitSelection, AUnitSelection::UnitSelectionEvent>;

	// What AUnit::GetStats and GetStatsEx give.
	struct Value
	{
		int m_iStatistic = 0; // the picture and the colour; 0 for none
		float m_fValue = 0.0f;
		unsigned int m_uiFlags = 0; // 1 for a bar that blinks
	};

	static constexpr int NUM_BARS = 6;
	enum ExtraValue : int // those after the bars
	{
		VALUE_CROWN = NUM_BARS,
		VALUE_GAUGE,
		VALUE_SCORE,
		VALUE_COUNT
	};
	static constexpr int NUM_PICTURES = 18;

	void ShowValues();

	static bool TSTDCALL OnSelection(AUnitStatsHudElement* element, AUnitSelection* selection,
	                                 AUnitSelection::UnitSelectionEvent* event);
	static bool TSTDCALL OnTarget(AUnitStatsHudElement* element, AUnitSelection* selection,
	                              AUnitSelection::UnitSelectionEvent* event);
	static bool TSTDCALL OnPaintGauge(AUnitStatsHudElement* element, Toshi::TGUIWidget* widget,
	                                  Toshi::TGUIWidgetPaintEvent* event);

	Toshi::TGUIWidget* m_apIcons[NUM_BARS]{};
	Toshi::TGUIWidget* m_apExtras[VALUE_COUNT - NUM_BARS]{}; // the crown, the gauge and the score
	PGUISliderBar* m_apBars[NUM_BARS]{};
	Toshi::TGUITextureSection* m_apPictures[NUM_PICTURES]{};
	Toshi::TGUITextureSection* m_apColours[NUM_PICTURES]{};
	Toshi::TGUIWidget* m_pLeftEnd = nullptr;
	jpog::FollowedUnit m_oUnit;
	Value m_aValues[VALUE_COUNT];
	SelectionListener m_oSelectionListener;
	SelectionListener m_oTargetListener;
	Toshi::TListener<AUnitStatsHudElement, Toshi::TGUIWidget, Toshi::TGUIWidgetPaintEvent> m_oPaintListener;
};

#pragma once

#include "common/layout.h"
#include "game/AUnitDialog.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/TEvent.h"

class PGUIPushButton;
class PGUISliderBar;

namespace Toshi
{
class TGUIActionEvent;
class TGUIValueChangeEvent;
class TGUIWidget;
} // namespace Toshi

// The needs of a dinosaur, for the developers (SimJP.exe): sliders change them, and a button deletes the dinosaur.
class AUnitDinosaurDebugDialog : public AUnitDialog
{
	JPOG_DECLARE_GAME_CLASS()

public:
	AUnitDinosaurDebugDialog();
	~AUnitDinosaurDebugDialog() override;

	static bool TSTDCALL OnHealthValueChange(AUnitDinosaurDebugDialog* dialog, PGUISliderBar* slider,
	                                         Toshi::TGUIValueChangeEvent* event);
	static bool TSTDCALL OnEnergyValueChange(AUnitDinosaurDebugDialog* dialog, PGUISliderBar* slider,
	                                         Toshi::TGUIValueChangeEvent* event);
	static bool TSTDCALL OnHungerValueChange(AUnitDinosaurDebugDialog* dialog, PGUISliderBar* slider,
	                                         Toshi::TGUIValueChangeEvent* event);
	static bool TSTDCALL OnThirstValueChange(AUnitDinosaurDebugDialog* dialog, PGUISliderBar* slider,
	                                         Toshi::TGUIValueChangeEvent* event);
	static bool TSTDCALL OnWasteValueChange(AUnitDinosaurDebugDialog* dialog, PGUISliderBar* slider,
	                                        Toshi::TGUIValueChangeEvent* event);
	static bool TSTDCALL OnFatigueValueChange(AUnitDinosaurDebugDialog* dialog, PGUISliderBar* slider,
	                                          Toshi::TGUIValueChangeEvent* event);
	static bool TSTDCALL OnSocialiseValueChange(AUnitDinosaurDebugDialog* dialog, PGUISliderBar* slider,
	                                            Toshi::TGUIValueChangeEvent* event);
	static bool TSTDCALL OnStressValueChange(AUnitDinosaurDebugDialog* dialog, PGUISliderBar* slider,
	                                         Toshi::TGUIValueChangeEvent* event);
	static bool TSTDCALL OnDeleteAction(AUnitDinosaurDebugDialog* dialog, PGUIPushButton* button,
	                                    Toshi::TGUIActionEvent* event);

protected:
	void UpdateFields() override;

private:
	using SliderListener = Toshi::TListener<AUnitDinosaurDebugDialog, PGUISliderBar, Toshi::TGUIValueChangeEvent>;

	// The dialog owns them. Any of them is null if it has another class.
	Toshi::TGUIWidget* m_pHeading;
	PGUISliderBar* m_pHealth;
	Toshi::TGUIWidget* m_pAge;
	Toshi::TGUIWidget* m_pLength;
	PGUISliderBar* m_pEnergy;
	PGUISliderBar* m_pHunger;
	PGUISliderBar* m_pThirst;
	PGUISliderBar* m_pWaste;
	PGUISliderBar* m_pFatigue;
	PGUISliderBar* m_pSocialise;
	PGUISliderBar* m_pStress;
	Toshi::TGUIWidget* m_pActivity;
	SliderListener m_oHealthListener;
	SliderListener m_oEnergyListener;
	SliderListener m_oHungerListener;
	SliderListener m_oThirstListener;
	SliderListener m_oWasteListener;
	SliderListener m_oFatigueListener;
	SliderListener m_oSocialiseListener;
	SliderListener m_oStressListener;
	Toshi::TListener<AUnitDinosaurDebugDialog, PGUIPushButton, Toshi::TGUIActionEvent> m_oDeleteListener;
};

JPOG_ASSERT_SIZE(AUnitDinosaurDebugDialog, 0x150);

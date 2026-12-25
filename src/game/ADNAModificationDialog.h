#pragma once

#include "game/AFullScreenDialog.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/gui/TGUIWidgetAction.h"

class ADinoInfo;
class PGUISliderBar;

namespace Toshi
{
class TGUIValueChangeEvent;
} // namespace Toshi

// Changes the genes of a species that the park has all DNA of (SimJP.exe). Nothing in the game opens it.
class ADNAModificationDialog : public AFullScreenDialog
{
	JPOG_DECLARE_GAME_CLASS()

public:
	ADNAModificationDialog();
	~ADNAModificationDialog() override;

	bool OnActivate() override;
	bool OnDeactivate() override;

protected:
	void UpdateFields() override;
	void EnableSliders(bool isEnabled); // or else the choice of the species
	void UpdateSliders();
	bool SelectPrevSpecies(); // false if there is none
	bool SelectNextSpecies();
	bool IsValidDinoType(int dino) const;
	static bool TSTDCALL OnSpeciesChange(ADNAModificationDialog* dialog, PGUISliderBar* slider,
	                                     Toshi::TGUIValueChangeEvent* event);
	static bool TSTDCALL OnSpeciesSelect(ADNAModificationDialog* dialog, Toshi::TGUIWidgetAction* action,
	                                     Toshi::TGUIWidgetAction::Event* event);
	static bool TSTDCALL OnAcceptChanges(ADNAModificationDialog* dialog, Toshi::TGUIWidgetAction* action,
	                                     Toshi::TGUIWidgetAction::Event* event);
	static bool TSTDCALL OnFocusChange(ADNAModificationDialog* dialog, Toshi::TGUIScreen* screen,
	                                   Toshi::TGUIFocusChangeEvent* event);

	static const ADinoInfo* m_pSpeciesInfo; // null for none
	static PGUISliderBar* m_pSliders[6];    // one for each gene

private:
	using ActionListener =
	    Toshi::TListener<ADNAModificationDialog, Toshi::TGUIWidgetAction, Toshi::TGUIWidgetAction::Event>;

	PGUISliderBar* m_pSpecies; // its buttons go to the previous and the next one
	Toshi::TGUIWidget* m_pInfo;
	int m_iSpecies = -1;
	Toshi::TListener<ADNAModificationDialog, PGUISliderBar, Toshi::TGUIValueChangeEvent> m_oSpeciesListener;
	ActionListener m_oSelectListener;
	ActionListener m_aoAcceptListeners[6];
	Toshi::TListener<ADNAModificationDialog, Toshi::TGUIScreen, Toshi::TGUIFocusChangeEvent> m_oFocusListener;
};

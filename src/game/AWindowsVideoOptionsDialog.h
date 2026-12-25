#pragma once

#include "game/AGameDialog.h"
#include "game/AOptionLogic.h"
#include "pguicore/PGUIListBox.h"
#include "pguicore/PGUISliderBar.h"

class AWindowsVideoOptionsDialog;

namespace jpog
{

// The widgets of the dialog and what they change.
struct OptionList
{
	PGUIListBox* pList;
	AOptionLogic::OPTION eOption;
	bool bOnOff; // rather than low, medium and high
	Toshi::TListener<AWindowsVideoOptionsDialog, PGUIListBox, Toshi::PGUIItemChangeEvent> oListener;
};
struct OptionSlider
{
	PGUISliderBar* pSlider;
	AOptionLogic::OPTION eOption;
	Toshi::TListener<AWindowsVideoOptionsDialog, PGUISliderBar, Toshi::TGUIValueChangeEvent> oListener;
};

} // namespace jpog

// The quality of the picture (SimJP.exe). Changes show at once, and "Cancel" takes them back.
class AWindowsVideoOptionsDialog : public AGameDialog
{
public:
	AWindowsVideoOptionsDialog();
	~AWindowsVideoOptionsDialog() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	bool OnActivate() override;
	bool OnDeactivate() override;
	bool OnUpdate(float deltaTime) override;

	void Update(); // shows the options

protected:
	class ParamData; // an item of a list, with the value of the option

	void UpdateFields() override;

	void FillListBoxLowMedHi(PGUIListBox* list);
	void FillListBoxOnOff(PGUIListBox* list);
	ParamData* FindIndex(PGUIListBox* list, int value); // null if there is none
	bool OnSelection(PGUIListBox* list, Toshi::PGUIItemChangeEvent* event);
	bool OnAction(PGUIButton* button, Toshi::TGUIActionEvent* event);
	bool OnSlider(PGUISliderBar* slider, Toshi::TGUIValueChangeEvent* event);
	static bool TSTDCALL OnSlider(AWindowsVideoOptionsDialog* dialog, PGUISliderBar* slider,
	                              Toshi::TGUIValueChangeEvent* event);
	static bool TSTDCALL OnAction(AWindowsVideoOptionsDialog* dialog, PGUIButton* button,
	                              Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnSelection(AWindowsVideoOptionsDialog* dialog, PGUIListBox* list,
	                                 Toshi::PGUIItemChangeEvent* event);

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	static constexpr int LISTS = 8;
	static constexpr int BUTTONS = 3;
	static constexpr int SLIDERS = 3;

	jpog::OptionList m_aLists[LISTS];
	jpog::OptionSlider m_aSliders[SLIDERS];
	PGUIButton* m_pScreenResolution;
	PGUIButton* m_pAcceptChanges;
	PGUIButton* m_pCancel;
	Toshi::TListener<AWindowsVideoOptionsDialog, PGUIButton, Toshi::TGUIActionEvent> m_aButtonListeners[BUTTONS];
	bool m_bMessageShown = false; // that a new size needs a restart
	AOptionLogic::State m_oOldOptions = {};
};

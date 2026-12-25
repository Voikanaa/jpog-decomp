#pragma once

#include "game/AGameDialog.h"
#include "pguicore/PGUISliderBar.h"
#include "pguicore/PGUITableBox.h"
#include "pguicore/PGUIToggleButton.h"

// The keys of the commands, two for each, and how the mouse moves the camera (SimJP.exe).
class AWindowsControlsOptionsDialog : public AGameDialog
{
public:
	AWindowsControlsOptionsDialog();
	~AWindowsControlsOptionsDialog() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool ProcessInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map) override; // waits for a key
	bool OnActivate() override;
	bool OnDeactivate() override;

protected:
	class RowData; // a command and its keys

	static bool TSTDCALL OnAcceptButtonAction(AWindowsControlsOptionsDialog* dialog, PGUIButton* button,
	                                          Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnRowSelect(AWindowsControlsOptionsDialog* dialog, PGUITableBox* table,
	                                 Toshi::PGUIRowSelectEvent* event);
	RowData* FindControl(int doodad); // null if no command has the key
	void RemoveControl(int doodad);   // from all commands
	static bool TSTDCALL OnCancelButtonAction(AWindowsControlsOptionsDialog* dialog, PGUIButton* button,
	                                          Toshi::TGUIActionEvent* event);

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	PGUITableBox* m_pBindingTable;
	PGUIToggleButton* m_pEdgeScroll;
	PGUIToggleButton* m_pInvertMouse;
	PGUISliderBar* m_pMouseSensitivity;
	Toshi::TListener<AWindowsControlsOptionsDialog, PGUIButton, Toshi::TGUIActionEvent> m_oAcceptListener;
	Toshi::TListener<AWindowsControlsOptionsDialog, PGUIButton, Toshi::TGUIActionEvent> m_oCancelListener;
	Toshi::TListener<AWindowsControlsOptionsDialog, PGUITableBox, Toshi::PGUIRowSelectEvent> m_oRowListener;
	bool m_bWaitingForKey = false; // for the selected row
	int m_iKey = 0;                // which of its keys, 0 or 1
};

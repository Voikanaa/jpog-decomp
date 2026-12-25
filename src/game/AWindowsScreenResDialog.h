#pragma once

#include "game/AGameDialog.h"
#include "pguicore/PGUIListBox.h"

// Chooses the size of the picture (SimJP.exe), which is used from the next start on.
class AWindowsScreenResDialog : public AGameDialog
{
public:
	AWindowsScreenResDialog();
	~AWindowsScreenResDialog() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool OnActivate() override;
	bool OnDeactivate() override;

	void SetGUIDialog(const char* name);

protected:
	static bool TSTDCALL OnAcceptButtonAction(AWindowsScreenResDialog* dialog, PGUIButton* button,
	                                          Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnCancelButtonAction(AWindowsScreenResDialog* dialog, PGUIButton* button,
	                                          Toshi::TGUIActionEvent* event);

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	PGUIListBox* m_pModeList;
	Toshi::TListener<AWindowsScreenResDialog, PGUIButton, Toshi::TGUIActionEvent> m_oAcceptListener;
	Toshi::TListener<AWindowsScreenResDialog, PGUIButton, Toshi::TGUIActionEvent> m_oCancelListener;
};

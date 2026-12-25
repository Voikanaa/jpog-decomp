#pragma once

#include "game/AGameDialog.h"

// The options (SimJP.exe): opens the dialogs for sound, video and controls, and the credits.
class AWindowsOptionsDialog : public AGameDialog
{
public:
	AWindowsOptionsDialog();
	~AWindowsOptionsDialog() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool OnActivate() override;
	bool OnDeactivate() override; // saves the options

	void SetGUIDialog(const char* name);

protected:
	static bool TSTDCALL OnSoundButtonAction(AWindowsOptionsDialog* dialog, PGUIButton* button,
	                                         Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnVideoButtonAction(AWindowsOptionsDialog* dialog, PGUIButton* button,
	                                         Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnControlsButtonAction(AWindowsOptionsDialog* dialog, PGUIButton* button,
	                                            Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnCreditsButtonAction(AWindowsOptionsDialog* dialog, PGUIButton* button,
	                                           Toshi::TGUIActionEvent* event);

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	using ButtonListener = Toshi::TListener<AWindowsOptionsDialog, PGUIButton, Toshi::TGUIActionEvent>;
	void Listen(ButtonListener& listener, const char* button, ButtonListener::TypedCallback callback); // our name

	ButtonListener m_oSoundListener;
	ButtonListener m_oVideoListener;
	ButtonListener m_oControlsListener;
	ButtonListener m_oCreditsListener;
};

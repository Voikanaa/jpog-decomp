#pragma once

#include "game/AGameDialog.h"

// A message with up to four buttons (SimJP.exe). AMessagePopupState shows it.
class AMessagePopup : public AGameDialog
{
public:
	AMessagePopup();
	explicit AMessagePopup(const char* name);
	~AMessagePopup() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	bool OnActivate() override;
	bool OnDeactivate() override;
	bool OnUpdate(float deltaTime) override;

	void SetHeading(const Toshi::TLString& text);
	void SetMessage(const Toshi::TLString& text);
	// COMMAND_NONE hides a button.
	void SetButtonCommands(AGUICommands::eSimJPCommandEnum button1, AGUICommands::eSimJPCommandEnum button2,
	                       AGUICommands::eSimJPCommandEnum button3, AGUICommands::eSimJPCommandEnum button4);
	void SetDefaultCommand(AGUICommands::eSimJPCommandEnum command); // whose button has the focus

	// What the player chose; COMMAND_NOT_FOUND if nothing yet.
	AGUICommands::eSimJPCommandEnum GetCommand();
	void ClearSelection();
	bool WasCommandSelected();

	bool IsShowButtonIcons() const;
	void SetShowButtonIcons(bool isShown);

protected:
	void UpdateFields() override; // it has none

	static bool TSTDCALL OnButtonEvent(AMessagePopup* popup, PGUIButton* button, Toshi::TGUIActionEvent* event);

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void Initialise(); // finds the widgets

	static constexpr int BUTTON_COUNT = 4;

	Toshi::TGUIWidget* m_pHeading;
	Toshi::TGUIWidget* m_pMessage;
	Toshi::TGUIWidget* m_apButtons[BUTTON_COUNT];
	Toshi::TGUITextureSection* m_apButtonIcons[BUTTON_COUNT]; // none
	Toshi::TGUIWidget* m_pButtonBox;
	AGUICommands::eSimJPCommandEnum m_aeCommands[BUTTON_COUNT];
	AGUICommands::eSimJPCommandEnum m_eCloseCommand = AGUICommands::COMMAND_NONE; // for the keys that close a dialog
	bool m_bShowButtonIcons = false; // the original leaves it undefined in the constructor without a name
	Toshi::TListener<AMessagePopup, PGUIButton, Toshi::TGUIActionEvent> m_aoButtonListeners[BUTTON_COUNT];
	AGUICommands::eSimJPCommandEnum m_eCommand = AGUICommands::COMMAND_NOT_FOUND;
};

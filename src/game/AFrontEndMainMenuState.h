#pragma once

#include "game/AFrontEndDialogState.h"
#include "pguicore/PGUIPushButton.h"
#include "toshi/gui/TGUIScreen.h"

// The main menu (SimJP.exe), over a looping movie. After two minutes without input the intro plays
// again. Not yet: what the buttons except Quit do (#21).
class AFrontEndMainMenuState : public AFrontEndDialogState
{
public:
	AFrontEndMainMenuState();

	Toshi::TClass& GetClass() const override;
	void OnInsertion() override;
	void OnRemoval() override;
	void OnActivate() override;
	void OnDeactivate() override;
	bool ProcessInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map) override;
	bool OnUpdate(float deltaTime) override;

	static Toshi::TClass m_sClass;

private:
	// Shows the name of the button with the focus in the title bar.
	static bool TSTDCALL OnFocusChange(AFrontEndMainMenuState* state, Toshi::TGUIScreen* screen,
	                                   Toshi::TGUIFocusChangeEvent* event);
	// Moves the focus to the button under the pointer.
	static bool TSTDCALL OnRollover(AFrontEndMainMenuState* state, Toshi::TGUIScreen* screen,
	                                Toshi::TGUIRolloverEvent* event);
	static bool TSTDCALL OnQuitAction(AFrontEndMainMenuState* state, PGUIButton* button, Toshi::TGUIActionEvent* event);
	bool IsMenuButton(const Toshi::TGUIWidget* widget) const;
	void ShowVersion();

	PGUIDialog* m_pVersion = nullptr;   // original +0x54
	Toshi::TGUIWidget* m_pItemSelected; // original +0x10C, the title bar's text
	Toshi::TListener<AFrontEndMainMenuState, Toshi::TGUIScreen, Toshi::TGUIFocusChangeEvent> m_oFocusListener;
	Toshi::TListener<AFrontEndMainMenuState, Toshi::TGUIScreen, Toshi::TGUIRolloverEvent> m_oRolloverListener;
	Toshi::TListener<AFrontEndMainMenuState, PGUIButton, Toshi::TGUIActionEvent> m_oQuitListener;
	float m_fIdleTime = 0.0f; // original +0x148
};

#pragma once

#include "game/AFrontEndState.h"
#include "toshi/gui/TGUIScreen.h"

// The main menu (SimJP.exe), over a looping movie. Not yet: what the buttons do, and returning to
// the splash screens after two minutes without input (#82).
class AFrontEndMainMenuState : public AFrontEndDialogState
{
public:
	AFrontEndMainMenuState();

	Toshi::TClass& GetClass() const override;
	void OnInsertion() override;
	void OnRemoval() override;
	void OnActivate() override;
	void OnDeactivate() override;
	bool OnUpdate(float deltaTime) override;

	static Toshi::TClass m_sClass;

private:
	// Shows the name of the button with the focus in the title bar.
	static bool TSTDCALL OnFocusChange(AFrontEndMainMenuState* state, Toshi::TGUIScreen* screen,
	                                   Toshi::TGUIFocusChangeEvent* event);
	void ShowVersion();

	PGUIDialog* m_pVersion = nullptr;   // original +0x54
	Toshi::TGUIWidget* m_pItemSelected; // original +0x10C, the title bar's text
	Toshi::TListener<AFrontEndMainMenuState, Toshi::TGUIScreen, Toshi::TGUIFocusChangeEvent> m_oFocusListener;
};

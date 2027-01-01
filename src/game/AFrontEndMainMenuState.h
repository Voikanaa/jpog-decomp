#pragma once

#include "game/AFrontEndDialogState.h"
#include "game/AMessagePopupState.h"
#include "game/DeclareClass.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/kernel/TEvent.h"

class PGUIPushButton;

namespace Toshi
{
class AMoviePlayer;
class TGUIActionEvent;
} // namespace Toshi

// The main menu (SimJP.exe), over a looping movie. After two minutes without input it goes back to the splash state.
class AFrontEndMainMenuState : public AFrontEndDialogState
{
public:
	AFrontEndMainMenuState();
	~AFrontEndMainMenuState() override;

	bool ProcessInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map) override;
	bool OnUpdate(float deltaTime) override;
	void OnInsertion() override;
	void OnRemoval() override;
	void OnActivate() override;
	void OnDeactivate() override;

	static bool TSTDCALL OnNewGameAction(AFrontEndMainMenuState* state, PGUIPushButton* button,
	                                     Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnExercisesAction(AFrontEndMainMenuState* state, PGUIPushButton* button,
	                                       Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnMissionsAction(AFrontEndMainMenuState* state, PGUIPushButton* button,
	                                      Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnLoadGameAction(AFrontEndMainMenuState* state, PGUIPushButton* button,
	                                      Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnOptionsAction(AFrontEndMainMenuState* state, PGUIPushButton* button,
	                                     Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnSiteBAction(AFrontEndMainMenuState* state, PGUIPushButton* button,
	                                   Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnDinopediaAction(AFrontEndMainMenuState* state, PGUIPushButton* button,
	                                       Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnQuitAction(AFrontEndMainMenuState* state, PGUIPushButton* button,
	                                  Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnQuitResponse(AFrontEndMainMenuState* state, AMessagePopupState* popup,
	                                    AMessagePopupState::ResponseEvent* event);

	JPOG_DECLARE_GAME_CLASS()

	// Moves the focus to the button under the pointer.
	static bool TSTDCALL OnRollover(AFrontEndMainMenuState* state, Toshi::TGUIScreen* screen,
	                                Toshi::TGUIRolloverEvent* event);
	// Shows the name of the button with the focus in the title bar.
	static bool TSTDCALL OnFocusChange(AFrontEndMainMenuState* state, Toshi::TGUIScreen* screen,
	                                   Toshi::TGUIFocusChangeEvent* event);

	using ButtonListener = Toshi::TListener<AFrontEndMainMenuState, PGUIPushButton, Toshi::TGUIActionEvent>;

	// Our names.
	bool IsMenuButton(const Toshi::TGUIWidget* widget) const;
	void StartBackgroundMovie(Toshi::AMoviePlayer& player);
	void ShowVersion();

	static const char* const m_szOpenGateMovieName;

	bool m_bIsQuestionOpen = false;     // whether to quit
	bool m_bIsMovieInitialized = false; // not again in OnUpdate
	PGUIDialog* m_pVersion = nullptr;   // the GUI interface owns it
	ButtonListener m_oNewGameListener;
	ButtonListener m_oExercisesListener;
	ButtonListener m_oMissionsListener;
	ButtonListener m_oLoadGameListener;
	ButtonListener m_oOptionsListener;
	ButtonListener m_oSiteBListener;
	ButtonListener m_oDinopediaListener;
	ButtonListener m_oQuitListener;
	Toshi::TListener<AFrontEndMainMenuState, AMessagePopupState, AMessagePopupState::ResponseEvent> m_oResponseListener;
	Toshi::TGUIWidget* m_pItemSelected; // the text of the title bar
	Toshi::TListener<AFrontEndMainMenuState, Toshi::TGUIScreen, Toshi::TGUIRolloverEvent> m_oRolloverListener;
	Toshi::TListener<AFrontEndMainMenuState, Toshi::TGUIScreen, Toshi::TGUIFocusChangeEvent> m_oFocusListener;
	float m_fIdleLimit = 120.0f; // seconds
	float m_fIdleTime = 0.0f;
};

#pragma once

#include "game/AFrontEndState.h"
#include "game/DeclareClass.h"

namespace Toshi
{
class TCString;
} // namespace Toshi

// The start of the game (SimJP.exe): the licences, the Bink logo, the intro movie, the title picture and then the main
// menu. A button, a click, Space or Enter skips the movie and the title. The main menu comes back to it, without the
// pictures, when nobody plays.
//
// Quirk `splash-shared-times`: the times and whether the movie is still to come are shared by all states of this kind.
// So the first time that the menu comes back it gets a new menu at once, the next time the movie plays again, and so on
// by turns. Each time leaves another splash state in the stack of states.
class AFrontEndSplashState : public AFrontEndState
{
public:
	// `time` is where the time of the title starts; after 120 seconds the movie can play again.
	explicit AFrontEndSplashState(bool showsLogos = true, float time = 0.0f);
	~AFrontEndSplashState() override;

	bool ProcessLostInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map) override;
	bool ProcessInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map) override;
	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	bool OnUpdate(float deltaTime) override;
	void OnInsertion() override;
	void OnRemoval() override;
	void OnActivate() override;
	void OnDeactivate() override;

	JPOG_DECLARE_GAME_CLASS()

	void SetStartScreen(float deltaTime); // the title, and the main menu after it
	bool RunLogoState(float deltaTime);   // false after the last logo
	void OpenMainMenu();                  // our name

	static bool firstCmdPress; // unused
	static float sm_fLogoDisplayTime;
	static bool s_bLoadedSound;
	static Toshi::TCString sm_asLogoScreens[];

	float m_fTime; // our names from here on
	float m_fTimeLimit = 120.0f;
	bool m_bHasStarted = false; // the licences and logos are over
	bool m_bShowsLogos;
	int m_iLogo = 0;
	float m_fLogoTime = 0.0f;
	bool m_bIsLogoShown = false;
};

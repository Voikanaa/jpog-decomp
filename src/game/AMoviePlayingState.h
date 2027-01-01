#pragma once

#include "game/AGameController.h"
#include "game/ARootState.h"
#include "game/DeclareClass.h"

// A movie that fills the screen (SimJP.exe). Any key or button of the mouse ends it, but not those of a controller.
class AMoviePlayingState : public ARootState
{
	JPOG_DECLARE_GAME_CLASS()

public:
	// The movie's name and its sound have less than 256 characters, and can be null. `next` is the state that follows,
	// in place of this one; null to go back.
	AMoviePlayingState(AGameController::MOVIE movie, const char* name, char* sound, bool isLooping, ARootState* next,
	                   bool isLocalised);
	~AMoviePlayingState() override;

	void ProcessControllerLoss(Toshi::TInputDevice* controller) override; // tells the player after the movie
	bool ProcessLostInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map) override;
	bool ProcessInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map) override;
	bool OnUpdate(float deltaTime) override;
	void OnInsertion() override;
	void OnRemoval() override;
	void OnActivate() override;
	void OnDeactivate() override;

	void SetInGame(bool isInGame); // the park goes on meanwhile

private:
	static constexpr int MAX_NAME = 256;

	void SetGamePaused(bool isPaused);

	char m_szName[MAX_NAME];
	char m_szSound[MAX_NAME];
	bool m_bLooping;
	bool m_bStarted = false;
	bool m_bSkipped = false; // the original leaves it undefined until OnInsertion
	bool m_bInGame = false;
	bool m_bLocalised;
	float m_fUnusedTime = 5.0f; // counts down
	ARootState* m_pNext;
	AGameController::MOVIE m_eMovie; // not used
	bool m_bLostController = false;
	bool m_bPaused = false;
};

JPOG_ASSERT_SIZE(AMoviePlayingState, 0x260);

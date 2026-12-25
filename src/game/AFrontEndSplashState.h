#pragma once

#include "game/AFrontEndState.h"

// The start of the game (SimJP.exe): the licences, the Bink logo, the intro movie, the title
// picture and then the main menu. A click, Space, Enter or Escape skips the movie and the title.
class AFrontEndSplashState : public AFrontEndState
{
public:
	enum class Step
	{
		Licences,
		Logo,
		Intro,
		Title,
	};

	// The main menu returns to a later step than the first.
	explicit AFrontEndSplashState(Step firstStep);

	Toshi::TClass& GetClass() const override;
	void OnInsertion() override;
	void OnActivate() override;
	void OnDeactivate() override;
	bool ProcessInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map) override;
	bool OnUpdate(float deltaTime) override;

	static Toshi::TClass m_sClass;

private:
	void SetStep(Step step);

	Step m_eStep;
	float m_fTime = 0.0f; // since the step began
	bool m_bLoadedSound = false;
};

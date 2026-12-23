#pragma once

#include "game/AFrontEndState.h"

// The start of the game (SimJP.exe): the licences, the Bink logo, the intro movie, the title
// picture and then the main menu. Not yet: skipping it with a key (#82).
class AFrontEndSplashState : public AFrontEndState
{
public:
	Toshi::TClass& GetClass() const override;
	void OnInsertion() override;
	void OnActivate() override;
	void OnDeactivate() override;
	bool OnUpdate(float deltaTime) override;

	static Toshi::TClass m_sClass;

private:
	enum class Step
	{
		Licences,
		Logo,
		Intro,
		Title,
	};

	void SetStep(Step step);

	Step m_eStep = Step::Licences;
	float m_fTime = 0.0f; // since the step began
	bool m_bLoadedSound = false;
};

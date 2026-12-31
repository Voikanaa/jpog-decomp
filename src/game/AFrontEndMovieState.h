#pragma once

#include "game/AFrontEndDialogState.h"
#include "game/DeclareClass.h"

// Shows the dialog "FrontEndMovie" for ten seconds and then ends (SimJP.exe).
class AFrontEndMovieState : public AFrontEndDialogState
{
public:
	AFrontEndMovieState();
	~AFrontEndMovieState() override;

	bool OnUpdate(float deltaTime) override;
	void OnInsertion() override;
	void OnRemoval() override;
	void OnActivate() override;
	void OnDeactivate() override;
	void Render() override;

	JPOG_DECLARE_GAME_CLASS()

	float m_fTimeLeft = 0.0f; // our name; the original leaves it unset
};

#pragma once

#include "game/ARootState.h"
#include "game/DeclareClass.h"

class AGameController;

// Creates the game around a new park and then goes again (SimJP.exe). Unused: ARootTask::LoadGameController does it.
class AGameLoaderState : public ARootState
{
public:
	explicit AGameLoaderState(AGameController*& controller); // where the new one goes
	~AGameLoaderState() override;

	bool OnUpdate(float deltaTime) override;
	void OnInsertion() override;
	void OnRemoval() override;
	void OnActivate() override;
	void OnDeactivate() override;

	JPOG_DECLARE_GAME_CLASS()

	AGameController*& m_pController;
};

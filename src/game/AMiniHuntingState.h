#pragma once

#include "game/AMiniGameState.h"

// Shooting dinosaurs (SimJP.exe): a game that was never finished and that nothing starts.
class AMiniHuntingState : public AMiniGameState
{
	JPOG_DECLARE_GAME_CLASS()

public:
	explicit AMiniHuntingState(AUnit* owner);
	~AMiniHuntingState() override;

	bool OnUpdate(float deltaTime) override;
	void OnInsertion() override;
	void OnActivate() override;
	void OnDeactivate() override;

protected:
	bool ShotTarget(AUnit* unit, const Toshi::TVector3& position, UnitShotPosition part) override; // never
	void ShowActualWeapons(bool isShown);                                                          // does nothing

private:
	void UpdateContextButtons(); // does nothing
};

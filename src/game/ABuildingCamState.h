#pragma once

#include "game/AMiniGameState.h"

// The view from a building, such as a viewing dome (SimJP.exe). It is closed for visitors meanwhile.
class ABuildingCamState : public AMiniGameState
{
	JPOG_DECLARE_GAME_CLASS()

public:
	explicit ABuildingCamState(AUnit* owner);
	~ABuildingCamState() override;

	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	bool OnUpdate(float deltaTime) override;
	void OnInsertion() override;
	void OnActivate() override;
	void OnDeactivate() override;

private:
	Toshi::TCString GenerateLocatorName(); // of the current camera
	void UpdateContextButtons();

	int m_iCamera = 0;
	int m_iNumCameras = 1;
};

#pragma once

#include "game/AFrontEndState.h"
#include "game/DeclareClass.h"

namespace Toshi
{
class TCString;
} // namespace Toshi

// The pictures that a demo of the game ends with (SimJP.exe). The full game never shows them.
class AFrontEndDemoState : public AFrontEndState
{
public:
	AFrontEndDemoState();
	~AFrontEndDemoState() override;

	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	bool OnUpdate(float deltaTime) override;
	void OnInsertion() override;
	void OnRemoval() override; // quits the game
	void OnActivate() override;
	void OnDeactivate() override;

	JPOG_DECLARE_GAME_CLASS()

	static float sm_fDisplayTime; // of a picture, in seconds
	static Toshi::TCString sm_asImageNames[];

	bool ShowNextImage(); // our name; false if that was the last one
	void ShowImage();     // our name

	int m_iImage = 0;
	float m_fTime = 0.0f; // since the picture appeared
};

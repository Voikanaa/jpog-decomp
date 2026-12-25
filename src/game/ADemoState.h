#pragma once

#include "common/layout.h"
#include "game/AGameState.h"
#include "game/DeclareClass.h"

// A tutorial shows how the camera moves (SimJP.exe). The player can't do anything but close its messages.
class ADemoState : public AGameState
{
	JPOG_DECLARE_GAME_CLASS()

public:
	enum DEMOMODE : int // our names for the values
	{
		DEMO_MOVE,
		DEMO_ROTATE,
		DEMO_ZOOM,
		DEMO_COUNT
	};

	ADemoState(); // DEMO_MOVE, but does nothing for the first step
	explicit ADemoState(DEMOMODE mode);
	~ADemoState() override;

	void ProcessControllerLoss(Toshi::TInputDevice* controller) override;
	bool ProcessInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map) override;
	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	bool OnUpdate(float deltaTime) override;

	bool IsFinished();

private:
	enum Flags : unsigned int // our names
	{
		FLAG_LEFT = 0x8,
		FLAG_RIGHT = 0x10,
		FLAG_FORWARDS = 0x20, // or nearer
		FLAG_BACKWARDS = 0x40,
		FLAG_WAIT = 0x80,
		FLAG_FINISHED = 0x100
	};
	struct ADemoNode
	{
		unsigned int m_uiFlags;
		float m_fTime; // in seconds
	};

	static const ADemoNode s_aDemoSteps[][DEMO_COUNT];

	DEMOMODE m_eMode = DEMO_MOVE;
	unsigned int m_uiFlags = 0;
	float m_fTimeLeft = 0.0f; // of the step
	int m_iStep = 0;
};

JPOG_ASSERT_SIZE(ADemoState, 0x58);

#pragma once

#include "game/AMessagePopupState.h"
#include "game/DeclareClass.h"

// Tells that the game is over, and goes to the main menu then (SimJP.exe).
class AEndGamePopupState : public AMessagePopupState
{
	JPOG_DECLARE_GAME_CLASS()

public:
	enum EndGameReason : int
	{
		REASON_WITH_MESSAGE // our name. The others show only the heading
	};

	explicit AEndGamePopupState(EndGameReason reason);
	~AEndGamePopupState() override;

	void OnSelection(AGUICommands::eSimJPCommandEnum command) override;
};

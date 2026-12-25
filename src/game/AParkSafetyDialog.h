#pragma once

#include "game/AGameDialog.h"
#include "game/DeclareClass.h"

// How safe the park is: breakouts and deaths (SimJP.exe).
class AParkSafetyDialog : public AGameDialog
{
	JPOG_DECLARE_GAME_CLASS()

public:
	AParkSafetyDialog();
	~AParkSafetyDialog() override;

	bool OnActivate() override;
	bool OnDeactivate() override;
};

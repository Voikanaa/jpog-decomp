#pragma once

#include "game/AFullScreenDialog.h"

// The map of the park (SimJP.exe).
class ATacMapDialog : public AFullScreenDialog
{
	JPOG_DECLARE_GAME_CLASS()

public:
	ATacMapDialog();
	~ATacMapDialog() override;

	bool OnActivate() override;
	bool OnDeactivate() override;
	bool OnUpdate(float deltaTime) override;

protected:
	void UpdateFields() override;
};

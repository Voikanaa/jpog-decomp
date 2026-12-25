#pragma once

#include "game/AFullScreenDialog.h"

// The head office's boardroom (SimJP.exe).
class AHeadOfficeMainDialog : public AFullScreenDialog
{
	JPOG_DECLARE_GAME_CLASS()

public:
	AHeadOfficeMainDialog();
	~AHeadOfficeMainDialog() override;

	bool OnActivate() override;
	bool OnDeactivate() override;
	bool OnUpdate(float deltaTime) override;

protected:
	void UpdateFields() override;
};

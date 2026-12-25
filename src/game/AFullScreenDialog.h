#pragma once

#include "game/AGameDialog.h"
#include "game/DeclareClass.h"

// A dialog that hides the park (SimJP.exe): the park isn't drawn and the controllers don't shake while it is there.
class AFullScreenDialog : public AGameDialog
{
	JPOG_DECLARE_GAME_CLASS()

public:
	explicit AFullScreenDialog(const char* name);
	~AFullScreenDialog() override;

	bool OnActivate() override;
	bool OnDeactivate() override;

private:
	bool m_bWasVibrating = false; // whether the AVibrationManager was active before
};

#pragma once

#include "game/AGameDialog.h"
#include "game/DeclareClass.h"

// What each kind of visitors thinks of the park (SimJP.exe).
class AParkGuestbookDialog : public AGameDialog
{
	JPOG_DECLARE_GAME_CLASS()

public:
	AParkGuestbookDialog();
	~AParkGuestbookDialog() override;

	bool OnActivate() override;
	bool OnDeactivate() override;
};

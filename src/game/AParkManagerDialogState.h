#pragma once

#include "game/AModalDialogState.h"
#include "game/DeclareClass.h"

// Shows a dialog of the park manager's menu (SimJP.exe).
class AParkManagerDialogState : public AModalDialogState
{
	JPOG_DECLARE_GAME_CLASS()

public:
	explicit AParkManagerDialogState(const char* dialogClass);
	~AParkManagerDialogState() override;

	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;

protected:
	void SetDialog(const Toshi::TClass* dialogClass); // instead of the one that is there
	// The dialog of the next item of the menu, or of the previous one if `direction` is negative. Nothing uses it.
	void ChangeDialog(int direction);
};

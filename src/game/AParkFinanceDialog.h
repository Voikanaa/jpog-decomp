#pragma once

#include "game/AGameDialog.h"
#include "game/DeclareClass.h"

// The park's income and expenses of this quarter and the last one (SimJP.exe).
class AParkFinanceDialog : public AGameDialog
{
	JPOG_DECLARE_GAME_CLASS()

public:
	AParkFinanceDialog();
	~AParkFinanceDialog() override;

	bool OnActivate() override;
	bool OnDeactivate() override;
	bool OnUpdate(float deltaTime) override;

protected:
	void UpdateFields() override;
};

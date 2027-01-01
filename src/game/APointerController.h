#pragma once

#include "common/layout.h"
#include "game/ATargetController.h"
#include "game/DeclareClass.h"

// Aims at what is below the mouse pointer (SimJP.exe).
class APointerController : public ATargetController
{
	JPOG_DECLARE_GAME_CLASS()

public:
	APointerController();
	~APointerController() override;

	void RequestTargetPosition(ATarget& target) const override;
};

JPOG_ASSERT_SIZE(APointerController, 0x24);

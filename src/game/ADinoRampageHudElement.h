#pragma once

#include "game/APopupHudElement.h"
#include "game/DeclareClass.h"

// Warns that a dinosaur is on a rampage (SimJP.exe).
class ADinoRampageHudElement : public APopupHudElement
{
public:
	ADinoRampageHudElement();
	~ADinoRampageHudElement() override;

	bool Init() override;
	void Trigger() override;

	JPOG_DECLARE_GAME_CLASS()
};

JPOG_ASSERT_SIZE(ADinoRampageHudElement, 0x28);

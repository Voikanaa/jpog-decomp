#pragma once

#include "game/APopupHudElement.h"
#include "game/DeclareClass.h"

// Warns that a tornado comes (SimJP.exe).
class ATornadoHudElement : public APopupHudElement
{
public:
	ATornadoHudElement();
	~ATornadoHudElement() override;

	bool Init() override;
	void Trigger() override;

	JPOG_DECLARE_GAME_CLASS()
};

JPOG_ASSERT_SIZE(ATornadoHudElement, 0x28);

#pragma once

#include "game/APopupHudElement.h"
#include "game/DeclareClass.h"

// Warns that a fence broke (SimJP.exe).
class AFenceBreakHudElement : public APopupHudElement
{
public:
	AFenceBreakHudElement();
	~AFenceBreakHudElement() override;

	bool Init() override;
	void Trigger() override;

	JPOG_DECLARE_GAME_CLASS()
};

JPOG_ASSERT_SIZE(AFenceBreakHudElement, 0x28);

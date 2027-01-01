#pragma once

#include "game/AUnitStaff.h"
#include "game/DeclareClass.h"

// A ranger without a helicopter (Units.dll).
class AUnitRanger : public AUnitStaff
{
public:
	AUnitRanger();
	~AUnitRanger() override;

	JPOG_DECLARE_GAME_CLASS()
};

JPOG_ASSERT_SIZE(AUnitRanger, 0x80);

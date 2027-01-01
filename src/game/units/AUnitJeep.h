#pragma once

#include "game/AUnitVehicle.h"
#include "game/DeclareClass.h"

// A jeep of the safari (Units.dll).
class AUnitJeep : public AUnitVehicle
{
public:
	AUnitJeep();
	~AUnitJeep() override;

	JPOG_DECLARE_GAME_CLASS()

protected:
	void GetSceneGraphType(bool& hasShadow, int& kind) override;
};

JPOG_ASSERT_SIZE(AUnitJeep, 0x1A8);

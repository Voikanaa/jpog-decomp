#pragma once

#include "game/DeclareClass.h"
#include "toshi/kernel/TObject.h"

// Has nothing (Units.dll): the building of the balloon ride is an AUnitBuilding, and the balloon an AUnitBalloon.
class AUnitBalloonRide : public Toshi::TObject
{
public:
	AUnitBalloonRide();
	~AUnitBalloonRide() override;

	JPOG_DECLARE_GAME_CLASS()
};

#pragma once

#include "game/ARootState.h"

class AUnit;

// The view from a building (SimJP.exe). Not written yet: only what finished code uses.
class ABuildingCamState : public ARootState
{
public:
	explicit ABuildingCamState(AUnit* building);
};

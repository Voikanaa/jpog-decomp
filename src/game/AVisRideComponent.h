#pragma once

#include "game/AVisComponent.h"

class AVisibleUnit;

// A building with a ride: safaris and balloons (SimJP.exe). Not written yet: only what finished code uses.
class AVisRideComponent : public AVisComponent
{
public:
	bool IsUnitRescued(AVisibleUnit* unit); // sits in the car after its own ride broke down
};

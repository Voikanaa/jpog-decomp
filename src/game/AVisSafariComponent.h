#pragma once

#include "game/AVisComponent.h"

// A building where safaris start (SimJP.exe). Not written yet: only what finished code uses.
class AVisSafariComponent : public AVisComponent
{
public:
	void SwitchOffUserControlledState(); // the player no longer drives its car
	Toshi::TManagedPtr<AUnitProxy> GetSafariJeep();
	void SetGarageDoorState(bool isOpen);
};

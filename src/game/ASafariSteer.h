#pragma once

#include "game/ASteer.h"

// Drives a car (SimJP.exe). Not written yet: only what finished code uses.
class ASafariSteer : public ASteer
{
public:
	void StopSteer();
	void StartSteer();
};

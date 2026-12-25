#pragma once

#include "game/AGameState.h"

class ARoadPoint;

// Builds paths (SimJP.exe). Not written yet: only what finished code uses.
class APathLayingState : public AGameState
{
public:
	explicit APathLayingState(ARoadPoint* start);
};

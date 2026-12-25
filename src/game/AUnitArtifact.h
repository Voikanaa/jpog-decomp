#pragma once

#include "game/AVisibleUnit.h"

// A lure, or another thing that the player puts down (SimJP.exe). Not written yet: only what finished code uses.
class AUnitArtifact : public AVisibleUnit
{
public:
	void RefreshObject(); // after a change of the terrain's height
};

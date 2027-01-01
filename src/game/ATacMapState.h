#pragma once

#include "game/ARootState.h"

// The map of the island (SimJP.exe). Not written yet: only what finished code uses.
class ATacMapState : public ARootState
{
public:
	ATacMapState();

	void SetGotoEnabled(bool isEnabled); // whether a click there moves the camera
};

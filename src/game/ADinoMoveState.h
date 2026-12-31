#pragma once

#include "game/ARootState.h"

class AUnitDinosaur;

// The player moves a dinosaur to another place (SimJP.exe). Not written yet: only what finished code uses.
class ADinoMoveState : public ARootState
{
public:
	explicit ADinoMoveState(AUnitDinosaur* dinosaur);
};

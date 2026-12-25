#pragma once

#include "common/abi.h"
#include "game/ARootState.h"

// The list of saved games, to load, save or delete one (SimJP.exe). Not written yet: only what finished code uses.
class ALoadSaveState : public ARootState
{
public:
	static ALoadSaveState* TSTDCALL CreateState(unsigned int mode);
};

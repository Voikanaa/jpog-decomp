#pragma once

#include "game/AGameState.h"
#include "toshi/kernel/strings/TCStringPool.h"

// A menu of the toolbar, by its name (SimJP.exe). Not written yet: only what finished code uses.
class AGameMenuState : public AGameState
{
public:
	explicit AGameMenuState(const Toshi::TPCString& menu);
};

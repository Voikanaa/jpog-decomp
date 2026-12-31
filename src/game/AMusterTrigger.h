#pragma once

#include "game/AAreaTrigger.h"
#include "toshi/kernel/strings/TCStringPool.h"

// Happens when enough dinosaurs are in an area (SimJP.exe). Not written yet: only what finished code uses.
class AMusterTrigger : public AAreaTrigger
{
public:
	int GetDinoCount(const Toshi::TPCString& species);
};

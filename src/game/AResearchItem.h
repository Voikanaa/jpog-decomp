#pragma once

#include "game/AResearchManager.h"
#include "toshi/kernel/strings/TCStringPool.h"

// Something that the player can research (SimJP.exe). Not written yet.
class AResearchItem
{
public:
	Toshi::TPCString GetName() const;
	AResearchManager::ResearchStatus GetStatus() const;
};

#pragma once

#include "common/abi.h"

namespace Toshi
{
class TPCString;
} // namespace Toshi

class AResearchItem;

// What the player researches (SimJP.exe). Not written yet: only what finished code uses.
class AResearchManager
{
public:
	enum ResearchStatus : int
	{
		RESEARCH_DONE = 2 // our name
	};

	AResearchItem* FindItemByName(const Toshi::TPCString& name) const; // null if there is none
	void UpdateItems();
};

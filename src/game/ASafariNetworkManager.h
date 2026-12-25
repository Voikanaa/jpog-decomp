#pragma once

#include "toshi/kernel/math/TVector2.h"

// The ways of the safaris (SimJP.exe). Not written yet: only what finished code uses.
class ASafariNetworkManager
{
public:
	void RemoveRoadDecal(unsigned int x, unsigned int z);
	// Where the way of a safari goes through a fence.
	Toshi::TVector2 PlaceGate(unsigned int x, unsigned int z);
};

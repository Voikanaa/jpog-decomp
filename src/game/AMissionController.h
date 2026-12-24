#pragma once

#include "toshi/kernel/strings/TCStringPool.h"

// Runs the missions (SimJP.exe). Not written yet: only what finished code uses.
class AMissionController
{
public:
	bool IsMissionSiteB(int mission) const; // -1 for the current one
	bool IsFossilGroundUnlocked(const Toshi::TPCString& ground);

	static AMissionController* s_pInstance;
};

#pragma once

#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/strings/TCStringPool.h"

// Runs the missions (SimJP.exe). Not written yet: only what finished code uses.
class AMissionController
{
public:
	bool IsWorldBuilderGame();              // building a park, without a mission or in one that is about that
	bool IsMissionSiteB(int mission) const; // -1 for the current one
	bool IsFossilGroundUnlocked(const Toshi::TPCString& ground);

	bool EndCurrentMission();

	// Of the current mission.
	int GetObjectiveCount() const;
	bool IsObjectiveComplete(int objective) const;
	Toshi::TLString GetObjectiveName(int objective);

	static AMissionController* s_pInstance;
};

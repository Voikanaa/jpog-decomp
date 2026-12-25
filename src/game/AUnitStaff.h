#pragma once

#include "game/AVisibleUnit.h"

class AUnitBuilding;

// Someone who works for the park (SimJP.exe). Not written yet: only what finished code uses.
class AUnitStaff : public AVisibleUnit
{
public:
	virtual bool UserHasControl() const { return false; }
	virtual void OrdersBroken() = 0;                                           // the way to its target is gone
	virtual void HaveCleanedBuilding(AUnitBuilding* building, float dirt) = 0; // our names; not pure in the original
};

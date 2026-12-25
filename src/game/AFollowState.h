#pragma once

#include "game/ARootState.h"

class AUnit;

// The camera follows a unit (SimJP.exe). Not written yet: only what finished code uses.
class AFollowState : public ARootState
{
public:
	virtual void SetSelectedUnit(AUnit* unit) = 0; // these two aren't pure in the original
	virtual AUnit* GetSelectedUnit() = 0;

	static Toshi::TClass m_sClass;
};

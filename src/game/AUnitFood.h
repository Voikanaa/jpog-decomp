#pragma once

#include "game/AVisibleUnit.h"

// Food on the ground (SimJP.exe). Not written yet: only what finished code uses.
class AUnitFood : public AVisibleUnit
{
public:
	void RefreshObject(); // after a change of the terrain's height

	static Toshi::TClass m_sClass;
};

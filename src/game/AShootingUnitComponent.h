#pragma once

#include "game/AUnitComponent.h"

// What a unit shoots with (SimJP.exe). Not written yet: only what finished code uses.
class AShootingUnitComponent : public AUnitComponent
{
public:
	static Toshi::TClass m_sClass;
};

#pragma once

#include "game/AUnitComponent.h"

// Protects visitors from the weather (SimJP.exe). Not written yet: only what finished code uses.
class AVisShelterComponent : public AUnitComponent
{
public:
	static Toshi::TClass m_sClass;
};

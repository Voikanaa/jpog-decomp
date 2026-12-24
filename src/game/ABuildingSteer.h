#pragma once

#include "game/ASteer.h"

// Moves a unit inside a building (SimJP.exe). Not written yet: only what finished code uses.
class ABuildingSteer : public ASteer
{
public:
	static Toshi::TClass m_sClass;
};

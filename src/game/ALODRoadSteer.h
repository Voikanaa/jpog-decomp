#pragma once

#include "game/ASteer.h"

// The steering of visitors on the roads (SimJP.exe). Not written yet: only what finished code uses.
class ALODRoadSteer : public ASteer
{
public:
	Toshi::TClass& GetClass() const override;

	static Toshi::TClass m_sClass;
};

#pragma once

#include "game/AUnitComponent.h"

// What all buildings have (SimJP.exe). Not written yet: only what finished code uses.
class ACommonBuildingComponent : public AUnitComponent
{
public:
	int GetPopulation() const override;
	int GetCapacity() const override;
};

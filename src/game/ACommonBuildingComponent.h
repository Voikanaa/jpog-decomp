#pragma once

#include "game/AUnitComponent.h"

// What all buildings have (SimJP.exe). Not written yet: only what finished code uses.
class ACommonBuildingComponent : public AUnitComponent
{
	friend class AVisitorInterface;

public:
	int GetPopulation() const override;
	int GetCapacity() const override;

	void AddDirtiness(float amount);
	float GetHealthRatio() const;
	float GetCleanliness() const;
	void ObtainProfitFromVisitor(int fee, int cost, AVisitorInterface& visitor);
	bool CanHaveScaredVisitors();
	bool CanHaveNormalVisitors();
	void LockScaredVisitors();
};

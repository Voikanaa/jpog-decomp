#pragma once

#include "game/AInteriorNetworkNames.h"
#include "game/AVisibleUnit.h"

class ACommonBuildingComponent;

// A building (SimJP.exe). Not written yet: only what finished code uses.
class AUnitBuilding : public AVisibleUnit
{
public:
	bool GetPathStartOrientation(AInteriorNetworkNames::NetworkTypes network, int path, Toshi::TVector3& position,
	                             Toshi::TVector3& direction);
	bool UnitEnterBuildingNetwork(AUnit& unit, AInteriorNetworkNames::NetworkTypes network, int path);

	ACommonBuildingComponent* GetCommonBuildingComponent();
	float GetHealthRatio();
	bool IsPerfectHealth();
	void SendDamageReminderEvent();

	static Toshi::TClass m_sClass;
};

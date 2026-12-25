#pragma once

#include "game/AInteriorNetworkNames.h"
#include "game/AVisibleUnit.h"
#include "game/AVisitorTemptation.h"

class ABuildingExit;
class ACommonBuildingComponent;
class AKinematicsObstructionArray;
class ARoadPoint;
class AVisComponent;
class AVisitorInterface;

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

	const AVisitorTemptation& GetTemptation() const { return m_oTemptation; }
	ABuildingExit* GetBuildingExitForRoad(const ARoadPoint& point); // null if it isn't at that point
	bool UnitEnterBuildingFromRoad(AUnit& unit, AInteriorNetworkNames::NetworkTypes network);
	AUnitBuilding* GetMasterBuilding();
	bool IsBuildingClosed();
	// How much the visitor wants to go in, and to which component.
	float ConsiderEnteringBuilding(AVisitorInterface& visitor, AVisComponent*& component);
	void VisitorRejectsBuilding(AVisitorInterface& visitor, AVisComponent* component);

	virtual bool IsBuildingComponentFull(AUnitComponent& component) const;
	virtual float GetBuildingComponentPopulationRatio(AUnitComponent& component) const;
	virtual AKinematicsObstructionArray* GetKinematicsObstructionArray();
	virtual void ApplyVisitorAtBuildingEffect(AVisitorInterface* visitor);

	static bool TSTDCALL MatchIsNotBuilding(AUnit* unit);

	static Toshi::TClass m_sClass;

protected:
	AVisitorTemptation m_oTemptation;
};

#pragma once

#include "game/AUnitProxy.h"
#include "game/AVisitorTemptation.h"
#include "toshi/kernel/containers/TManagedPtr.h"

class AKinematicsObstructionArray;
class ARoadPoint;
class AUnitBuilding;

// Where roads meet or a road ends (SimJP.exe): the buildings there and what attracts visitors.
class ARoadIntersection
{
public:
	ARoadIntersection();
	ARoadIntersection(const ARoadIntersection&) = delete;
	ARoadIntersection& operator=(const ARoadIntersection&) = delete;
	~ARoadIntersection();

	void AddBuilding(AUnitBuilding* building); // at most four
	bool RemoveBuilding(AUnitBuilding* building);
	bool RemoveBuilding(int index);
	void RemoveAllBuildings();
	void CheckForDestroyedBuildings(); // removes them
	int GetNumBuildings();
	AUnitBuilding* GetBuilding(int index);
	AKinematicsObstructionArray* GetKinematicsObstructionArray(); // of the first building that has one

	AVisitorTemptation& GetTemptation();
	const AVisitorTemptation& GetTemptation() const;
	bool AddEffect(const AVisitorTemptation& other, float distance); // ignores the distance

	// Where a visitor at `point`, the place of this intersection, can go. Adds the buildings to those in the array.
	void GetDecisionTemptations(const ARoadPoint& point, AVisitorTemptationRef* const buildings, int& numBuildings,
	                            AVisitorTemptationRef* const roads, int& numRoads);

private:
	static constexpr int MAX_BUILDINGS = 4;

	AKinematicsObstructionArray* GetKinematicsObstructionArrayFromBuildings();

	AVisitorTemptation m_oTemptation;
	Toshi::TManagedPtr<AUnitProxy> m_apBuildings[MAX_BUILDINGS];
	int m_iNumBuildings;
};

JPOG_ASSERT_SIZE(ARoadIntersection, 0x20);

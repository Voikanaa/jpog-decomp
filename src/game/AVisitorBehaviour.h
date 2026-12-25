#pragma once

#include "common/layout.h"
#include "game/AInteriorNetworkNames.h"
#include "game/AVisitorTemptation.h"

class ARoadPoint;
class ARoadSegment;
class ASteer;
class AUnitBuilding;
class AUnitComponent;
class AVisitorInterface;

// How a visitor chooses the way at a point of the roads (SimJP.exe).
class AVisitorBehaviour
{
public:
	AVisitorBehaviour();

	bool Create(); // always true
	void Update(float time, AVisitorInterface& visitor, ASteer& steer);
	void RoadPointInvalidated(ARoadPoint* point);

private:
	void ProcessTemptations(const ARoadPoint& point, ASteer& steer, AVisitorInterface& visitor);
	// Gives null for the building if the visitor goes into none.
	void CalculateBuildingTemptations(AVisitorInterface& visitor, const AVisitorTemptationRef* const temptations,
	                                  int count, const ARoadPoint& point, AUnitBuilding*& building,
	                                  AUnitComponent*& component, AInteriorNetworkNames::NetworkTypes& network);
	// Gives the index of the road, or -1.
	void CalculateRoadTemptations(AVisitorInterface& visitor, const AVisitorTemptationRef* const temptations, int count,
	                              const ARoadSegment* current, int& index);

	static AVisitorTemptationRef sm_aoBuildingDecisionTemptations[8];
	static AVisitorTemptationRef sm_aoRoadDecisionTemptations[8];
	static const int scm_iPathTemptationAddedNoise;
	static const int scm_iPathTemptationMinLevel;
	static const int scm_iUTurnDampening;
	static const float scm_fMinThresholdDriveLevel;

	const ARoadPoint* m_pLastPoint;
	const ARoadPoint* m_pPointBefore; // the one before the last
};

JPOG_ASSERT_SIZE(AVisitorBehaviour, 8);

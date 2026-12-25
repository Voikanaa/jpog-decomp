#include "game/ARoadIntersection.h"

#include "game/ABuildingExit.h"
#include "game/ARoadPoint.h"
#include "game/AUnitBuilding.h"

ARoadIntersection::ARoadIntersection() : m_iNumBuildings(0)
{
}

ARoadIntersection::~ARoadIntersection() = default;

void ARoadIntersection::AddBuilding(AUnitBuilding* building)
{
	CheckForDestroyedBuildings();
	m_apBuildings[m_iNumBuildings++] = jpog::GetUnitProxy(*building);
}

bool ARoadIntersection::RemoveBuilding(AUnitBuilding* building)
{
	CheckForDestroyedBuildings();
	for (int i = 0; i < m_iNumBuildings; ++i)
		if (GetBuilding(i) == building)
			return RemoveBuilding(i);
	return false;
}

bool ARoadIntersection::RemoveBuilding(int index)
{
	const int last = m_iNumBuildings - 1;
	m_apBuildings[index].Release();
	if (index < last)
	{
		m_apBuildings[index] = m_apBuildings[last];
		m_apBuildings[last].Release();
	}
	m_iNumBuildings = last;
	return true;
}

void ARoadIntersection::RemoveAllBuildings()
{
	for (int i = 0; i < m_iNumBuildings; ++i)
		m_apBuildings[i].Release();
	m_iNumBuildings = 0;
}

void ARoadIntersection::CheckForDestroyedBuildings()
{
	for (int i = 0; i < m_iNumBuildings; ++i) // as in the original, skips the one that takes the place
		if (!GetBuilding(i))
			RemoveBuilding(i);
}

int ARoadIntersection::GetNumBuildings()
{
	CheckForDestroyedBuildings();
	return m_iNumBuildings;
}

AUnitBuilding* ARoadIntersection::GetBuilding(int index)
{
	return m_apBuildings[index] ? static_cast<AUnitBuilding*>(m_apBuildings[index]->GetUnit()) : nullptr;
}

AKinematicsObstructionArray* ARoadIntersection::GetKinematicsObstructionArray()
{
	return m_iNumBuildings > 0 ? GetKinematicsObstructionArrayFromBuildings() : nullptr;
}

AKinematicsObstructionArray* ARoadIntersection::GetKinematicsObstructionArrayFromBuildings()
{
	for (int i = 0; i < m_iNumBuildings; ++i)
		if (AUnitBuilding* building = GetBuilding(i))
			if (AKinematicsObstructionArray* obstructions = building->GetKinematicsObstructionArray())
				return obstructions;
	return nullptr;
}

AVisitorTemptation& ARoadIntersection::GetTemptation()
{
	return m_oTemptation;
}

const AVisitorTemptation& ARoadIntersection::GetTemptation() const
{
	return m_oTemptation;
}

bool ARoadIntersection::AddEffect(const AVisitorTemptation& other, float)
{
	return m_oTemptation.AddEffect(other, 0, false);
}

void ARoadIntersection::GetDecisionTemptations(const ARoadPoint& point, AVisitorTemptationRef* const buildings,
                                               int& numBuildings, AVisitorTemptationRef* const roads, int& numRoads)
{
	numRoads = 0;
	const Toshi::TNodeList<ARoadSegmentRefNode>& segments = point.GetSegments();
	for (ARoadSegmentRefNode* node = segments.Begin(); node != segments.End(); node = node->Next())
	{
		int distance;
		ARoadSegment* segment = node->m_pSegment.Get();
		ARoadPoint* end = segment->GetOtherIntersection(point, distance);
		roads[numRoads++].AssignRoadTemptation(end ? end->GetTemptation() : nullptr, segment, end, distance);
	}

	CheckForDestroyedBuildings();
	for (int i = 0; i < m_iNumBuildings; ++i)
	{
		AUnitBuilding* building = GetBuilding(i);
		ABuildingExit* exit = building->GetBuildingExitForRoad(point);
		if (exit && exit->DoesHaveAnyInteriorLinks())
			buildings[numBuildings++].AssignBuildingTemptation(&building->GetTemptation(), building);
	}
}

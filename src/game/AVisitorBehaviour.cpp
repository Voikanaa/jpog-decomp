#include "game/AVisitorBehaviour.h"

#include "game/ABuildingExit.h"
#include "game/ACommonBuildingComponent.h"
#include "game/AConstants.h"
#include "game/AExperienceModifiers.h"
#include "game/AParkEntranceComponent.h"
#include "game/AParkManager.h"
#include "game/ARoadIntersection.h"
#include "game/ARoadPoint.h"
#include "game/ARoadSegment.h"
#include "game/ASteer.h"
#include "game/AUnitBuilding.h"
#include "game/AVisComponent.h"
#include "game/AVisitorInterface.h"
#include "game/ParkState.h"
#include "toshi/kernel/math/TRandom.h"

#include <initializer_list>

namespace
{

using Types = AConstantTypes;
using NetworkTypes = AInteriorNetworkNames::NetworkTypes;

// The buildings' networks that visitors enter from the road.
constexpr auto NETWORK_NORMAL = static_cast<NetworkTypes>(1);
constexpr auto NETWORK_EXIT = static_cast<NetworkTypes>(3);
constexpr auto NETWORK_SCARED = static_cast<NetworkTypes>(5);

} // namespace

AVisitorTemptationRef AVisitorBehaviour::sm_aoBuildingDecisionTemptations[8];
AVisitorTemptationRef AVisitorBehaviour::sm_aoRoadDecisionTemptations[8];
const int AVisitorBehaviour::scm_iPathTemptationAddedNoise = 3;
const int AVisitorBehaviour::scm_iPathTemptationMinLevel = 30;
const int AVisitorBehaviour::scm_iUTurnDampening = 1;
const float AVisitorBehaviour::scm_fMinThresholdDriveLevel = 0.5f;

AVisitorBehaviour::AVisitorBehaviour() : m_pLastPoint(nullptr), m_pPointBefore(nullptr)
{
}

bool AVisitorBehaviour::Create()
{
	return true;
}

void AVisitorBehaviour::RoadPointInvalidated(ARoadPoint* point)
{
	if (m_pLastPoint == point)
		m_pLastPoint = nullptr;
	if (m_pPointBefore == point)
		m_pPointBefore = nullptr;
}

void AVisitorBehaviour::Update(float, AVisitorInterface& visitor, ASteer& steer)
{
	if (!steer.HasArrived())
		return;
	const ARoadPoint* point = steer.GetCurrentRoadPoint();
	if (!point)
		return;
	if (point->GetNumSegments() > 0)
	{
		// The buildings here and at the next points.
		const auto applyBuildings = [&visitor](ARoadIntersection* intersection)
		{
			if (!intersection || intersection->GetNumBuildings() <= 0)
				return;
			intersection->CheckForDestroyedBuildings();
			const int count = intersection->GetNumBuildings();
			for (int i = 0; i < count; ++i)
				intersection->GetBuilding(i)->ApplyVisitorAtBuildingEffect(&visitor);
		};
		applyBuildings(point->GetRoadIntersection());
		const auto& segments = point->GetSegments();
		for (auto* node = segments.Begin(); node != segments.End(); node = node->Next())
			applyBuildings(node->m_pSegment.Get()->GetOtherEnd(point)->GetRoadIntersection());
	}
	ProcessTemptations(*point, steer, visitor);
	m_pPointBefore = m_pLastPoint;
	m_pLastPoint = point;
}

void AVisitorBehaviour::ProcessTemptations(const ARoadPoint& point, ASteer& steer, AVisitorInterface& visitor)
{
	int numBuildings = 0;
	int numRoads = 0;
	point.GetDecisionTemptations(sm_aoBuildingDecisionTemptations, numBuildings, sm_aoRoadDecisionTemptations,
	                             numRoads);
	AUnitBuilding* building = nullptr;
	AUnitComponent* component = nullptr;
	auto network = static_cast<NetworkTypes>(0);
	if (!visitor.GetVisitorFlag(AVisitorInterface::VISITOR_IGNORES_BUILDINGS))
	{
		CalculateBuildingTemptations(visitor, sm_aoBuildingDecisionTemptations, numBuildings, point, building,
		                             component, network);
	}
	if (building)
	{
		visitor.SetVisitorFlag(AVisitorInterface::VISITOR_LEFT_BUILDING, true);
		building->UnitEnterBuildingFromRoad(visitor, network);
		return;
	}
	visitor.ConsiderLeavingPark();
	int road = 0;
	CalculateRoadTemptations(visitor, sm_aoRoadDecisionTemptations, numRoads, steer.GetCurrentRoadSegment(), road);
	if (road < 0)
	{
		steer.Command_WanderPathfindingSpecific();
		return;
	}
	visitor.DecrementWanderRandomCount();
	visitor.SetVisitorFlag(AVisitorInterface::VISITOR_LEFT_BUILDING, false);
	steer.Command_SetTargetRoadSegment(*sm_aoRoadDecisionTemptations[road].GetRoadSegment());
}

void AVisitorBehaviour::CalculateBuildingTemptations(AVisitorInterface& visitor,
                                                     const AVisitorTemptationRef* const temptations, int count,
                                                     const ARoadPoint& point, AUnitBuilding*& building,
                                                     AUnitComponent*& component, NetworkTypes& network)
{
	const bool isLeaving = visitor.DoesVisitorWantToLeavePark();
	const bool wantsSafety = visitor.DoesVisitorWantSafety();
	const bool isStuck = visitor.GetSteer().GetCurrentRoadPoint()->GetNumSegments() == 0;
	const bool hasLeftBuilding = visitor.GetVisitorFlag(AVisitorInterface::VISITOR_LEFT_BUILDING);
	building = nullptr;
	component = nullptr;
	network = static_cast<NetworkTypes>(0);
	float best = 0.0f;
	bool isScared = false; // quirk `visitor-scared`: stays true if a later building is better
	Toshi::TRandom& random = jpog::GetGameRandom();

	for (int i = 0; i < count; ++i)
	{
		AUnitBuilding* current = temptations[i].GetBuilding();
		AUnitBuilding* master = current->GetMasterBuilding();
		ACommonBuildingComponent* common = master->GetCommonBuildingComponent();
		AUnitComponent* entrance = master->GetComponent(AParkEntranceComponent::m_sClass);
		if (!entrance && common->GetHealthRatio() <= AConstants::GetFloatConstant(Types::VisBuildingHealthForDontEnter))
			continue;

		float value = 0.0f;
		AUnitComponent* valueComponent = nullptr;
		auto valueNetwork = static_cast<NetworkTypes>(0);
		if ((isLeaving || wantsSafety || isStuck) && entrance)
		{
			value = 1.0f;
			valueComponent = entrance;
			valueNetwork = NETWORK_EXIT;
		}
		if (wantsSafety && value < 1.0f)
		{
			auto* shelter = static_cast<AVisComponent*>(master->GetComponent(AVisComponent::m_sClass));
			if (shelter && shelter->GetPrimaryVisitorDrive() == AVisitorInterface::DRIVE_SECURITY && !common->IsFull())
			{
				value = 1.0f;
				valueComponent = shelter;
				valueNetwork = NETWORK_NORMAL;
			}
		}
		if (wantsSafety && value < 1.0f && !hasLeftBuilding)
		{
			ABuildingExit* exit = current->GetBuildingExitForRoad(point);
			if (exit && exit->GetInteriorLinkForNetwork(*current, NETWORK_SCARED, 0) &&
			    common->CanHaveScaredVisitors() && !common->IsFull() && random.GetFloat() < 0.2f)
			{
				value = 1.0f;
				isScared = true;
				valueComponent = common;
				valueNetwork = NETWORK_SCARED;
			}
		}
		if (!isLeaving && !wantsSafety && !isStuck)
		{
			AVisComponent* attraction = nullptr;
			value = 0.0f;
			if (!hasLeftBuilding && common->CanHaveNormalVisitors())
				value = master->ConsiderEnteringBuilding(visitor, attraction);
			valueComponent = attraction;
			valueNetwork = NETWORK_NORMAL;
		}
		if (best <= value)
		{
			best = value;
			building = current;
			component = valueComponent;
			network = valueNetwork;
		}
	}

	if (!building)
		return;
	const float chance = random.GetFloat();
	if (!component)
		building = nullptr;
	else if (best < chance)
	{
		if (component->IsA(AVisComponent::m_sClass))
			building->GetMasterBuilding()->VisitorRejectsBuilding(visitor, static_cast<AVisComponent*>(component));
		component = nullptr;
		building = nullptr;
	}
	else if (isScared)
		building->GetMasterBuilding()->GetCommonBuildingComponent()->LockScaredVisitors();
}

void AVisitorBehaviour::CalculateRoadTemptations(AVisitorInterface& visitor,
                                                 const AVisitorTemptationRef* const temptations, int count,
                                                 const ARoadSegment* current, int& index)
{
	using Temptation = AVisitorTemptation;
	const auto constant = [](Types::eFloatConstants name) { return AConstants::GetFloatConstant(name); };
	const bool isLeaving = visitor.DoesVisitorWantToLeavePark();
	const bool wantsSafety = visitor.DoesVisitorWantSafety();
	Toshi::TRandom& random = jpog::GetGameRandom();
	int best = -1;
	index = -1;
	for (int i = 0; i < count; ++i)
	{
		const AVisitorTemptationRef& road = temptations[i];
		const Temptation* temptation = road.GetTemptation();
		const auto getValue = [&road, temptation](Temptation::TYPES type)
		{
			const int value = temptation->GetValue(type) - road.GetDistance();
			return value < 1 ? 0 : value;
		};
		int score = 0;
		if (road.GetRoadSegment()->IsFull())
			score = -2;
		else if (isLeaving)
			score = temptation ? getValue(Temptation::TYPE_EXIT) : 0;
		else if (wantsSafety)
			score = temptation ? getValue(Temptation::TYPE_SAFE) : 0;
		else
		{
			bool isExploring = true;
			if (temptation && !visitor.IsWanderingRandomly())
			{
				isExploring = !visitor.IsAnyDriveVeryHigh();
				const float wantsDinosaurs = visitor.GetWantToVisitDinosaurWeight();
				const float shopWeight = constant(Types::VisBehavSouvenirPathWeight);
				const AExperienceModifiers& modifiers = *visitor.GetDinoExperienceModifiers();
				const auto getNeed = [&](Temptation::TYPES type, AVisitorInterface::VisitorDrive drive)
				{
					return static_cast<int>(static_cast<float>(getValue(type)) *
					                        visitor.GetVisitorDriveThresholded(drive, scm_fMinThresholdDriveLevel));
				};
				score = getNeed(Temptation::TYPE_FOOD, AVisitorInterface::DRIVE_HUNGER);
				score += getNeed(Temptation::TYPE_REST, AVisitorInterface::DRIVE_FATIGUE);
				score += getNeed(Temptation::TYPE_WASTE, AVisitorInterface::DRIVE_WASTE);
				score += static_cast<int>(visitor.GetVisitorSouvenirDesire() * shopWeight *
				                          static_cast<float>(getValue(Temptation::TYPE_SHOP)));

				float dinosaurs = 0.0f;
				float sum = 0.0f;
				for (int quality = 0; quality < AQualities::QUALITY_COUNT; ++quality)
				{
					const float modifier = modifiers.GetValue(quality);
					const int value = getValue(static_cast<Temptation::TYPES>(Temptation::TYPE_DINO_VIOLENT + quality));
					dinosaurs = modifier * static_cast<float>(value) + dinosaurs;
					sum += modifier;
				}
				dinosaurs *= wantsDinosaurs;
				const float experience = visitor.GetVisitorDrive(AVisitorInterface::DRIVE_DINO_EXPERIENCE);
				if (experience <= constant(Types::VisVeryLowDExpEffectLevel))
					dinosaurs *= constant(Types::VisBehavDinoExpVLowBoost);
				else if (experience <= constant(Types::VisLowDExpEffectLevel))
					dinosaurs *= constant(Types::VisBehavDinoExpLowBoost);
				score += static_cast<int>(dinosaurs / sum);
			}
			if (current && current == road.GetRoadSegment())
				score -= scm_iUTurnDampening;
			else if (isExploring)
			{
				// New places are better than those where it comes from.
				if (const ARoadPoint* end = road.GetRoadPoint())
				{
					for (const ARoadPoint* old : std::initializer_list<const ARoadPoint*>{m_pLastPoint, m_pPointBefore})
					{
						if (old && isExploring)
							isExploring = end != old && !end->IsConnected(const_cast<ARoadPoint*>(old));
					}
				}
				if (isExploring)
				{
					if (score < scm_iPathTemptationMinLevel)
						score = scm_iPathTemptationMinLevel;
					score += random.GetInt(0, scm_iPathTemptationAddedNoise);
				}
			}
		}
		if (score > best || (score == best && random.GetFloat() < 0.5f))
		{
			best = score;
			index = i;
		}
	}
}

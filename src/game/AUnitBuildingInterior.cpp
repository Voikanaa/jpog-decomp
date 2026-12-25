#include "game/AAnimatableObject.h"
#include "game/ABuildingExit.h"
#include "game/ABuildingSteer.h"
#include "game/ACommonBuildingComponent.h"
#include "game/AConstants.h"
#include "game/AInteriorNetwork.h"
#include "game/AInteriorPath.h"
#include "game/ARoadPoint.h"
#include "game/AUnitAestheticBoostEffect.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitManager.h"
#include "game/AVisComponent.h"
#include "game/AVisitorInterface.h"
#include "game/UnitLink.h"
#include "game/WeightedChoice.h"

#include <algorithm>

using Toshi::TVector3;

namespace
{

using Units = Toshi::TNodeList<Toshi::TNodeWrapper<AUnit>>;

AInteriorNetworkNames::NetworkTypes GetNetworkOf(AUnit& unit)
{
	return static_cast<ABuildingSteer&>(unit.GetSteer()).GetNetworkType();
}

// Calls `remove` for each unit in the building that isn't going to be deleted anyway.
template <class Function> void ForEachUnitInside(AUnitBuilding& building, Function remove)
{
	Units units;
	AUnitManager::GetUnitManager()->FindUnitsInBuilding(building, units);
	for (auto* node = units.Begin(); node != units.End(); node = node->Next())
	{
		if (!node->m_pObject->IsDying())
			remove(*node->m_pObject);
	}
	units.DeleteAll();
}

} // namespace

// Exits

int AUnitBuilding::GetMaxBuildings()
{
	return m_iNumExits;
}

ABuildingExit* AUnitBuilding::GetBuildingExitForIndex(int index)
{
	return &m_pExits[index];
}

int AUnitBuilding::GetBuildingExitIndexForRoad(const ARoadPoint* point) const
{
	for (int i = 0; i < m_iNumExits; ++i)
	{
		if (m_pExits[i].GetRoadPoint() == point)
			return i;
	}
	return -1;
}

ABuildingExit* AUnitBuilding::GetBuildingExitForRoad(const ARoadPoint& point)
{
	const int index = GetBuildingExitIndexForRoad(&point);
	return index == -1 ? nullptr : &m_pExits[index];
}

const ARoadPoint* AUnitBuilding::GetRoadPointForNetwork(AInteriorNetworkNames::NetworkTypes network)
{
	for (int i = 0; i < m_iNumExits; ++i)
	{
		if (m_pExits[i].GetInteriorLinkForNetwork(*this, network, 0) && m_pExits[i].GetRoadPoint())
			return m_pExits[i].GetRoadPoint();
	}
	return nullptr;
}

ARoadPoint* AUnitBuilding::GetFirstRoadPoint() const
{
	for (int i = 0; i < m_iNumExits; ++i)
	{
		if (m_pExits[i].GetRoadPoint())
			return m_pExits[i].GetRoadPoint();
	}
	return nullptr;
}

ARoadPoint* AUnitBuilding::GetRandomRoadPoint() const
{
	jpog::WeightedChoice<int> choice;
	for (int i = 0; i < m_iNumExits; ++i)
		choice.Add(m_pExits[i].GetRoadPoint() ? 1 : 0);
	return choice.GetTotal() == 0 ? nullptr : m_pExits[choice.Choose()].GetRoadPoint();
}

bool AUnitBuilding::IsConnectedToRoad() const
{
	return GetFirstRoadPoint() != nullptr;
}

bool AUnitBuilding::ShouldAddTemptationForRoadPoint(ARoadPoint* point)
{
	if (!m_bAreVisitorsAllowed)
		return false;
	const ABuildingExit* exit = GetBuildingExitForRoad(*point);
	return exit && exit->DoesHaveAnyInteriorLinks();
}

// Units inside

AInteriorNetwork& AUnitBuilding::GetInteriorNetworkForIndex(int index)
{
	return m_pNetworks[index];
}

AInteriorNetwork* AUnitBuilding::GetInteriorNetworkForType(AInteriorNetworkNames::NetworkTypes type)
{
	for (int i = 0; i < m_iNumNetworks; ++i)
	{
		if (m_pNetworks[i].GetNetworkType() == type)
			return &m_pNetworks[i];
	}
	return nullptr;
}

bool AUnitBuilding::GetPathStartOrientation(AInteriorNetworkNames::NetworkTypes network, int index, TVector3& position,
                                            TVector3& direction)
{
	for (int i = 0; i < m_iNumExits; ++i)
	{
		const AInteriorLink* link = m_pExits[i].GetInteriorLinkForNetwork(*this, network, index);
		AInteriorPath* path = link ? m_pNetworks[link->m_iNetwork].GetPath(link->m_iPath) : nullptr;
		if (path)
		{
			path->GetPathStartPosition(*this, position, direction);
			return true;
		}
	}
	return false;
}

bool AUnitBuilding::UnitEnterBuildingFromRoad(AUnit& unit, AInteriorNetworkNames::NetworkTypes network)
{
	const ARoadPoint* point = unit.GetSteer().GetCurrentRoadPoint();
	ABuildingExit* exit = point ? GetBuildingExitForRoad(*point) : nullptr;
	AInteriorLink* link = exit ? exit->GetInteriorLinkForNetwork(*this, network, 0) : nullptr;
	return link && UnitEnterBuilding(unit, *exit, *link);
}

bool AUnitBuilding::UnitEnterBuildingNetwork(AUnit& unit, AInteriorNetworkNames::NetworkTypes network, int index)
{
	for (int i = 0; i < m_iNumExits; ++i)
	{
		if (AInteriorLink* link = m_pExits[i].GetInteriorLinkForNetwork(*this, network, index))
			return UnitEnterBuilding(unit, m_pExits[i], *link);
	}
	return false;
}

bool AUnitBuilding::UnitEnterBuildingNetworkPath(AUnit& unit, AInteriorNetworkNames::NetworkTypes network, int path)
{
	for (int i = 0; i < m_iNumExits; ++i)
	{
		if (AInteriorLink* link = m_pExits[i].GetInteriorLinkForNetworkPath(*this, network, path))
			return UnitEnterBuilding(unit, m_pExits[i], *link);
	}
	return false;
}

bool AUnitBuilding::UnitEnterBuilding(AUnit& unit, ABuildingExit& exit, AInteriorLink& link)
{
	auto* steer = new ABuildingSteer;
	if (!steer->Create(unit, unit.GetSimLOD(), *this, exit, link))
		return false; // the original doesn't delete the steer either
	unit.SwitchToSteering(steer);
	unit.UnitHasEnteredBuilding(*this);
	GetCommonBuildingComponent()->UnitEnteredBuilding(unit);
	if (unit.IsVisitor())
	{
		const auto* attraction =
		    static_cast<const AVisComponent*>(GetMasterBuilding()->GetComponent(AVisComponent::m_sClass));
		static_cast<AVisitorInterface&>(unit).SetExpectedPayment(attraction ? attraction->GetVisitorFee() : 0);
	}
	return true;
}

void AUnitBuilding::UnitExitBuilding(AUnit& unit, LeaveBuildingReason reason)
{
	if (IsDying())
		return;
	AUnitBuilding* building = this;
	// The unit is thrown out. Visitors then stand on a road at once, others stay where they are.
	if (reason == static_cast<LeaveBuildingReason>(2) || reason == static_cast<LeaveBuildingReason>(3))
	{
		if (unit.IsVisitor() && !unit.IsDying())
		{
			const ARoadPoint* point = GetRandomRoadPoint();
			AUnitBuilding* linked = point ? nullptr : GetLinkedBuilding();
			if (linked)
			{
				building = linked;
				point = linked->GetFirstRoadPoint();
			}
			if (point)
			{
				const ARoadPoint::RoadPosition& roadPosition = point->GetPosition();
				TVector3 position(static_cast<float>(roadPosition.m_sX), 0.0f, static_cast<float>(roadPosition.m_sZ));
				unit.GetSteer().SetPosition(position);
			}
		}
		if (!unit.IsDying() && unit.IsA(AVisibleUnit::m_sClass))
		{
			AAnimatableObject& object = *static_cast<AVisibleUnit&>(unit).GetAnimatableObject();
			object.StopAllUserAnimationsInstant(false);
			object.SetAutoBlend(true);
		}
	}
	if (!unit.IsDying())
		unit.UnitHasExitedBuilding(*building, reason);
	building->GetCommonBuildingComponent()->UnitExitedBuilding(unit);
}

void AUnitBuilding::RemoveAllUnitsFromBuilding(LeaveBuildingReason reason)
{
	ForEachUnitInside(*this, [this, reason](AUnit& unit) { UnitExitBuilding(unit, reason); });
}

void AUnitBuilding::RemoveAllUnitsFromBuildingNetwork(LeaveBuildingReason reason,
                                                      AInteriorNetworkNames::NetworkTypes network)
{
	ForEachUnitInside(*this,
	                  [this, reason, network](AUnit& unit)
	                  {
		                  if (GetNetworkOf(unit) == network)
			                  UnitExitBuilding(unit, reason);
	                  });
}

void AUnitBuilding::RemoveAllUnitsFromBuildingExempt(LeaveBuildingReason reason,
                                                     AInteriorNetworkNames::NetworkTypes network)
{
	ForEachUnitInside(*this,
	                  [this, reason, network](AUnit& unit)
	                  {
		                  if (GetNetworkOf(unit) != network)
			                  UnitExitBuilding(unit, reason);
	                  });
}

// Visitors

bool AUnitBuilding::AreVisitorsAllowed()
{
	return m_bAreVisitorsAllowed;
}

bool AUnitBuilding::IsBuildingFull() const
{
	AUnitBuilding* linked = const_cast<AUnitBuilding*>(this)->GetLinkedBuilding();
	return GetCommonBuildingComponent()->IsFull() || (linked && linked->GetCommonBuildingComponent()->IsFull());
}

bool AUnitBuilding::IsBuildingComponentFull(AUnitComponent& component) const
{
	return component.IsFull() || IsBuildingFull();
}

float AUnitBuilding::GetBuildingComponentPopulationRatio(AUnitComponent& component) const
{
	return std::max(GetCommonBuildingComponent()->GetPopulationRatio(), component.GetPopulationRatio());
}

const AVisitorTemptation& AUnitBuilding::GetTemptation() const
{
	return m_oTemptation;
}

void AUnitBuilding::UpdateBuildingTemptations()
{
	if (m_iNumExits <= 0)
		return;
	AVisitorTemptation temptation;
	const int count = GetNumComponents();
	for (int i = 0; i < count; ++i)
		GetComponent(i)->AffectTemptation(temptation);
	bool hasExitOrSafeDropped;
	if (!m_oTemptation.Set(temptation, hasExitOrSafeDropped))
		return;
	for (int i = 0; i < m_iNumExits; ++i)
	{
		if (ARoadPoint* point = m_pExits[i].GetRoadPoint())
			point->SafeDirtyTemptation();
	}
}

float AUnitBuilding::ConsiderEnteringBuilding(AVisitorInterface& visitor, AVisComponent*& component)
{
	if (IsDying() || GetHealthRatio() <= AConstants::GetFloatConstant(AConstantTypes::MinHeathRatioForVisitorBuilding))
		return -1.0f; // `component` stays as it was
	float best = -1.0f;
	component = nullptr;
	const int count = GetNumComponents();
	for (int i = 0; i < count; ++i)
	{
		if (!GetComponent(i)->IsA(AVisComponent::m_sClass))
			continue;
		auto* attraction = static_cast<AVisComponent*>(GetComponent(i));
		const float value = visitor.ConsiderBuildingAttraction(*attraction);
		if (value > best)
		{
			best = value;
			component = attraction;
		}
	}
	return best;
}

void AUnitBuilding::VisitorRejectsBuilding(AVisitorInterface& visitor, AVisComponent* component)
{
	visitor.VisitorRejectsBuildingAttraction(*component);
}

void AUnitBuilding::ApplyVisitorAtBuildingEffect(AVisitorInterface* visitor)
{
	// Visitors don't feel safe near a building that is badly damaged.
	const float health = GetHealthRatio();
	const float penaltyStart = AConstants::GetFloatConstant(AConstantTypes::VisBuildingHealthForStartSecPenalty);
	if (health < penaltyStart)
	{
		const float maxPenalty = AConstants::GetFloatConstant(AConstantTypes::VisMaxSecPenaltyForBuildingHealth);
		visitor->ChangeVisitorDrive(AVisitorInterface::DRIVE_SECURITY,
		                            -(maxPenalty * (-health + penaltyStart) / penaltyStart),
		                            AVisitorData::VTHOUGHTS_NONE);
	}
	else if (m_pAestheticEffect)
		m_pAestheticEffect->ApplyEffect(visitor, true);
	const int count = GetNumComponents();
	for (int i = 0; i < count; ++i)
		GetComponent(i)->VisitorAtBuildingEffect(visitor);
}

#include "game/ACommonBuildingComponent.h"
#include "game/AMission.h"
#include "game/AParkManager.h"
#include "game/APositionArrow.h"
#include "game/ARootStateController.h"
#include "game/ASelectState.h"
#include "game/ASteer.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitManager.h"
#include "game/AUnitTraits.h"
#include "game/AVisComponent.h"
#include "game/ParkState.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector3.h"

using Toshi::TPCString;
using Toshi::TSystem;
using Toshi::TVector3;

// The functions of missions for buildings and other units, which the scripts keep in variables by their numbers.

namespace
{

constexpr float FAR_AWAY = 1000000.0f;
constexpr auto OVERRIDE_MISSION = static_cast<AUnitBuilding::OverrideStatus>(4);

TPCString GetPooled(const AParam& name)
{
	return TSystem::GetCStringPool()->Get(name.GetString());
}

TVector3 GetPosition(AUnit& unit)
{
	TVector3 position;
	unit.GetSteer().GetPosition(position);
	return position;
}

bool IsOfType(AUnit& unit, const TPCString& type)
{
	return type == unit.GetTypeInfo()->GetTypeName();
}

} // namespace

AUnit* jpog::MissionHelpers::GetVarUnit(const AParams& arguments, int index, const AParams& variables)
{
	return AUnitManager::GetUnitManager()->UnitRetrieveByUID_TempPtr(
	    static_cast<unsigned int>(GetVarInt(arguments, index, variables)));
}

// Quirk `mission-building-dying`: also those that are dying.
AParam AMission::GetBuildingCount(const AParams& arguments, AParams&)
{
	const TPCString type = GetPooled(arguments.GetParam(0));
	int count = 0;
	Toshi::TNodeList<AUnit>& units = AUnitManager::GetUnitManager()->GetUnitList();
	for (AUnit* unit = units.Begin(); unit != units.End(); unit = unit->Next())
	{
		if (IsOfType(*unit, type))
			++count;
	}
	return count;
}

// The square of the distance of two units; a large number if one doesn't exist.
AParam AMission::GetBuildingProximity(const AParams& arguments, AParams& variables)
{
	AUnit* first = jpog::MissionHelpers::GetVarUnit(arguments, 0, variables);
	AUnit* second = jpog::MissionHelpers::GetVarUnit(arguments, 1, variables);
	if (!first || !second)
		return FAR_AWAY;
	return TVector3::DistanceSq(GetPosition(*first), GetPosition(*second));
}

// The health of all buildings of a type: 1 is undamaged.
AParam AMission::SetBuildingDamage(const AParams& arguments, AParams&)
{
	const TPCString type = GetPooled(arguments.GetParam(0));
	const float health = arguments.GetParam(1).GetFloat();
	Toshi::TNodeList<AUnit>& units = AUnitManager::GetUnitManager()->GetUnitList();
	for (AUnit* unit = units.Begin(); unit != units.End(); unit = unit->Next())
	{
		if (unit->IsDying() || !unit->IsBuilding() || !IsOfType(*unit, type))
			continue;
		ACommonBuildingComponent& building = *static_cast<AUnitBuilding*>(unit)->GetCommonBuildingComponent();
		building.SetHealth(static_cast<int>(static_cast<float>(building.GetMaxHealth()) * health));
	}
	return true;
}

// Whether there is a building of the type whose player chose the attraction.
AParam AMission::AttractionExisits(const AParams& arguments, AParams&)
{
	const TPCString type = GetPooled(arguments.GetParam(0));
	const int attraction = arguments.GetParam(1).GetInt32();
	Toshi::TNodeList<AUnit>& units = AUnitManager::GetUnitManager()->GetUnitList();
	for (AUnit* unit = units.Begin(); unit != units.End(); unit = unit->Next())
	{
		if (unit->IsDying() || !unit->IsBuilding() || !IsOfType(*unit, type))
			continue;
		auto* component =
		    static_cast<AVisComponent*>(static_cast<AVisibleUnit*>(unit)->GetComponent(AVisComponent::m_sClass));
		if (component && component->GetAttractionNameIndex() == attraction)
			return true;
	}
	return false;
}

// Puts the arrow in front of a building. The other argument turns the way by that many quarters.
AParam AMission::SetBuildingArrowFront(const AParams& arguments, AParams& variables)
{
	AUnit* unit = jpog::MissionHelpers::GetVarUnit(arguments, 0, variables);
	if (!unit)
		return true; // the original doesn't check it
	const auto block = static_cast<float>(ASimJPTerrain::s_uiTerrainUIBlockSize);
	const float half = static_cast<float>(static_cast<AUnitBuilding*>(unit)->GetUIFootPrintY()) / 2.0f;
	const float distance = block / 2.0f + half * block;
	const int quarters = arguments.NumParams() < 2 ? -1 : arguments.GetParam(1).GetInt32();
	TVector3 direction;
	unit->GetSteer().GetFacingDir(direction);
	direction.RotateY(static_cast<float>(quarters) * Toshi::TMath::HALF_PI);
	m_pArrow->SetPosition(GetPosition(*unit) + direction * distance);
	m_pArrow->SetVisible(true);
	return true;
}

AParam AMission::SetBuildingArrowTop(const AParams& arguments, AParams& variables)
{
	AUnit* unit = jpog::MissionHelpers::GetVarUnit(arguments, 0, variables);
	if (!unit)
		return true; // the original doesn't check it
	m_pArrow->SetPosition(GetPosition(*unit));
	m_pArrow->SetTerrainHeightOffset(unit->GetTrait(TRAIT_CENTER_HEIGHT));
	m_pArrow->SetVisible(true);
	return true;
}

// The square of the distance of a unit to the arrow.
AParam AMission::CheckArrowProximity(const AParams& arguments, AParams& variables)
{
	AUnit* unit = jpog::MissionHelpers::GetVarUnit(arguments, 0, variables);
	if (!unit)
		return FAR_AWAY; // the original doesn't check it
	TVector3 position = m_pArrow->GetPosition().GetVector3XZ();
	AParkManager::GetTerrain()->SafeGetHeightPositionSet(position);
	return TVector3::DistanceSq(position, GetPosition(*unit));
}

AParam AMission::IsUnitDead(const AParams& arguments, AParams& variables)
{
	const AUnit* unit = jpog::MissionHelpers::GetVarUnit(arguments, 0, variables);
	return !unit || unit->IsUnitDead();
}

// The number of a unit of the type; argument 1 is how many to skip. 0 if there is none.
AParam AMission::FindUnitType(const AParams& arguments, AParams&)
{
	const TPCString type = GetPooled(arguments.GetParam(0));
	int skipped = arguments.GetParam(1).GetInt32();
	Toshi::TNodeList<AUnit>& units = AUnitManager::GetUnitManager()->GetUnitList();
	for (AUnit* unit = units.Begin(); unit != units.End(); unit = unit->Next())
	{
		if (!unit->IsDying() && IsOfType(*unit, type) && skipped-- == 0)
			return static_cast<int>(unit->GetUID());
	}
	return 0;
}

AParam AMission::CloseBuilding(const AParams& arguments, AParams& variables)
{
	AUnit* unit = jpog::MissionHelpers::GetVarUnit(arguments, 0, variables);
	if (unit && unit->IsBuilding())
	{
		auto& building = static_cast<AUnitBuilding&>(*unit);
		if (arguments.GetParam(1).GetBool())
		{
			building.SetOverrideFlag(OVERRIDE_MISSION);
		}
		else
		{
			building.ClearOverrideFlag(OVERRIDE_MISSION);
			building.SetBuildingClosed(false);
		}
	}
	return 0;
}

// The first unit of a type.
AParam AMission::SelectUnit(const AParams& arguments, AParams&)
{
	AUnit* unit = FindUnit(GetPooled(arguments.GetParam(0)));
	if (!unit)
		return false;
	jpog::GetRootStateController().GetCurrentGameState().TransferControl(new ASelectState(jpog::GetUnitProxy(*unit)));
	return true;
}

// The functions that the state machines call for the territory, the ground and targets.

#include "game/AActiveUnit.h"
#include "game/AAnimatableObject.h"
#include "game/ACommonBuildingComponent.h"
#include "game/ACreatureSteer.h"
#include "game/AFlock.h"
#include "game/ALocator.h"
#include "game/AParkManager.h"
#include "game/ASteer.h"
#include "game/ASteerManager.h"
#include "game/ASteerTraits.h"
#include "game/ATreeManager.h"
#include "game/AUnitBehaviour.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitHelicopter.h"
#include "game/AUnitManager.h"
#include "game/AUnitNNPerception.h"
#include "game/AUnitTerritory.h"
#include "game/AUnitTraits.h"
#include "game/AWallManager.h"
#include "game/ParkState.h"
#include "game/UnitLink.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/terrain/THeightField.h"

#include <algorithm>
#include <cmath>

using Toshi::TCString;
using Toshi::TManagedPtr;
using Toshi::TMath;
using Toshi::TVector2;
using Toshi::TVector3;

namespace
{

constexpr float MIN_VISIBILITY = 0.2f; // of a target that it wants to eat
constexpr float PANIC_RADIUS = 50.0f;
constexpr unsigned char DRIVE_PLAY = 0xD;
constexpr auto BUILDING_ENTRANCE = static_cast<AInteriorNetworkNames::NetworkTypes>(5);

TVector3 GetOffset(ASteer& from, ASteer& to)
{
	return to.GetPosition() - from.GetPosition();
}

bool IsFreeTarget(AUnit& unit, AUnit& target)
{
	return !target.GetCurrentlyInsideBuilding() && !unit.IsLineToUnitObstructed(target);
}

bool IsVisibleTarget(AUnit& unit, AUnit& target)
{
	return !target.GetCurrentlyInsideBuilding() && unit.GetLineToUnitVisiblityRating(target) >= MIN_VISIBILITY;
}

// Whether there is water that is at least a little deep.
bool IsInWater(const TVector3& position)
{
	const ASimJPTerrain* terrain = AParkManager::GetTerrain();
	const unsigned int x = static_cast<int>(position.x);
	const unsigned int z = static_cast<int>(position.z);
	return terrain && terrain->IsWater(x, z) &&
	       terrain->GetHeightField()->GetHeight(x, z) < -jpog::GetWaterHeight() + -0.1f;
}

// Ends the search if the unit likes to eat the target, and not the best one so far.
void SetDoneIfPreferred(const AUnit& unit, const AUnit& target, const AUnit* best, bool& isDone)
{
	if (best && unit.IsPreferredPrey(target.GetUnitFlagID()) && !unit.IsPreferredPrey(best->GetUnitFlagID()))
		isDone = true;
}

} // namespace

AParam AActiveUnit::IsUnitInsideTerritory(const AParams& params)
{
	return IsUnitInsideTerritory(params.GetParam(0).GetFloat());
}

AParam AActiveUnit::AddTerritoryFactor(const AParams& params)
{
	return m_pTerritory && m_pTerritory->AddTerritoryFactor(params.GetParam(0).GetString(), &m_vTargetPosition,
	                                                        GetUnitFromProxy(m_pTarget), *this);
}

AParam AActiveUnit::LockTargetTerritoryBhvr(const AParams& params)
{
	AUnit* target = GetTargetedUnit();
	if (target && target->IsActiveUnit())
		static_cast<AActiveUnit*>(target)->SetFlags(STATE_TERRITORY_LOCKED, params.GetParam(0).GetBool());
	return true;
}

AParam AActiveUnit::LockTerritoryBhvr(const AParams& params)
{
	SetFlags(STATE_TERRITORY_LOCKED, params.GetParam(0).GetBool());
	return true;
}

AParam AActiveUnit::SetTerritoryScriptRunning(const AParams& params)
{
	SetFlags(STATE_TERRITORY_SCRIPT, params.GetParam(0).GetBool());
	return true;
}

AParam AActiveUnit::IsTargetTerritoryScriptRunning(const AParams&)
{
	const AUnit* target = GetTargetedUnit();
	return target && target->IsActiveUnit() &&
	       static_cast<const AActiveUnit*>(target)->HasFlags(STATE_TERRITORY_SCRIPT);
}

AParam AActiveUnit::IsTargetTerritoryAllowed(const AParams&)
{
	const AUnit* target = GetTargetedUnit();
	return target && target->IsDinosaur() && static_cast<const AActiveUnit*>(target)->IsTerritoryAllowed();
}

AParam AActiveUnit::SetTerritoryUpdateNeeded(const AParams& params)
{
	SetFlags(STATE_TERRITORY_UPDATE, params.GetParam(0).GetBool());
	return true;
}

AParam AActiveUnit::SetDefendTerritory(const AParams& params)
{
	SetFlags(STATE_DEFEND_TERRITORY, params.GetParam(0).GetBool());
	return true;
}

AParam AActiveUnit::IsInGrazeArea(const AParams&)
{
	const ASimJPTerrain* terrain = AParkManager::GetTerrain();
	if (!terrain)
		return false;
	const TVector3 position = m_pSteer->GetPosition();
	return terrain->IsGrass(static_cast<int>(position.x), static_cast<int>(position.z));
}

AParam AActiveUnit::IsInWaterArea(const AParams&)
{
	return IsInWater(m_pSteer->GetPosition());
}

AParam AActiveUnit::IsAwayFromWater(const AParams& params)
{
	const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	const int range = static_cast<int>(params.GetParam(0).GetFloat() + 3.0f);
	const TVector3 position = m_pSteer->GetPosition();
	const int x = static_cast<int>(position.x);
	const int z = static_cast<int>(position.z);
	const int sizeX = static_cast<int>(terrain.GetHeightField()->GetFieldSizeX());
	const int sizeZ = static_cast<int>(terrain.GetHeightField()->GetFieldSizeZ());
	const int endX = std::clamp(x + range, 0, sizeX);
	const int endZ = std::clamp(z + range, 0, sizeZ);
	for (int cellX = std::clamp(x - range, 0, sizeX); cellX <= endX; cellX += 4)
	{
		for (int cellZ = std::clamp(z - range, 0, sizeZ); cellZ <= endZ; cellZ += 4)
		{
			if (terrain.IsWater(cellX, cellZ))
				return false;
		}
	}
	return true;
}

AParam AActiveUnit::AcquireTree(const AParams& params)
{
	const int maxRange = params.GetParam(0).GetInt32();
	const int maxX = static_cast<int>(AParkManager::GetTerrain()->GetHeightField()->GetFieldSizeX()) - 1;
	const int maxZ = static_cast<int>(AParkManager::GetTerrain()->GetHeightField()->GetFieldSizeZ()) - 1;
	const int step = static_cast<int>(ASimJPTerrain::s_uiTerrainUIBlockSize);

	// The square at the park's edge is moved inside.
	const auto moveInside = [](int& start, int& end, int max)
	{
		if (start < 0)
		{
			end -= start;
			start = 0;
		}
		else if (end > max)
		{
			start -= end - max;
			end = max;
		}
	};

	TVector3 tree;
	bool isLast = false;
	for (int range = step; !isLast; range += step)
	{
		if (range >= maxRange)
		{
			isLast = true;
			range = maxRange;
		}
		const TVector3 position = m_pSteer->GetPosition();
		int left = Toshi::TMath::RoundToInt(position.x) - range;
		int right = left + range * 2;
		int top = Toshi::TMath::RoundToInt(position.z) - range;
		int bottom = top + range * 2;
		moveInside(left, right, maxX);
		moveInside(top, bottom, maxZ);
		// Quirk `unit-acquire-tree`: finds nothing unless the second parameter is set.
		if (AParkManager::GetTreeManager()->GetType1PointInRegion(left, top, right, bottom, tree) &&
		    params.GetParam(1).GetBool())
		{
			const bool isPossible = m_pSteer->Command_SetTargetPoint(tree, nullptr);
			if (isPossible)
				m_vTargetPosition = tree;
			return isPossible;
		}
	}
	return false;
}

AParam AActiveUnit::EatFromTree(const AParams&)
{
	const TVector3 position = m_pSteer->GetPosition();
	const int amount = static_cast<int>(GetTrait(TRAIT_SIZE) * 4.347826f);
	AParkManager::GetTreeManager()->ReduceDensity(static_cast<int>(position.x), static_cast<int>(position.z), amount);
	return AParam();
}

AParam AActiveUnit::SetTargetsTargetToMe(const AParams&)
{
	AUnit* target = GetTargetedUnit();
	if (!target || !target->IsActiveUnit())
		return false;
	static_cast<AActiveUnit*>(target)->m_pTarget = m_pProxy;
	return true;
}

AParam AActiveUnit::SetTargetToFaceMe(const AParams&)
{
	AUnit* target = GetTargetedUnit();
	if (!target)
		return false;
	TVector3 direction = GetOffset(target->GetSteer(), *m_pSteer);
	direction.y = 0.0f;
	direction.Normalise();
	target->GetSteer().SetFacingDir(direction);
	return true;
}

AParam AActiveUnit::SetVisibility(const AParams& params)
{
	m_fVisibility = params.GetParam(0).GetFloat();
	return true;
}

AParam AActiveUnit::AcquireFence(const AParams& params)
{
	AWallUnitNode* wall =
	    AParkManager::GetWallManager()->GetClosestDinoBreakWall(m_pSteer->GetPosition(), params.GetParam(0).GetInt32());
	if (!wall)
		return false;
	// The third character of the type's name says how strong the fence is.
	const TCString type(wall->GetWallUnit()->GetTypeInfo()->GetName());
	const int strength = type.Length() > 3 ? type.GetString(0)[2] - '0' : 0;
	if (strength > static_cast<int>(m_afTraits[TRAIT_FENCE_BREAK]))
		return false;

	m_pTarget = jpog::GetUnitProxy(*wall->GetWallUnit());
	if (!GetUnitFromProxy(m_pTarget))
		return false;
	if (!params.GetParam(1).GetBool())
		return true;
	TVector3 position = m_pSteer->GetPosition() - wall->GetPosition();
	position.Normalise();
	position.Multiply(12.0f);
	position.Add(wall->GetPosition());
	return m_pSteer->Command_SetTargetPoint(position, nullptr);
}

AParam AActiveUnit::AcquireBuilding(const AParams&)
{
	unsigned int count;
	const AProxUnit* units = AUnitManager::GetUnitManager()->VicinityHashCompare(
	    m_pSteer->GetPosition(), GetTrait(TRAIT_VISUAL), count, false, 10, false, nullptr);
	const AUnit* closest = nullptr;
	float closestDistance = 0.0f;
	for (unsigned int i = 0; i < count; ++i)
	{
		if (!units[i].m_pUnit->IsA(AUnitBuilding::m_sClass))
			continue;
		AUnitBuilding& building = static_cast<AUnitBuilding&>(*units[i].m_pUnit);
		TVector3 position;
		TVector3 direction;
		if (building.GetCommonBuildingComponent()->GetPopulation() == 0 ||
		    !building.GetPathStartOrientation(BUILDING_ENTRANCE, 0, position, direction))
			continue;
		const float distance = (position - m_pSteer->GetPosition()).MagnitudeSq();
		if (!closest || distance < closestDistance)
		{
			m_vTargetPosition = position;
			m_vEffectVelocity = direction;
			closestDistance = distance;
			closest = &building;
		}
	}
	if (!closest)
		return false;
	m_pTarget = jpog::GetUnitProxy(*closest);
	return true;
}

AParam AActiveUnit::AcquireClosestAliveUnit(const AParams&)
{
	return AcquireTarget(HasFlags(STATE_NO_ATTACK) ? DiffNoAttackTypeUnitCompare : AnyAliveUnitCompare, m_pTarget);
}

AParam AActiveUnit::RemoveTargetFromPerception(const AParams&)
{
	return GetUnitFromProxy(m_pTarget) != nullptr; // the original does no more
}

AParam AActiveUnit::IsTargetPosWaterArea(const AParams&)
{
	return IsInWater(m_vTargetPosition);
}

AParam AActiveUnit::IsTargetHuman(const AParams&)
{
	const AUnit* target = GetTargetedUnit();
	return target && target->IsHuman();
}

AParam AActiveUnit::IsTargetVehicle(const AParams&)
{
	const AUnit* target = GetTargetedUnit();
	return target && target->IsVehicle();
}

AParam AActiveUnit::IsTargetDinosaur(const AParams&)
{
	const AUnit* target = GetTargetedUnit();
	return target && target->IsDinosaur();
}

AParam AActiveUnit::IsTargetHelicopter(const AParams&)
{
	const AUnit* target = GetTargetedUnit();
	return target && target->IsA(AUnitHelicopter::m_sClass);
}

AParam AActiveUnit::ControlHuman(const AParams&)
{
	AUnit* target = GetTargetedUnit();
	if (!target || !target->IsHuman() || !IsFreeTarget(*this, *target) || !target->ChooseUnitToDie(this))
		return false;
	MakePanicRegion(this, PANIC_RADIUS);
	return true;
}

AParam AActiveUnit::IsHumanWaitingToDie(const AParams&)
{
	const AUnit* target = GetTargetedUnit();
	return target && target->IsUnitWaitingToDie();
}

AParam AActiveUnit::IsHumanAttached(const AParams&)
{
	const AUnit* target = GetTargetedUnit();
	return target && target->IsUnitAttached();
}

AParam AActiveUnit::KillHuman(const AParams&)
{
	AUnit* target = GetTargetedUnit();
	if (!target || !target->IsHuman() || target->GetCurrentlyInsideBuilding())
		return false;
	SendEnclosureEvent("kill_human");
	target->HurtUnit(DAMAGE_INFINITE, static_cast<UnitHurtType>(1), this);
	return true;
}

AParam AActiveUnit::AcquireHuman(const AParams&)
{
	return AcquireTarget(IsHumanUnitCompare, m_pTarget) && IsFreeTarget(*this, *GetUnitFromProxy(m_pTarget));
}

AParam AActiveUnit::IsTargetInBuilding(const AParams&)
{
	AUnit* target = GetTargetedUnit();
	return target && target->GetCurrentlyInsideBuilding();
}

AParam AActiveUnit::IsTargetSameSpecies(const AParams&)
{
	const AUnit* target = GetTargetedUnit();
	return target && target->GetTypeInfo() == GetTypeInfo();
}

AParam AActiveUnit::SetKillCause(const AParams& params)
{
	return SetKillCause(params.GetParam(0).GetString());
}

AParam AActiveUnit::IsKillCause(const AParams& params)
{
	if (!IsDinosaur())
		return false;
	AUnitDinosaur& dinosaur = static_cast<AUnitDinosaur&>(*this);
	return params.GetParam(0).GetString().CompareNoCase(dinosaur.GetKillCauseString(dinosaur.GetKillCause()), -1) == 0;
}

AParam AActiveUnit::AcquireTarget(const AParams& params)
{
	return AcquireTarget(params.GetParam(0).GetString(), nullptr, m_pTarget);
}

AParam AActiveUnit::AcquireFlockTarget(const AParams& params)
{
	return AcquireTarget(params.GetParam(0).GetBool() ? IsFlockPlaymateCompare : IsPlaymateCompare, m_pTarget) &&
	       IsFreeTarget(*this, *GetUnitFromProxy(m_pTarget));
}

AParam AActiveUnit::AcquireLatchTarget(const AParams& params)
{
	return AcquireTarget(params.GetParam(0).GetString(), LatchUnitCompare, m_pTarget);
}

AParam AActiveUnit::AcquireCannibalFoodTarget(const AParams&)
{
	if (AcquireTarget(EdibleDinosCompare, m_pTarget) && IsVisibleTarget(*this, *GetUnitFromProxy(m_pTarget)))
		return true;
	if (AcquireTarget("food", IsNonCannibalFoodTargetCompare, m_pTarget) &&
	    IsVisibleTarget(*this, *GetUnitFromProxy(m_pTarget)))
		return true;
	return !HasFlags(STATE_NO_CANNIBAL) && AcquireTarget("food", IsCannibalFoodTargetCompare, m_pTarget) &&
	       IsVisibleTarget(*this, *GetUnitFromProxy(m_pTarget));
}

AParam AActiveUnit::AcquirePrefPrey(const AParams&)
{
	if (AcquireTarget(EdibleDinosCompare, m_pTarget) && IsVisibleTarget(*this, *GetUnitFromProxy(m_pTarget)))
		return true;
	return AcquireTarget("food", FoodPreferredCompare, m_pTarget);
}

AParam AActiveUnit::AcquireDinoTargetInProximity(const AParams& params)
{
	unsigned int count;
	const AProxUnit* units = AUnitManager::GetUnitManager()->VicinityHashCompare(
	    m_pSteer->GetPosition(), params.GetParam(0).GetFloat(), count, false, 50, false, nullptr);
	const float minHealth = params.GetParam(1).GetFloat();
	for (unsigned int i = 0; i < count; ++i)
	{
		const AUnit& unit = *units[i].m_pUnit;
		if (unit.GetUID() != GetUID() && unit.GetVar(VAR_HEALTH) >= minHealth && unit.IsA(AUnitDinosaur::m_sClass))
		{
			m_pTarget = jpog::GetUnitProxy(unit);
			return true;
		}
	}
	return false;
}

AParam AActiveUnit::WithinTargetDistance(const AParams& params)
{
	AUnit* target = GetTargetedUnit();
	if (!target)
		return false;
	TVector3 offset = GetOffset(target->GetSteer(), *m_pSteer);
	if (params.GetParam(1).GetBool())
		offset.y = 0.0f;
	const float distance = params.GetParam(0).GetFloat();
	return offset.MagnitudeSq() < distance * distance;
}

AParam AActiveUnit::WithinTargetDistanceParam(const AParams& params)
{
	AUnit* target = GetTargetedUnit();
	if (!target)
		return false;
	TVector3 offset = GetOffset(target->GetSteer(), *m_pSteer);
	if (params.GetParam(2).GetBool())
		offset.y = 0.0f;
	const float distance = m_pBehaviour->GetPassedParams().GetParam(params.GetParam(0).GetInt32()).GetFloat() +
	                       params.GetParam(1).GetFloat();
	return offset.MagnitudeSq() < distance * distance;
}

AParam AActiveUnit::InTargetProximity(const AParams& params)
{
	AUnit* target = GetTargetedUnit();
	if (!target)
		return false;
	TVector3 offset = GetOffset(target->GetSteer(), *m_pSteer);
	if (params.NumParams() == 2 && params.GetParam(1).GetBool())
		offset.y = 0.0f;
	const float distance = params.GetParam(0).GetFloat();
	return offset.MagnitudeSq() < distance * distance;
}

AParam AActiveUnit::InTargetProximityRadius(const AParams& params)
{
	AUnit* target = GetTargetedUnit();
	if (!target)
		return false;
	const TVector3 offset = GetOffset(target->GetSteer(), *m_pSteer);
	const float size = GetAnimatableObject()->GetModelSize();
	const bool isLenient = params.NumParams() != 2 || params.GetParam(1).GetBool();
	const float radii = m_pSteer->GetCollisionRadius() + target->GetSteer().GetCollisionRadius();
	float distance = radii + params.GetParam(0).GetFloat() * size;
	// Not so exact while nobody sees it.
	if (isLenient && HasFlags(STATE_FAR_AWAY) && target->IsA(AVisibleUnit::m_sClass))
	{
		AAnimatableObject* object = static_cast<AVisibleUnit*>(target)->GetAnimatableObject();
		if (object && !object->IsRender())
			distance = 10.0f * m_fDeltaTime * distance;
	}
	return offset.MagnitudeSq() < distance * distance;
}

AParam AActiveUnit::InSetPosProximity(const AParams& params)
{
	const float distance = params.NumParams() == 1 ? params.GetParam(0).GetFloat() : 8.0f;
	return (m_pSteer->GetPosition() - m_vTargetPosition).MagnitudeSq() < distance * distance;
}

AParam AActiveUnit::InSetPosProximityRadius(const AParams& params)
{
	const TVector3 offset = m_pSteer->GetPosition() - m_vTargetPosition;
	const float size = GetAnimatableObject()->GetModelSize();
	const float distance = m_pSteer->GetCollisionRadius() + params.GetParam(0).GetFloat() * size;
	return offset.MagnitudeSq() < distance * distance;
}

AParam AActiveUnit::InSetNuzzleProximity(const AParams& params)
{
	const float size = GetAnimatableObject()->GetModelSize();
	AUnit* target = GetTargetedUnit();
	if (!target)
		return false;
	// Beside the target, where SetNuzzleTargetPos put the unit.
	TVector3 side;
	side.CrossProduct(target->GetSteer().GetFacingDir(), TVector3::VEC_NEGY);
	side.Multiply(m_pBehaviour->GetPassedParams().GetParam(1).GetFloat());
	TVector3 position = target->GetSteer().GetPosition();
	position.Add(side);
	TVector3 offset = m_pSteer->GetPosition();
	offset.Subtract(position);
	const float distance = params.GetParam(0).GetFloat() * size;
	return offset.MagnitudeSq() < distance * distance;
}

AParam AActiveUnit::CanKnockTarget(const AParams& params)
{
	if (m_pSteer->GetSpeed() < params.GetParam(0).GetFloat())
		return false;
	AUnit* target = GetTargetedUnit();
	return target && target->IsActiveUnit() && static_cast<AActiveUnit*>(target)->IsLatchedOn();
}

AParam AActiveUnit::CanLatchTarget(const AParams&)
{
	AUnit* target = GetTargetedUnit();
	if (!target || !target->IsA(AVisibleUnit::m_sClass))
		return false;
	AAnimatableObject* object = static_cast<AVisibleUnit*>(target)->GetAnimatableObject();
	return object && object->GetLocatorSet()->GetFlags(ALocatorSet::FLAG_HAS_POINTS) && !target->IsVehicle() &&
	       object->GetLocatorSet()->GetNumFreeLocators() > 0;
}

AParam AActiveUnit::CanNuzzleTarget(const AParams&)
{
	AUnit* target = GetTargetedUnit();
	if (!target || !target->IsActiveUnit())
		return false;
	AActiveUnit& activeTarget = static_cast<AActiveUnit&>(*target);
	return !activeTarget.IsLatchedOn() && activeTarget.m_uiPrimaryDrive == DRIVE_PLAY &&
	       activeTarget.GetAnimatableObject()->IsAutoMovementBlendOn();
}

AParam AActiveUnit::SetNuzzleTargetPos(const AParams& params)
{
	AUnit* unit = GetTargetedUnit();
	if (!unit || !unit->IsActiveUnit())
		return false;
	AActiveUnit& target = static_cast<AActiveUnit&>(*unit);
	ASteer& targetSteer = target.GetSteer();
	float distance = params.GetParam(0).GetFloat();
	TVector3 direction = GetOffset(*m_pSteer, targetSteer);
	direction.Normalise();
	const float dot = TVector3::DotProduct(direction, m_pSteer->GetFacingDir());
	if (dot < 0.0f && !params.GetParam(1).GetBool())
		return false;

	float ahead = std::sqrt(m_pSteer->GetTraits().m_fGoalToleranceSquared) * 0.7f;
	TVector3 side;
	side.CrossProduct(targetSteer.GetFacingDir(), TVector3::VEC_NEGY);
	TVector3 up;
	up.CrossProduct(m_pSteer->GetFacingDir(), direction);
	if (up.y > 0.0f)
		distance = -distance;
	side.Multiply(distance);
	if (dot < 0.0f)
		ahead = -ahead;

	// On this side of the target, or else on the other one.
	const unsigned int level = static_cast<ACreatureSteer*>(m_pSteer)->GetLevel();
	for (const bool isOtherSide : {false, true})
	{
		m_vTargetPosition = targetSteer.GetFacingDir();
		m_vTargetPosition.Multiply(ahead);
		m_vTargetPosition.Add(targetSteer.GetPosition());
		if (isOtherSide)
			m_vTargetPosition.Subtract(side);
		else
			m_vTargetPosition.Add(side);
		TVector2 point(m_vTargetPosition.x, m_vTargetPosition.z);
		if (!ASteerManager::GetSteerManager()->IsPassable(point, level))
			continue;
		AParkManager::GetTerrain()->SafeGetHeight(m_vTargetPosition);
		target.m_vTargetPosition = direction; // quirk `unit-target-position`: not a position
		m_pBehaviour->GetPassedParams().SetParam(1, isOtherSide ? -distance : distance);
		return true;
	}
	return false;
}

bool AActiveUnit::LatchUnitCompare(const AUnit&, const AUnit& target, const AUnit*, bool&)
{
	if (!target.IsA(AVisibleUnit::m_sClass))
		return false;
	AAnimatableObject* object = static_cast<const AVisibleUnit&>(target).GetAnimatableObject();
	return object->GetLocatorSet()->GetFlags(ALocatorSet::FLAG_HAS_POINTS) && !target.IsVehicle();
}

bool AActiveUnit::AnyAliveUnitCompare(const AUnit&, const AUnit& target, const AUnit*, bool&)
{
	return !target.IsUnitDead() && !target.IsBuilding() && !target.IsHelicopter();
}

bool AActiveUnit::DiffNoAttackTypeUnitCompare(const AUnit& unit, const AUnit& target, const AUnit*, bool&)
{
	if (target.IsUnitDead() || target.IsHelicopter() || target.IsBuilding() ||
	    unit.GetTypeInfo() == target.GetTypeInfo())
		return false;
	if (!target.IsDinosaur())
		return true;
	const unsigned int spared = static_cast<const AActiveUnit&>(unit).m_uiNoAttackFlags;
	return (spared & (static_cast<const AUnitDinosaur&>(target).IsCarnivore() ? 1 : 2)) == 0;
}

bool AActiveUnit::IsPlaymateCompare(const AUnit& unit, const AUnit& target, const AUnit*, bool&)
{
	return target.IsDinosaur() && unit.IsPlaymate(target.GetUnitFlagID());
}

// Prefers those whose herd has room, the smallest herd first.
bool AActiveUnit::IsFlockPlaymateCompare(const AUnit& unit, const AUnit& target, const AUnit* best, bool& isDone)
{
	if (!target.IsDinosaur())
		return false;
	const bool isPlaymate = unit.IsPlaymate(target.GetUnitFlagID());
	if (!isPlaymate || !best)
		return isPlaymate;
	const AFlock* flock = target.GetFlock();
	const AFlock* bestFlock = best->GetFlock();
	const bool hasRoom = flock && flock->GetFlockSize() < flock->GetMaxFlockSize();
	if (!bestFlock)
	{
		if (hasRoom)
			isDone = true;
		else if (flock)
			return false;
	}
	else if (hasRoom && bestFlock->GetFlockSize() < flock->GetFlockSize())
	{
		isDone = true;
	}
	return true;
}

bool AActiveUnit::FoodPreferredCompare(const AUnit& unit, const AUnit& target, const AUnit* best, bool& isDone)
{
	if (!best)
		return true;
	if (unit.IsPreferredPrey(target.GetUnitFlagID()))
	{
		if (!unit.IsPreferredPrey(best->GetUnitFlagID()))
			isDone = true;
	}
	else if (target.GetNNPerception() && best->GetNNPerception())
	{
		if (target.GetNNPerception()->GetInputs()[1] < best->GetNNPerception()->GetInputs()[1])
			isDone = true;
	}
	return true;
}

bool AActiveUnit::IsCannibalFoodTargetCompare(const AUnit& unit, const AUnit& target, const AUnit*, bool&)
{
	return unit.GetTypeInfo() == target.GetTypeInfo() && unit.GetVar(VAR_FOOD_ENERGY) < 0.1f;
}

bool AActiveUnit::IsNonCannibalFoodTargetCompare(const AUnit& unit, const AUnit& target, const AUnit* best,
                                                 bool& isDone)
{
	if (unit.GetTypeInfo() == target.GetTypeInfo() ||
	    (target.IsHuman() && (target.IsUnitWaitingToDie() || target.IsUnitAttached())))
		return false;
	SetDoneIfPreferred(unit, target, best, isDone);
	return true;
}

bool AActiveUnit::KnockMusterCompare(const AUnit& unit, const AUnit& target, const AUnit*, bool&)
{
	if (!target.IsDinosaur() || target.GetTypeInfo() != unit.GetTypeInfo())
		return false;
	// The original changes the unit that it looks at too.
	static_cast<AUnitDinosaur&>(const_cast<AUnit&>(target))
	    .MusterUnit(TVector3::VEC_POSX, unit, static_cast<AUnitDinosaur::EMUSTERPRIORITY>(1));
	return true;
}

bool AActiveUnit::EdibleDinosCompare(const AUnit& unit, const AUnit& target, const AUnit* best, bool& isDone)
{
	if (!target.IsDinosaur() || !static_cast<const AActiveUnit&>(target).IsEdible() ||
	    unit.GetVar(VAR_FOOD_ENERGY) >= 0.85f)
		return false;
	SetDoneIfPreferred(unit, target, best, isDone);
	return true;
}

bool AActiveUnit::IsAttackableBuilding(const AUnit&, const AUnit& target, const AUnit*, bool&)
{
	return target.IsBuilding();
}

bool AActiveUnit::AnyUnitCompare(const AUnit&, const AUnit&, const AUnit*, bool&)
{
	return true;
}

bool AActiveUnit::IsHumanUnitCompare(const AUnit&, const AUnit& target, const AUnit*, bool&)
{
	return target.IsHuman();
}

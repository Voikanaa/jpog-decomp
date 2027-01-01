// What the ranger can hit, and what then happens; see AMiniRgrAttackState.cpp.

#include "game/AAnimatableObject.h"
#include "game/ACommonBuildingComponent.h"
#include "game/AConstants.h"
#include "game/ADinoInfo.h"
#include "game/ADiseaseManager.h"
#include "game/ALocator.h"
#include "game/AMiniRgrAttackState.h"
#include "game/AMusterPulseParticles.h"
#include "game/AParkManager.h"
#include "game/APlayerInfo.h"
#include "game/ARangerControllerList.h"
#include "game/ASoundManager.h"
#include "game/ASplashParticles.h"
#include "game/ASteer.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitDinosaur.h"
#include "game/AVisitorInterface.h"
#include "game/ParkState.h"
#include "game/UnitLink.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"

#include <cmath>

using Toshi::TCString;
using Toshi::TGUIColour;
using Toshi::TMath;
using Toshi::TVector2;
using Toshi::TVector3;
using Copter = AUnitHelicopterCommon;
using RadarTarget = ARadarHudElement::Target;
using Types = AConstantTypes;

const TCString AMiniRgrAttackState::ms_coMusterRigLocator("Point11");
const float AMiniRgrAttackState::m_scfMaxRescueDist = 20.0f;
const float AMiniRgrAttackState::ms_cfMusterForwardDist = 8.0f;
const int AMiniRgrAttackState::sm_ciRadarMusterPriority = 100;
const int AMiniRgrAttackState::sm_ciRadarDepotPriority = 90;
const int AMiniRgrAttackState::sm_ciRadarTargetPriority = 99;
const int AMiniRgrAttackState::sm_ciRadarUnitPriority = 50;

namespace
{

constexpr auto HURT_BY_BULLET = static_cast<AUnit::UnitHurtType>(3);
constexpr auto MUSTER_PRIORITY = static_cast<AUnitDinosaur::EMUSTERPRIORITY>(2);

constexpr int SOUND_PULSE = 0x2C6;
constexpr int TEXT_NO_MONEY = 0x1458;

AUnitDinosaur* GetLivingDinosaur(AUnit* unit)
{
	return unit->IsDinosaur() && !unit->IsUnitDead() ? static_cast<AUnitDinosaur*>(unit) : nullptr;
}

template <class Function> void ForEachUnitOfList(AUnitManager::UnitSortingListType type, const Function& function)
{
	Toshi::TNodeList<AUnitProxyNode>& nodes = AUnitManager::GetUnitManager()->GetTypeLookupList(type);
	for (AUnitProxyNode* node = nodes.Begin(); node != nodes.End(); node = node->Next())
		if (AUnit* unit = node->m_pUnit ? node->m_pUnit->GetUnit() : nullptr)
			function(unit);
}

template <class Function> void ForEachUnit(const Function& function)
{
	Toshi::TNodeList<AUnit>& units = AUnitManager::GetUnitManager()->GetUnitList();
	for (AUnit* unit = units.Begin(); unit != units.End(); unit = unit->Next())
		function(unit);
}

} // namespace

// Which units

bool AMiniRgrAttackState::IsPossibleTarget(AUnit* unit, Mode mode) const
{
	if (!unit || unit->IsDying())
		return false;
	const auto isMode = [mode](Mode other) { return mode == other || mode == MODE_COUNT; };
	const auto isWanted = [](AUnitDinosaur& dinosaur, unsigned int flags)
	{ return (flags & (dinosaur.IsCarnivore() ? TARGET_CARNIVORES : TARGET_HERBIVORES)) != 0; };
	const auto isWorking = [unit](const Toshi::TClass* buildingClass)
	{
		return unit->IsExactly(*buildingClass) &&
		       static_cast<AUnitBuilding*>(unit)->GetCommonBuildingComponent()->GetHealth() > 0;
	};

	if (AUnitDinosaur* dinosaur = GetLivingDinosaur(unit))
	{
		if (isMode(MODE_HEAL) || isMode(MODE_MUSTER))
			return true;
		if (isMode(MODE_SEDATE) && isWanted(*dinosaur, m_uiSedateFlags))
			return true;
		if (isMode(MODE_RETIRE) && isWanted(*dinosaur, m_uiRetireFlags) && !unit->GetCurrentlyInsideBuilding())
			return true;
		if (isMode(MODE_VACCINATE) && unit->IsSick())
			return true;
	}
	if (isMode(MODE_RETIRE))
	{
		if ((m_uiRetireFlags & TARGET_AVOID_BEACONS) != 0 && isWorking(m_pAvoidBeaconClass))
			return true;
		if ((m_uiRetireFlags & TARGET_POWER_BOXES) != 0 && isWorking(m_pPowerBoxClass))
			return true;
	}
	if (isMode(MODE_RESCUE) && unit->IsVisitor())
	{
		auto* visitor = static_cast<AVisitorInterface*>(static_cast<AVisibleUnit*>(unit));
		return visitor->CanBeRescued() && (IsScenario() || visitor->IsOffRoad());
	}
	return false;
}

bool AMiniRgrAttackState::IsValidTarget(AUnit* unit) const
{
	return IsPossibleTarget(unit, m_eMode);
}

bool AMiniRgrAttackState::CanShootUnit(AUnit* unit) const
{
	if (IsValidTarget(unit))
		return true;
	if (m_eMode != MODE_RETIRE || (m_uiRetireFlags & TARGET_HERBIVORES_TOO) == 0)
		return false;
	const AUnitDinosaur* dinosaur = GetLivingDinosaur(unit);
	return dinosaur && !dinosaur->IsCarnivore();
}

bool AMiniRgrAttackState::ShowShootAimHud(AUnit* unit)
{
	return unit->IsDinosaur() ||
	       ((m_uiRetireFlags & TARGET_AVOID_BEACONS) != 0 && unit->IsExactly(*m_pAvoidBeaconClass)) ||
	       ((m_uiRetireFlags & TARGET_POWER_BOXES) != 0 && unit->IsExactly(*m_pPowerBoxClass));
}

void AMiniRgrAttackState::Imp_UpdateTargets()
{
	AMiniGameState::Imp_UpdateTargets();
	const auto add = [this](AUnit* unit)
	{
		if (IsValidTarget(unit))
			AddTarget(jpog::GetUnitProxy(*unit));
	};
	switch (m_eMode)
	{
	case MODE_SEDATE:
	case MODE_VACCINATE:
	case MODE_HEAL:
	case MODE_MUSTER:
		ForEachUnitOfList(AUnitManager::LIST_DINOSAURS, add);
		break;
	case MODE_RETIRE: // also buildings
		ForEachUnit(add);
		break;
	case MODE_RESCUE:
		ForEachUnitOfList(AUnitManager::LIST_VISITORS, add);
		break;
	default:
		break;
	}
}

int AMiniRgrAttackState::NumPossibleTargets() const
{
	int count = 0;
	const auto countIt = [this, &count](AUnit* unit) { count += IsValidTarget(unit) ? 1 : 0; };
	switch (m_eMode)
	{
	case MODE_SEDATE:
	case MODE_VACCINATE:
	case MODE_HEAL:
		ForEachUnitOfList(AUnitManager::LIST_DINOSAURS, countIt);
		break;
	case MODE_RETIRE:
		ForEachUnit(countIt);
		break;
	case MODE_RESCUE:
		ForEachUnitOfList(AUnitManager::LIST_VISITORS, countIt);
		break;
	default: // also for MODE_MUSTER
		break;
	}
	return count;
}

void AMiniRgrAttackState::GetTargetPos(TVector3& position)
{
	position = m_oTargetPosition;
}

AUnit* AMiniRgrAttackState::GetUtilModeTarget()
{
	constexpr unsigned int MAX_UNITS = 500;
	TVector3 position;
	GetTargetPos(position);
	unsigned int count = 0;
	const AProxUnit* units = AUnitManager::GetUnitManager()->VicinityHashCompare(position, m_fTargetRadius, count,
	                                                                             false, MAX_UNITS, false, nullptr);
	AUnit* nearest = nullptr;
	float distance = TMath::MAXFLOAT;
	for (unsigned int i = 0; i < count; ++i)
	{
		AUnit* unit = units[i].m_pUnit;
		if (units[i].m_fReach >= distance || !unit || unit->IsUnitDead() || !unit->IsVisitor())
			continue;
		nearest = unit;
		distance = units[i].m_fReach;
	}
	return nearest;
}

// The radar

void AMiniRgrAttackState::UpdateRadar()
{
	static const TGUIColour WHITE(1.0f, 1.0f, 1.0f, 1.0f);
	AMiniGameState::UpdateRadar();
	ForEachUnit(
	    [this](AUnit* unit)
	    {
		    if (IsPossibleTarget(unit, MODE_COUNT))
			    AddUnitToRadar(unit);
	    });
	if (const auto* depot = static_cast<const AUnitBuilding*>(GetCopter()->GetDepot()))
	{
		TVector3 position;
		TVector3 forward;
		depot->GetHelipadPosition(position, forward, 0);
		if (RadarTarget* target = GetRadarHud()->AddTarget(m_iDepotRadarID, position, RadarTarget::SYMBOL_HOME, WHITE))
			target->m_iOrder = sm_ciRadarDepotPriority;
	}
	if (m_bHasMusterPlace)
		if (RadarTarget* target =
		        GetRadarHud()->AddTarget(m_iMusterRadarID, m_oMusterPlace, RadarTarget::SYMBOL_MUSTER, WHITE))
			target->m_iOrder = sm_ciRadarMusterPriority;
}

RadarTarget* AMiniRgrAttackState::AddUnitToRadar(AUnit* unit)
{
	static const TGUIColour HERBIVORE(0.533f, 0.949f, 0.388f, 1.0f);
	static const TGUIColour CARNIVORE(0.816f, 0.349f, 0.286f, 1.0f);
	static const TGUIColour VISITOR(0.537f, 0.667f, 0.957f, 1.0f);
	static const TGUIColour BUILDING(0.345f, 0.945f, 0.91f, 1.0f);
	RadarTarget::Symbol symbol = RadarTarget::SYMBOL_CIRCLE_BIG;
	const TGUIColour* colour = &VISITOR;
	if (unit->IsVisitor())
	{
	}
	else if (unit->IsDinosaur())
	{
		colour = static_cast<AUnitDinosaur*>(unit)->IsCarnivore() ? &CARNIVORE : &HERBIVORE;
	}
	else if (unit->IsBuilding() && (m_uiRetireFlags & (TARGET_AVOID_BEACONS | TARGET_POWER_BOXES)) != 0)
	{
		symbol = RadarTarget::SYMBOL_SQUARE_BIG;
		colour = &BUILDING;
	}
	else
	{
		return nullptr;
	}

	const bool isTarget = IsValidTarget(unit);
	RadarTarget* target =
	    GetRadarHud()->AddTarget(static_cast<int>(unit->GetUID()), unit->GetSteer().GetPosition(), symbol, *colour);
	if (!target)
		return nullptr;
	if (isTarget)
		target->SetFlags(RadarTarget::FLAG_BLINKING);
	else
		target->ClearFlags(RadarTarget::FLAG_BLINKING);
	target->m_iOrder = isTarget ? sm_ciRadarTargetPriority : sm_ciRadarUnitPriority;
	return target;
}

void AMiniRgrAttackState::UpdateMusterTarget(AUnit* unit)
{
	if (!unit || !unit->IsDinosaur())
		return;
	const TVector3* place = m_oMusterPlaces.Find(static_cast<AUnitDinosaur*>(unit)->GetDinoInfo()->GetTypeName());
	m_bHasMusterPlace = place != nullptr;
	if (place)
		m_oMusterPlace = *place;
}

// Shooting. The bullets of the weapon are those that the helicopter carries.

void AMiniRgrAttackState::SetWeapon(AShootingUnitComponent::Weapon weapon)
{
	AMiniGameState::SetWeapon(weapon);
	const Copter::ItemType item = GetItemType(m_eMode);
	int count = -1;
	if (item != Copter::ITEM_NONE)
	{
		count = GetCopter()->GetItemCount(item);
		if (count > 0 && IsBulletLoaded())
			--count;
	}
	SetExtraBulletsLeft(count);
	UpdateContextButtons();
}

bool AMiniRgrAttackState::ShootWeapon()
{
	const bool isShot = AMiniGameState::ShootWeapon();
	const Copter::ItemType item = GetItemType(m_eMode);
	if (item != Copter::ITEM_NONE && GetCopter()->GetItemCount(item) == 0)
		ShowOutOfItemMsg(item);
	return isShot;
}

void AMiniRgrAttackState::LoadNextRound()
{
	AMiniGameState::LoadNextRound();
	const Copter::ItemType item = GetItemType(m_eMode);
	if (item != Copter::ITEM_NONE && GetExtraBulletsLeft() != -1)
		GetCopter()->SetItemCount(item, GetExtraBulletsLeft() + (IsBulletLoaded() ? 1 : 0));
}

void AMiniRgrAttackState::ReloadWeapon()
{
	AMiniGameState::ReloadWeapon();
	const Copter::ItemType item = GetItemType(m_eMode);
	if (item != Copter::ITEM_NONE && GetExtraBulletsLeft() != -1)
		GetCopter()->SetItemCount(item, GetExtraBulletsLeft() + (IsBulletLoaded() ? 1 : 0));
}

bool AMiniRgrAttackState::ShotTarget(AUnit* unit, const TVector3& position, UnitShotPosition part)
{
	constexpr float BUILDING_DAMAGE = 34.0f;
	constexpr float BODY_DAMAGE = 200.0f;
	constexpr float ZOOMED_BODY_DAMAGE = 300.0f;
	constexpr float KILL = -1.0f;
	if (unit->IsBuilding() && m_eMode == MODE_RETIRE)
	{
		if (!IsValidTarget(unit))
			return false;
		unit->HurtUnit(BUILDING_DAMAGE, HURT_BY_BULLET, GetOwner());
		return true;
	}
	if (!unit->IsDinosaur())
		return false;

	auto& dinosaur = static_cast<AUnitDinosaur&>(*unit);
	switch (m_eMode)
	{
	case MODE_RETIRE:
	{
		float damage = 0.0f;
		if (part == SHOT_HEAD)
			damage = KILL;
		else if (part == SHOT_BODY)
			damage = IsScopeZoomedIn() ? ZOOMED_BODY_DAMAGE : BODY_DAMAGE;
		else if (part == SHOT_OTHER)
			damage = BODY_DAMAGE;
		if (damage != 0.0f)
			CreateBloodParticles(position, TVector3::VEC_NEGY);
		unit->HurtUnit(damage, HURT_BY_BULLET, GetOwner());
		return true;
	}
	case MODE_SEDATE:
		if (!dinosaur.IsComatose())
		{
			dinosaur.DecreaseRampageTime(AConstants::GetFloatConstant(Types::RangerDecreaseRampageTime));
			dinosaur.SubdueDino(AConstants::GetFloatConstant(Types::RangerSubdueDinoTime));
		}
		return true;
	case MODE_HEAL:
	{
		const bool isBetter = AParkManager::GetParkManager()->GetRangerControllerList()->HaveUpgrade(
		    ARangerControllerList::UPGRADE_HEALING_COMPOUND);
		if (dinosaur.IsComatose())
			dinosaur.ClearComatose();
		dinosaur.HealDino(AConstants::GetFloatConstant(isBetter ? Types::RangerSuperHealingCompoundRate
		                                                        : Types::RangerHealingCompoundRate));
		return true;
	}
	case MODE_VACCINATE:
	{
		const auto disease = static_cast<DISEASE_TYPES>(dinosaur.GetDisease());
		const ADiseaseManager& diseases = *AUnitManager::GetUnitManager()->GetDiseaseManager();
		const int cost = static_cast<int>(diseases.GetVaccineCost(disease));
		if (!unit->IsSick() || !diseases.IsVaccineFound(disease))
			return true;
		if (AParkManager::GetPlayerInfo()->HaveCost(cost, APlayerInfo::MONEY_DINOSAURS))
		{
			GetCopter()->ShowPlayerCost(-cost);
			dinosaur.Vaccinate(disease);
		}
		else
		{
			Refuse(TEXT_NO_MONEY);
		}
		return true;
	}
	default:
		return false;
	}
}

void AMiniRgrAttackState::CreateBloodParticles(const TVector3& position, const TVector3& direction)
{
	if (!m_pBlood) // the original doesn't check it
		return;
	ASplashParticles* blood = jpog::CreateSplash(position, direction, *m_pBlood, 1.0f);
	if (!blood)
		return;
	blood->SetMaterial(AParticleSystem::MATERIAL_SMOKE);
	blood->SetSetting(*m_pBlood);
}

// Drives dinosaurs away: more forwards the further they are in the middle.
void AMiniRgrAttackState::DoAvoidancePulse(float angle, float range)
{
	constexpr float NEAR_RANGE_SQUARED = 49.0f; // where the direction doesn't matter
	constexpr float SPREAD = 10.0f;             // degrees
	Copter& copter = *GetCopter();
	ALocator& locator = *copter.GetAnimatableObject()->GetLocatorSet()->GetLocator(ms_coMusterRigLocator);
	TVector3 origin;
	TVector3 forward;
	locator.GetTranslate(origin);
	locator.GetForwardX(forward);
	if (AMusterPulseParticles* pulse = jpog::GetParticleSystem()->CreateMusterPulseParticles())
	{
		pulse->Pulse(origin, forward, range);
		ASoundManager::GetInstance()->PlaySound3D(SOUND_PULSE, origin, 0, 1.0f);
	}

	const float edge = static_cast<float>(std::cos(static_cast<double>(angle / 2.0f)));
	const float rangeSquared = range * range;
	const TVector2 ahead(forward.x, forward.z);
	// Quirk `rangers-avoid-sides`: the two sides were to be 10 degrees to the left and to the right, but the original
	// turns the first of them twice. So both are ahead.
	const float spread = static_cast<float>(static_cast<double>(SPREAD) * TMath::PI / 180.0);
	TVector3 side = forward;
	side.RotateY(-spread);
	side.RotateY(spread);

	Toshi::TArray<ProxUnit>& units = GetProxList();
	for (int i = 0; i < units.GetNumElements(); ++i)
	{
		AUnit* unit = units[i].m_pUnit ? units[i].m_pUnit->GetUnit() : nullptr;
		if (!unit || !unit->IsA(AUnitDinosaur::m_sClass))
			continue;
		TVector3 offset = unit->GetSteer().GetPosition();
		offset.Subtract(origin);
		const TVector2 planar(offset.x, offset.z);
		const float distanceSquared = planar.MagnitudeSq();
		if (rangeSquared < distanceSquared)
			continue;
		// Quirk `rangers-avoid-angle`: `along` is a length, not the cosine that `edge` is.
		float along = TVector2::DotProduct(ahead, planar);
		float turn = static_cast<float>(
		    std::atan2(static_cast<double>(TVector2::CrossProduct(planar, ahead)), static_cast<double>(along)));
		if (edge > along && distanceSquared < NEAR_RANGE_SQUARED)
		{
			along = 1.0f;
			turn = 0.0f;
		}
		if (along <= edge)
			continue;
		const float share = static_cast<float>((static_cast<double>(angle) - std::fabs(turn)) / angle);
		const float weight = share * share;
		const TVector3 direction = forward * weight + (turn > 0.0f ? side : forward) * (1.0f - weight);
		static_cast<AUnitDinosaur*>(unit)->MusterUnit(direction, copter, MUSTER_PRIORITY);
	}
}

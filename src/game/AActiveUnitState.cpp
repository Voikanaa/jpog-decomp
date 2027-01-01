// The functions that the state machines call for food, dead units, other units' machines, messages and rampages.

#include "game/AActionValues.h"
#include "game/AActiveUnit.h"
#include "game/AAnimatableObject.h"
#include "game/AConstants.h"
#include "game/ACreatureSteer.h"
#include "game/ADirectivesList.h"
#include "game/ADrive.h"
#include "game/AParkManager.h"
#include "game/ARandomAnimations.h"
#include "game/ASteer.h"
#include "game/ASteerManager.h"
#include "game/AUnitBehaviour.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitIcons.h"
#include "game/AUnitManager.h"
#include "game/AUnitTerritory.h"
#include "game/AUnitTraits.h"
#include "game/ParkState.h"
#include "game/UnitLink.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/kernel/strings/TWString.h"
#include "toshi/terrain/THeightField.h"

using Toshi::TMath;
using Toshi::TRandom;
using Toshi::TVector2;
using Toshi::TVector3;
using Toshi::TWString;

namespace
{

constexpr unsigned char DRIVE_DEAD = 2;
constexpr unsigned int DIRECTIVE_STOP = 0xC;
constexpr unsigned int BEHAVIOUR_COMMAND = 0x13;
constexpr int EVENT_RAMPAGE = 5;
constexpr float SMALL_SIZE = 5.0f;
constexpr float LARGE_SIZE = 12.0f;
constexpr float SECONDS_PER_MINUTE = 60.0f;

bool IsOnPassableGround(ASteer& steer)
{
	const TVector3 position = steer.GetPosition();
	TVector2 point(position.x, position.z);
	return ASteerManager::GetSteerManager()->IsPassable(point, static_cast<ACreatureSteer&>(steer).GetLevel());
}

float GetRandomVar(float lowest)
{
	return jpog::GetGameRandom().GetFloat() * 0.2f + lowest;
}

} // namespace

const char* AActiveUnit::m_szHerbFoodTypes[3] = {"grass", "tree", "bale"};

AParam AActiveUnit::StartDecay(const AParams&)
{
	const float random = jpog::GetGameRandom().GetFloat() * 20.0f;
	float time = GetTrait(TRAIT_DECAY_TIME) * SECONDS_PER_MINUTE + random;
	if (time == 0.0f)
		time = 1.0f;
	if (IsDinosaur())
	{
		GetAnimatableObject()->SetMaterialBlend(1, 0, -1, -1);
		GetAnimatableObject()->SetMaterialBlendAlpha(0x80, 0x80, 0, 0);
	}
	AParams& passed = m_pBehaviour->GetPassedParams();
	passed.SetNumParams(3);
	passed.SetParam(0, 1.0f / time);
	passed.SetParam(1, 1.0f);
	passed.SetParam(2, 1);
	if (m_pSteer->IsA(ACreatureSteer::m_sClass))
		static_cast<ACreatureSteer*>(m_pSteer)->SetSteerProcessing(false);
	SetFlags(STATE_DECAYING, true);
	return true;
}

AParam AActiveUnit::UpdateDecay(const AParams&)
{
	if (!HasFlags(STATE_DECAYING | STATE_DECAYED))
		return true;
	float speed = m_pBehaviour->GetPassedParams().GetParam(0).GetFloat();
	// Quicker where it is in the way.
	const TVector3 position = m_pSteer->GetPosition();
	const float radius = m_pSteer->GetCollisionRadius();
	if (IsRoad(position, radius + radius) ||
	    (m_pSteer->IsA(ACreatureSteer::m_sClass) && !IsOnPassableGround(*m_pSteer)))
		speed = speed + speed;
	if (jpog::IsMissionAction(-1))
		speed = speed * 4.0f;
	return UpdateDecay(speed * m_fDeltaTime);
}

AParam AActiveUnit::IsTargetEdible(const AParams&)
{
	const AUnit* target = GetTargetedUnit();
	if (!target)
		return false;
	return target->IsActiveUnit() ? static_cast<const AActiveUnit*>(target)->IsEdible() : target->IsUnitDead();
}

AParam AActiveUnit::CarnEatTarget(const AParams& params)
{
	AUnit* target = GetTargetedUnit();
	if (!target)
		return false;
	const float foodValue = target->GetTrait(TRAIT_FOOD_VALUE);
	float required = GetTrait(TRAIT_FOOD_REQUIRED);
	if (required == 0.0f)
		required = 1.0f;
	float& energy = m_afVars[VAR_FOOD_ENERGY];
	if (params.GetParam(0).GetBool()) // all of it at once
	{
		energy = TMath::IncrMaxf(energy, foodValue / required, 1.0f);
		return true;
	}
	const float amount = AConstants::GetFloatConstant(AConstantTypes::DinoEatRate) * m_fDeltaTime;
	energy = TMath::IncrMaxf(energy, amount / required, 1.0f);
	if (foodValue > 0.0f && target->IsActiveUnit())
		return static_cast<AActiveUnit*>(target)->UpdateDecay(amount / foodValue);
	return true;
}

AParam AActiveUnit::HerbEatTarget(const AParams& params)
{
	float required = GetTrait(TRAIT_FOOD_REQUIRED);
	int food = -1;
	for (int i = 0; i < 3 && food < 0; ++i)
	{
		if (params.GetParam(0).GetString().CompareNoCase(m_szHerbFoodTypes[i], -1) == 0)
			food = i;
	}
	float foodValue;
	if (food == 0)
	{
		foodValue = AConstants::GetFloatConstant(AConstantTypes::DinoGrassFoodVal);
	}
	else if (food == 1)
	{
		const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
		const TVector3 position = m_pSteer->GetPosition();
		int x = static_cast<int>(position.x);
		int z = static_cast<int>(position.z);
		TMath::Clip(x, 0, static_cast<int>(terrain.GetHeightField()->GetFieldSizeX()));
		TMath::Clip(z, 0, static_cast<int>(terrain.GetHeightField()->GetFieldSizeZ()));
		foodValue = AConstants::GetFloatConstant(terrain.GetUIFlags(x, z) == ASimJPTerrain::s_uiPaleoTree
		                                             ? AConstantTypes::DinoPaleoFloraVal
		                                             : AConstantTypes::DinoModernFloraVal);
	}
	else if (food == 2)
	{
		const AUnit* target = GetTargetedUnit();
		if (!target)
			return false;
		foodValue = target->GetTrait(TRAIT_FOOD_VALUE);
	}
	else
	{
		return false;
	}
	if (required == 0.0f)
		required = 1.0f;
	m_afVars[VAR_FOOD_ENERGY] = TMath::IncrMaxf(m_afVars[VAR_FOOD_ENERGY], foodValue * m_fDeltaTime / required, 1.0f);
	return true;
}

AParam AActiveUnit::UpdateSleep(const AParams&)
{
	const float speed = 1.0f / AConstants::GetFloatConstant(AConstantTypes::DinoSleepDuration);
	m_afVars[VAR_SLEEPYNESS] = TMath::DecrMinf(m_afVars[VAR_SLEEPYNESS], speed * m_fDeltaTime, 0.0f);
	return true;
}

AParam AActiveUnit::SetTargetToSlave(const AParams&)
{
	AParams noParams;
	AUnit* target = GetTargetedUnit();
	if (!target || !target->IsA(AVisibleUnit::m_sClass))
		return true;
	AAnimatableObject& object = *static_cast<AVisibleUnit*>(target)->GetAnimatableObject();
	object.SeekEnd();
	if (target->IsActiveUnit())
	{
		AActiveUnit& unit = static_cast<AActiveUnit&>(*target);
		unit.ReleaseTarget(noParams);
		unit.m_pBehaviour->ClearLookFSM();
		unit.SetFlags(STATE_MACHINE_LOCKED, false);
		unit.m_pBehaviour->ForceBehaviour(BEHAVIOUR_COMMAND);
		unit.DeleteAllCommands(noParams);
		unit.m_oCommands.NewDirective(DIRECTIVE_STOP);
		unit.SetCommandMode();
	}
	object.StopAllUserAnimations(false);
	object.SetAutoMovementBlending(false);
	target->GetSteer().Command_StandStill();
	return true;
}

AParam AActiveUnit::SetTargetFSM(const AParams& params)
{
	AUnit* target = GetTargetedUnit();
	if (!target || !target->IsA(m_sClass))
		return false;
	AUnitBehaviour* behaviour = static_cast<AActiveUnit*>(target)->m_pBehaviour;
	if (behaviour)
		behaviour->RunMachine(static_cast<const AFSM*>(params.GetParam(0).GetVoidPtr()));
	return true;
}

AParam AActiveUnit::IsTargetFSMRunning(const AParams& params)
{
	AUnit* target = GetTargetedUnit();
	if (!target || !target->IsA(m_sClass))
		return false;
	AUnitBehaviour* behaviour = static_cast<AActiveUnit*>(target)->m_pBehaviour;
	return behaviour && behaviour->GetRunningMachine() == params.GetParam(0).GetVoidPtr();
}

AParam AActiveUnit::SetNumPassedParam(const AParams& params)
{
	if (!m_pBehaviour)
		return false;
	m_pBehaviour->GetPassedParams().SetNumParams(params.GetParam(0).GetInt32());
	return true;
}

AParam AActiveUnit::SetNumPassedParamTarget(const AParams& params)
{
	AUnit* target = GetTargetedUnit();
	return target && target->IsActiveUnit() ? static_cast<AActiveUnit*>(target)->SetNumPassedParam(params)
	                                        : AParam(false);
}

AParam AActiveUnit::GetNumPassedParamTarget(const AParams&)
{
	AUnit* target = GetTargetedUnit();
	AUnitBehaviour* behaviour =
	    target && target->IsActiveUnit() ? static_cast<AActiveUnit*>(target)->m_pBehaviour : nullptr;
	return behaviour ? behaviour->GetPassedParams().NumParams() : 0;
}

AParam AActiveUnit::SetPassedParam(const AParams& params)
{
	if (!m_pBehaviour)
		return false;
	m_pBehaviour->GetPassedParams().SetParam(params.GetParam(0).GetInt32(), params.GetParam(1));
	return true;
}

AParam AActiveUnit::GetPassedParam(const AParams& params)
{
	const int index = params.GetParam(0).GetInt32();
	if (!m_pBehaviour || index >= m_pBehaviour->GetPassedParams().NumParams())
		return false;
	return m_pBehaviour->GetPassedParams().GetParam(index);
}

AParam AActiveUnit::GetPassedParamTarget(const AParams& params)
{
	AUnit* target = GetTargetedUnit();
	return target && target->IsActiveUnit() ? static_cast<AActiveUnit*>(target)->GetPassedParam(params) : AParam(false);
}

AParam AActiveUnit::SetPassedParamTarget(const AParams& params)
{
	AUnit* target = GetTargetedUnit();
	return target && target->IsActiveUnit() ? static_cast<AActiveUnit*>(target)->SetPassedParam(params) : AParam(false);
}

// 1 when the unit stands behind the target, 3 before it, 4 and 2 beside it.
AParam AActiveUnit::SetPassedParamTargetKnockDir(const AParams& params)
{
	AUnit* target = GetTargetedUnit();
	if (!target)
		return false;
	TVector3 direction = m_pSteer->GetPosition() - target->GetSteer().GetPosition();
	direction.y = 0.0f;
	direction.Normalise();
	TVector3 cross;
	cross.CrossProduct(target->GetSteer().GetFacingDir(), direction);
	const float dot = TVector3::DotProduct(target->GetSteer().GetFacingDir(), direction);
	int knockDirection = cross.y < 0.0f ? 4 : 2;
	if (dot < -0.9f)
		knockDirection = 1;
	else if (dot > 0.9f)
		knockDirection = 3;
	AParams arguments(2);
	arguments.SetParam(0, params.GetParam(0));
	arguments.SetParam(1, knockDirection);
	SetPassedParamTarget(arguments);
	return true;
}

AParam AActiveUnit::SetRand(const AParams& params)
{
	m_iRandom = jpog::GetGameRandom().GetInt(params.GetParam(0).GetInt32(), params.GetParam(1).GetInt32());
	return AParam();
}

AParam AActiveUnit::IsTargetSmall(const AParams&)
{
	const AUnit* target = GetTargetedUnit();
	return target && target->GetTrait(TRAIT_SIZE) <= SMALL_SIZE;
}

AParam AActiveUnit::IAmLarge(const AParams&)
{
	return GetTrait(TRAIT_SIZE) >= LARGE_SIZE;
}

AParam AActiveUnit::IAmSmall(const AParams&)
{
	return GetTrait(TRAIT_SIZE) <= SMALL_SIZE;
}

AParam AActiveUnit::SetCommandDrive(const AParams&)
{
	SetCommandMode();
	if (m_pDriveManager)
		m_pDriveManager->ForceRefresh();
	DeleteAll(m_oCommands, AParams());
	m_oCommands.NewDirective(DIRECTIVE_STOP);
	m_pBehaviour->ForceBehaviour(BEHAVIOUR_COMMAND);
	return true;
}

AParam AActiveUnit::SetDeathDrive(const AParams&)
{
	if (m_pDriveManager)
		m_pDriveManager->SetPrimaryDrive(DRIVE_DEAD);
	m_uiPrimaryDrive = DRIVE_DEAD;
	if (m_pDriveManager)
		m_pDriveManager->ForceRefresh();
	DeleteAll(m_oCommands, AParams());
	m_pBehaviour->ResetBehaviours();
	m_pBehaviour->ForceBehaviour(BEHAVIOUR_COMMAND);
	m_bIsDriveChanging = false;
	return true;
}

AParam AActiveUnit::SendParkEvent(const AParams& params)
{
	return SendParkEventInternal(TWString(params.GetParam(0).GetString()));
}

AParam AActiveUnit::SendParkEventTarget(const AParams& params)
{
	AUnit* target = GetTargetedUnit();
	return target && target->IsActiveUnit() ? static_cast<AActiveUnit*>(target)->SendParkEvent(params) : AParam(false);
}

AParam AActiveUnit::SendEnclosureEvent(const AParams& params)
{
	return SendEnclosureEvent(params.GetParam(0).GetString().GetString(0));
}

AParam AActiveUnit::SetRageIcon(const AParams& params)
{
	const bool isShown = params.GetParam(0).GetBool();
	m_pUnitManager->GetUnitIcons()->UpdateIcon(this, isShown);
	if (isShown)
		SetFlags(STATE_FORCE_STRESS, true);
	else
		SetFlags(STATE_FORCE_STRESS | STATE_RAGE_ICON, false);
	return true;
}

AParam AActiveUnit::SetRampageTime(const AParams& params)
{
	if (!IsDinosaur())
		return false;
	AUnitDinosaur& dinosaur = static_cast<AUnitDinosaur&>(*this);
	if (params.GetParam(1).GetBool())
	{
		if (!HasFlags(STATE_ENRAGED))
			SetFlags(STATE_RAGE_ICON, true);
		const float time =
		    GetTrait(HasFlags(STATE_ENRAGED) ? TRAIT_RAMPAGE_TIME : TRAIT_COMATOSE_TIME) * SECONDS_PER_MINUTE;
		if (HasFlags(STATE_RAMPAGING))
			return false;
		if (HasFlags(STATE_ENRAGED))
		{
			SendEnclosureEvent("stress");
			AParkManager::GetParkManager()->TriggerDinoRampagePopup();
		}
		else
		{
			SendParkEventInternal(EVENT_RAMPAGE);
		}
		SetFlags(STATE_RAMPAGING, true);
		dinosaur.SetMaxRampageTime(time);
		return dinosaur.SetRampageTime(time);
	}

	if (HasFlags(STATE_RAMPAGING))
	{
		if (HasFlags(STATE_ENRAGED))
		{
			if (m_uiPrimaryDrive == m_uiCurrentDrive)
				SendParkEventInternal(EVENT_RAMPAGE);
			SetFlags(STATE_RAGE_ICON, true);
		}
		SetFlags(STATE_RAMPAGING, false);
	}
	m_afVars[VAR_FOOD_ENERGY] = GetRandomVar(0.79f);
	m_afVars[VAR_WATER] = GetRandomVar(0.79f);
	m_afVars[VAR_SLEEPYNESS] = GetRandomVar(0.0f);
	m_afVars[VAR_TERRITORY] = GetRandomVar(1.0f);
	m_afVars[VAR_HUNT] = dinosaur.IsCarnivore() ? 2.0f * m_afTraits[TRAIT_PREDATOR_NEED] : 1.0f;
	m_afVars[VAR_STRESS] = 0.0f;
	return dinosaur.SetRampageTime(0.0f);
}

AParam AActiveUnit::SetRampageSleepTimer(const AParams& params)
{
	const float time = GetTrait(TRAIT_COMATOSE_TIME) * SECONDS_PER_MINUTE;
	m_oTimers.SetTimer(params.GetParam(0).GetInt32(), time);
	return true;
}

AParam AActiveUnit::GetRampageTime(const AParams&)
{
	return IsDinosaur() ? static_cast<AUnitDinosaur*>(this)->GetRampageTime() : 0.0f;
}

AParam AActiveUnit::InitStressHealthDecr(const AParams&)
{
	if (!IsDinosaur())
		return false;
	AUnitDinosaur& dinosaur = static_cast<AUnitDinosaur&>(*this);
	const float time = m_afTraits[TRAIT_HEALTH];
	dinosaur.SetMaxRampageTime(time);
	return dinosaur.SetRampageTime(time);
}

AParam AActiveUnit::UpdateRampageHealth(const AParams& params)
{
	if (!IsDinosaur())
		return true;
	AUnitDinosaur& dinosaur = static_cast<AUnitDinosaur&>(*this);
	float change;
	if (params.GetParam(0).GetBool())
	{
		change = -(AConstants::GetFloatConstant(AConstantTypes::DinoComatoseHealthLeach) * m_fDeltaTime);
	}
	else
	{
		const float loss =
		    AConstants::GetFloatConstant(AConstantTypes::RampagingDinoComatoseHealthLeach) * m_fDeltaTime;
		const float timeLeft = dinosaur.GetRampageTime();
		if (timeLeft > 0.0f)
		{
			change = loss >= timeLeft ? -timeLeft : -loss;
			dinosaur.SetRampageTime(loss >= timeLeft ? 0.0f : timeLeft + -loss);
		}
		else
		{
			change = dinosaur.GetStuckFlag() ? -loss : -0.0f;
		}
	}
	const float health = change + m_afVars[VAR_HEALTH];
	m_afVars[VAR_HEALTH] = health >= 0.0f ? health : 0.0f;
	return health >= 0.0f;
}

AParam AActiveUnit::SendComataseEvent(const AParams&)
{
	SendParkEventInternal(EVENT_RAMPAGE);
	return true;
}

AParam AActiveUnit::SetDefenseRoar(const AParams& params)
{
	return SetDefenseRoar(params.GetParam(0).GetBool());
}

AParam AActiveUnit::SetDefenseRoarTarget(const AParams& params)
{
	AUnit* unit = GetTargetedUnit();
	if (!unit || !unit->IsDinosaur())
		return false;
	AActiveUnit& target = static_cast<AActiveUnit&>(*unit);
	target.m_pDefenseTarget = m_pProxy;
	return target.SetDefenseRoar(params);
}

AParam AActiveUnit::GetDefenseTarget(const AParams&)
{
	if (!GetUnitFromProxy(m_pDefenseTarget))
		return false;
	m_pTarget = m_pDefenseTarget;
	return true;
}

AParam AActiveUnit::SendEnclosureEvent(const char* event)
{
	if (!IsDinosaur())
		return false;
	const int action = AActionValues::GetID(event);
	if (action < 0)
		return false;
	AUnitManager::GetUnitManager()->ThrowActionEvent(static_cast<AActionValues::AActionTypes>(action), this,
	                                                 GetTargetedUnit());
	return true;
}

// Simple questions and commands. The first ones are only for dinosaurs, which override them.

AParam AActiveUnit::CanAmbush(const AParams&)
{
	return false;
}

AParam AActiveUnit::CanPerformFatality(const AParams&)
{
	return false;
}

AParam AActiveUnit::CanRamTarget(const AParams&)
{
	return false;
}

AParam AActiveUnit::HasBumbleFoot(const AParams&)
{
	return false;
}

AParam AActiveUnit::HasTickInfestation(const AParams&)
{
	return false;
}

AParam AActiveUnit::SetFatalityAnims(const AParams&)
{
	return false;
}

AParam AActiveUnit::AddKillExperience(const AParams&)
{
	return true;
}

AParam AActiveUnit::CanSneeze(const AParams&)
{
	return true;
}

AParam AActiveUnit::PlayHungryAnim(const AParams&)
{
	return AParam();
}

AParam AActiveUnit::PlayPreHuntAnim(const AParams&)
{
	return AParam();
}

AParam AActiveUnit::PlayRandomIdleAnim(const AParams&)
{
	return AParam();
}

AParam AActiveUnit::SetMusterSteering(const AParams&)
{
	return 0;
}

AParam AActiveUnit::Assert(const AParams&)
{
	return true;
}

AParam AActiveUnit::SetIconType(const AParams&)
{
	return true;
}

AParam AActiveUnit::StopDecay(const AParams&)
{
	return true;
}

AParam AActiveUnit::IsCommandListEmpty(const AParams& params)
{
	return IsListEmpty(m_oCommands, params);
}

AParam AActiveUnit::DeleteCurrentCommand(const AParams& params)
{
	return DeleteCurrent(m_oCommands, params);
}

AParam AActiveUnit::DeleteAllCommands(const AParams& params)
{
	if (m_pDriveManager)
		m_pDriveManager->ForceRefresh();
	return DeleteAll(m_oCommands, params);
}

AParam AActiveUnit::GetRand(const AParams&)
{
	return m_iRandom;
}

AParam AActiveUnit::DestroyMyself(const AParams&)
{
	return DestroyUnit(this);
}

AParam AActiveUnit::ClearMusterTarget(const AParams&)
{
	m_pMusterTarget = nullptr;
	return true;
}

AParam AActiveUnit::HasMusterTarget(const AParams&)
{
	return HasMusterTarget();
}

AParam AActiveUnit::IsDead(const AParams&)
{
	return IsUnitDead();
}

AParam AActiveUnit::IsMusterAngryAttack(const AParams&)
{
	return HasFlags(STATE_MUSTER_ANGRY_ATTACK);
}

AParam AActiveUnit::IsMusterAngry(const AParams&)
{
	return HasFlags(STATE_MUSTER_ANGRY);
}

AParam AActiveUnit::HasTarget(const AParams&)
{
	return HasTarget();
}

AParam AActiveUnit::LookEnd(const AParams&)
{
	if (GetAnimatableObject())
		GetAnimatableObject()->SeekEnd();
	return true;
}

AParam AActiveUnit::IsRandomLookTimerUp(const AParams&)
{
	return m_oLookTimer.IsTimerUp();
}

AParam AActiveUnit::AcquireClosestLookTarget(const AParams&)
{
	return AcquireTarget(AnyAliveUnitCompare, m_pLookTarget);
}

AParam AActiveUnit::AcquireClosestUnit(const AParams&)
{
	return AcquireTarget(AnyUnitCompare, m_pTarget);
}

AParam AActiveUnit::IsAutoMovementBlendOn(const AParams&)
{
	return GetAnimatableObject()->IsAutoMovementBlendOn();
}

AParam AActiveUnit::StopAllRandomAnimations(const AParams&)
{
	GetAnimatableObject()->GetRandAnimController().Clear();
	return true;
}

AParam AActiveUnit::IsTerritorial(const AParams&)
{
	return IsTerritorial();
}

AParam AActiveUnit::UpdateTerritoryAesthetics(const AParams&)
{
	m_pTerritory->UpdateTerritory();
	return true;
}

AParam AActiveUnit::IsDefendTerritory(const AParams&)
{
	return IsDefendTerritory();
}

AParam AActiveUnit::IsTerritoryUpdateNeeded(const AParams&)
{
	return IsTerritoryUpdateNeeded();
}

AParam AActiveUnit::IsTargetTerritoryBhvrLocked(const AParams&)
{
	return IsTerritorialLocked(); // its own, unlike the name
}

AParam AActiveUnit::StopAllLoopingSounds(const AParams&)
{
	StopAllLoopSounds();
	return true;
}

AParam AActiveUnit::HasSteerEffect(const AParams&)
{
	return HasSteerEffectInternal();
}

AParam AActiveUnit::IsFenceShot(const AParams&)
{
	return HasFlags(STATE_FENCE_SHOT);
}

AParam AActiveUnit::SeekSetDirection(const AParams&)
{
	return m_pSteer->Command_FaceDirection(m_vTargetPosition);
}

AParam AActiveUnit::SeekSetPosition(const AParams&)
{
	return m_pSteer->Command_SetTargetPoint(m_vTargetPosition, nullptr);
}

AParam AActiveUnit::DisallowRestState(const AParams&)
{
	return HasFlags(STATE_DISALLOW_REST);
}

AParam AActiveUnit::WantDeadCollision(const AParams&)
{
	return (m_uiFlags & FLAG_DEAD_COLLISION) != 0;
}

AParam AActiveUnit::IsDeadPoseLocked(const AParams&)
{
	return HasFlags(STATE_DEAD_POSE);
}

AParam AActiveUnit::LeaveFlock(const AParams&)
{
	LeaveFlock();
	return true;
}

AParam AActiveUnit::DeleteAll(ADirectivesList& list, const AParams&)
{
	while (!list.IsEmpty())
		list.DeleteDirective();
	return AParam();
}

AParam AActiveUnit::IsListEmpty(ADirectivesList& list, const AParams&)
{
	return list.IsEmpty();
}

AParam AActiveUnit::DeleteCurrent(ADirectivesList& list, const AParams&)
{
	list.DeleteDirective();
	return AParam();
}

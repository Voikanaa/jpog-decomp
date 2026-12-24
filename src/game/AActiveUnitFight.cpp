// The functions that the state machines call for fights, vehicles, looking, variables and damage.

#include "game/AActiveUnit.h"
#include "game/AAnimatableObject.h"
#include "game/AAnimatableObjectType.h"
#include "game/ASafariSteer.h"
#include "game/ASteer.h"
#include "game/AUnitBehaviour.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "game/AUnitTraits.h"
#include "game/ParkState.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/kernel/strings/TCString.h"

#include <cmath>

using Toshi::TCString;
using Toshi::TMath;
using Toshi::TRandom;
using Toshi::TVector3;

namespace
{

constexpr float MIN_FATALITY_LEAD = 1.5f;
constexpr float VAR_UPDATE_SCALE = 5.0f;
constexpr float MAX_LOOK_FRAME_TIME = 0.05f; // when the game is slower they don't turn their heads

AAnimatableObject* GetObject(AUnit* unit)
{
	return unit && unit->IsA(AVisibleUnit::m_sClass) ? static_cast<AVisibleUnit*>(unit)->GetAnimatableObject()
	                                                 : nullptr;
}

AActiveUnit* ToActiveUnit(AUnit* unit)
{
	return unit && unit->IsActiveUnit() ? static_cast<AActiveUnit*>(unit) : nullptr;
}

float GetRandomTime(const AParam& shortest, const AParam& longest)
{
	const float range = -shortest.GetFloat() + longest.GetFloat();
	return shortest.GetFloat() + range * jpog::GetGameRandom().GetFloat();
}

} // namespace

AParam AActiveUnit::SetAutoMovementBlendTarget(const AParams& params)
{
	AAnimatableObject* object = GetObject(GetTargetedUnit());
	return object && object->SetAutoMovementBlending(params.GetParam(0).GetBool());
}

AParam AActiveUnit::StopAllUserAnimationsTarget(const AParams&)
{
	AAnimatableObject* object = GetObject(GetTargetedUnit());
	return object && object->StopAllUserAnimations(false);
}

AParam AActiveUnit::CanWinFatality(const AParams& params)
{
	const AUnit* target = GetTargetedUnit();
	if (!target)
		return true;
	if (GetVar(VAR_HEALTH) > target->GetTrait(TRAIT_DAMAGE) * MIN_FATALITY_LEAD)
		return true;
	if (target->GetVar(VAR_HEALTH) > GetTrait(TRAIT_DAMAGE) * MIN_FATALITY_LEAD)
		return false;

	TRandom random;
	const float factor = params.GetParam(0).GetFloat();
	const float ownScore = GetKillExpScore();
	const float ownChance = random.GetFloat2() * factor * ownScore;
	const float targetScore = target->GetKillExpScore();
	const float targetChance = random.GetFloat2() * factor * targetScore;
	if (std::fabs(-targetChance + ownChance) < 0.0001f)
		return random.GetFloat2() >= 0.0f;
	return ownChance >= targetChance;
}

AParam AActiveUnit::SetInterpolation(const AParams& params)
{
	if (params.GetParam(0).GetBool())
	{
		m_iAttachState = ATTACH_TO_POSITION;
		m_pSteer->StartSteeringEffect();
	}
	else
	{
		m_iAttachState = ATTACH_NONE;
		m_pSteer->StopSteeringEffect();
	}
	return true;
}

AParam AActiveUnit::SetInterpolationTarget(const AParams& params)
{
	AActiveUnit* target = ToActiveUnit(GetTargetedUnit());
	return target ? target->SetInterpolation(params) : AParam(false);
}

AParam AActiveUnit::StopVehicleTarget(const AParams& params)
{
	AUnit* target = GetTargetedUnit();
	if (!target || !target->IsVehicle())
		return false;
	ASafariSteer& steer = static_cast<ASafariSteer&>(target->GetSteer());
	if (params.GetParam(0).GetBool())
		steer.StopSteer();
	else
		steer.StartSteer();
	return true;
}

AParam AActiveUnit::SetVehicleInterpolation(const AParams& params)
{
	if (params.GetParam(0).GetBool())
	{
		m_iAttachState = ATTACH_VEHICLE;
		m_vEffectVelocity.y = params.GetParam(1).GetFloat();
		m_pSteer->StartSteeringEffect();
	}
	else
	{
		m_iAttachState = ATTACH_NONE;
		m_pSteer->StopSteeringEffect();
	}
	return true;
}

AParam AActiveUnit::InterpolateVehicleDir(const AParams&)
{
	AUnit* target = GetTargetedUnit();
	if (!target)
		return false;
	const float amount = m_fDeltaTime >= 1.0f ? 0.9999f : m_fDeltaTime;
	TVector3 direction = target->GetSteer().GetPosition() - m_pSteer->GetPosition();
	direction.y = 0.0f;
	if (std::fabs(direction.MagnitudeSq()) < 1e-8f)
		direction = m_pSteer->GetFacingDir();
	else
		direction.Normalise();
	InterpolateDir(direction, target->GetSteer().GetFacingDir(), direction, amount);
	target->GetSteer().SetFacingDir(direction);
	return true;
}

AParam AActiveUnit::StartLook(const AParams& params)
{
	m_pLookTarget = nullptr;
	GetAnimatableObject()->SetSeekSpeed(params.GetParam(1).GetFloat());
	return m_pBehaviour->SetLookFSM(params.GetParam(0).GetString());
}

AParam AActiveUnit::StopLook(const AParams&)
{
	GetAnimatableObject()->SeekEnd();
	m_pBehaviour->ClearLookFSM();
	return true;
}

AParam AActiveUnit::StopLookTarget(const AParams& params)
{
	AActiveUnit* target = ToActiveUnit(GetTargetedUnit());
	return target ? target->StopLook(params) : AParam(false);
}

AParam AActiveUnit::SetLookSpeed(const AParams& params)
{
	return GetAnimatableObject()->SetSeekSpeed(params.GetParam(0).GetFloat());
}

AParam AActiveUnit::SetRandomLookTimer(const AParams& params)
{
	m_oLookTimer.SetTimer(GetRandomTime(params.GetParam(0), params.GetParam(1)));
	return true;
}

AParam AActiveUnit::DestroyActionUnit(const AParams&)
{
	AUnit* unit = GetUnitFromProxy(m_pActionUnit);
	if (unit && TCString("meatpce").CompareNoCase(unit->GetTypeInfo()->GetName(), -1) == 0)
	{
		static_cast<AVisibleUnit*>(unit)->GetAnimatableObject()->DetachFromUnit(nullptr);
		m_pActionUnit = nullptr;
		DestroyUnit(unit);
	}
	return true;
}

AParam AActiveUnit::LookAtTargetPosition(const AParams& params)
{
	AUnit* target = GetTargetedUnit();
	AAnimatableObject* object = GetAnimatableObject();
	if (m_fDeltaTime > MAX_LOOK_FRAME_TIME || !target || !object)
		return false;
	const float speed = params.NumParams() == 2 ? object->GetSeekSpeed() : params.GetParam(0).GetFloat();
	TVector3 position;
	target->GetSteer().GetPosition(position);
	position.y = -target->GetSteer().GetCollisionRadius() + position.y;
	return LookAtPosition(position, false, speed);
}

AParam AActiveUnit::LookAtLookTargetPosition(const AParams& params)
{
	AUnit* target = GetUnitFromProxy(m_pLookTarget);
	AAnimatableObject* object = GetAnimatableObject();
	if (m_fDeltaTime > MAX_LOOK_FRAME_TIME || !target || !object)
		return false;
	const float speed = params.NumParams() == 2 ? object->GetSeekSpeed() : params.GetParam(0).GetFloat();
	TVector3 position;
	target->GetSteer().GetPosition(position);
	position.y = -target->GetSteer().GetCollisionRadius() + position.y;
	return LookAtPosition(position, false, speed);
}

AParam AActiveUnit::LookAtRandomPosition(const AParams& params)
{
	TRandom random;
	if (AAnimatableObject* object = GetAnimatableObject())
	{
		const float horizontal = random.GetFloat() * 0.8f + -0.4f;
		const float vertical = random.GetFloat() * 0.5f + -0.25f;
		const float speed = params.NumParams() == 2 ? object->GetSeekSpeed() : params.GetParam(0).GetFloat();
		object->SeekStartHorzDirectTarget(horizontal, speed);
		object->SeekStartVertDirectTarget(vertical, speed);
	}
	return true;
}

AParam AActiveUnit::LookAtRandomPositionExtent(const AParams& params)
{
	TRandom random;
	if (AAnimatableObject* object = GetAnimatableObject())
	{
		const float horizontal = random.GetFloat2() * params.GetParam(1).GetFloat();
		const float vertical = random.GetFloat2() * params.GetParam(2).GetFloat();
		const float speed = params.NumParams() == 4 ? object->GetSeekSpeed() : params.GetParam(0).GetFloat();
		object->SeekStartHorzDirectTarget(horizontal, speed);
		object->SeekStartVertDirectTarget(vertical, speed);
	}
	return true;
}

AParam AActiveUnit::LookAt(const AParams& params)
{
	if (AAnimatableObject* object = GetAnimatableObject())
	{
		const float speed = params.NumParams() == 4 ? object->GetSeekSpeed() : params.GetParam(2).GetFloat();
		object->SeekStartHorzDirectTarget(params.GetParam(0).GetFloat(), speed);
		object->SeekStartVertDirectTarget(params.GetParam(1).GetFloat(), speed);
	}
	return AParam();
}

AParam AActiveUnit::SetSeekAnim(const AParams& params)
{
	AAnimatableObject* object = GetAnimatableObject();
	return object && object->SeekSetAnim(jpog::FindAnimState(params.GetParam(0).GetString()));
}

AParam AActiveUnit::GetVariable(const AParams& params)
{
	const int index = GetVarIndex(params.GetParam(0).GetString());
	return index >= 0 ? m_afVars[index] : m_afDriveRates[DRIVE_RATE_COUNT - 1]; // the original reads before the array
}

AParam AActiveUnit::SetVariable(const AParams& params)
{
	const int index = GetVarIndex(params.GetParam(0).GetString());
	if (index < 0)
		return false;
	m_afVars[index] = params.GetParam(1).GetFloat();
	return true;
}

AParam AActiveUnit::UpdateVariable(const AParams& params)
{
	const float amount = params.GetParam(1).GetFloat() * VAR_UPDATE_SCALE;
	const int index = GetVarIndex(params.GetParam(0).GetString());
	if (index >= 0)
	{
		m_afVars[index] = amount < 0.0f ? TMath::DecrMinf(m_afVars[index], -amount, 0.0f)
		                                : TMath::IncrMaxf(m_afVars[index], amount, 1.0f);
	}
	return false;
}

AParam AActiveUnit::UpdateDeltaVariable(const AParams& params)
{
	const float amount = params.GetParam(1).GetFloat() * VAR_UPDATE_SCALE;
	const int index = GetVarIndex(params.GetParam(0).GetString());
	if (index >= 0)
	{
		m_afVars[index] = amount < 0.0f ? TMath::DecrMinf(m_afVars[index], -amount * m_fDeltaTime, 0.0f)
		                                : TMath::IncrMaxf(m_afVars[index], amount * m_fDeltaTime, 1.0f);
	}
	return false;
}

AParam AActiveUnit::UpdateDeltaTraitVariable(const AParams& params)
{
	const int index = GetVarIndex(params.GetParam(0).GetString());
	const int trait = GetTraitIndex(params.GetParam(1).GetString());
	if (index < 0 || trait < 0)
		return false;
	const float amount = m_fDeltaTime * m_afTraits[trait];
	m_afVars[index] = params.GetParam(2).GetBool() ? TMath::IncrMaxf(m_afVars[index], amount, 1.0f)
	                                               : TMath::DecrMinf(m_afVars[index], -amount, 0.0f);
	return true;
}

AParam AActiveUnit::UpdateDeltaVariableTarget(const AParams& params)
{
	AActiveUnit* target = ToActiveUnit(GetTargetedUnit());
	return target ? target->UpdateDeltaVariable(params) : AParam(false);
}

AParam AActiveUnit::HurtTargetUnit(const AParams& params)
{
	AUnit* target = GetTargetedUnit();
	if (!target)
		return false;
	float damage = target->GetTrait(TRAIT_PROTECTION) * GetTrait(TRAIT_DAMAGE) * params.GetParam(1).GetFloat();
	if (params.GetParam(0).GetBool())
		damage = damage * m_fDeltaTime;
	target->HurtUnit(damage, static_cast<UnitHurtType>(1), this);
	return true;
}

AParam AActiveUnit::TargetHurtMe(const AParams& params)
{
	AUnit* target = GetTargetedUnit();
	if (!target)
		return false;
	float damage = GetTrait(TRAIT_PROTECTION) * target->GetTrait(TRAIT_DAMAGE) * params.GetParam(1).GetFloat();
	if (params.GetParam(0).GetBool())
		damage = damage * m_fDeltaTime;
	HurtUnit(damage, static_cast<UnitHurtType>(target->IsDinosaur() ? 1 : 0), target);
	return true;
}

AParam AActiveUnit::SetHurt(const AParams& params)
{
	if (!params.GetParam(0).GetBool())
	{
		SetFlags(STATE_HURT, false);
		return true;
	}
	if (IsUnitDead() || IsLatchedOn())
	{
		SetFlags(STATE_HURT, false);
		return false;
	}
	AAnimatableObject& object = *GetAnimatableObject();
	if (!object.IsAutoMovementBlendOn() || object.IsStationaryLockActive())
		return false;
	if (!object.IsAnimStatePlaying(OBJECT_ANIM_RCL, false))
	{
		AParams animation;
		animation.SetNumParams(3);
		animation.SetParam(0, "rcl");
		animation.SetParam(1, "lt");
		animation.SetParam(2, false);
		PlayAnim(animation);
	}
	if (HasFlags(STATE_MACHINE_LOCKED))
		return false;
	if (HasFlags(STATE_HURT))
		return true;
	if (params.NumParams() != 3 || params.GetParam(2).GetBool())
	{
		TVector3 position = m_pSteer->GetPosition();
		position.y = position.y + 1.0f;
		m_pUnitManager->CreateUnit("ainvbeac", position, TVector3::VEC_POSX)->SetSize(0.05f);
	}
	SetFlags(STATE_HURT, true);
	return true;
}

AParam AActiveUnit::SetTargetHurt(const AParams& params)
{
	AActiveUnit* target = ToActiveUnit(GetTargetedUnit());
	return target ? target->SetHurt(params) : AParam(false);
}

AParam AActiveUnit::UpdateTargetKills(const AParams&)
{
	if (HasFlags(STATE_UPDATE_TARGET_KILLS))
	{
		AUnit* target = IsUnitDead() ? GetTargetedUnit() : nullptr;
		if (target && target->IsDinosaur())
			static_cast<AUnitDinosaur*>(target)->AddKillExpScore(1, 0.0f, false);
		SetFlags(STATE_UPDATE_TARGET_KILLS, false);
	}
	return true;
}

AParam AActiveUnit::SetUpdateTargetKillsFlag(const AParams& params)
{
	SetFlags(STATE_UPDATE_TARGET_KILLS, params.GetParam(0).GetBool());
	return true;
}

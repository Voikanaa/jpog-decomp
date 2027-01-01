// The functions that the state machines call for attacks on others, for mustering and for the unit's waste.

#include "game/AActiveUnit.h"
#include "game/AAnimatableObject.h"
#include "game/ACreatureSteer.h"
#include "game/ALocator.h"
#include "game/AParkManager.h"
#include "game/ASteer.h"
#include "game/ASteerTraits.h"
#include "game/AUnitBehaviour.h"
#include "game/AUnitBehaviourMgr.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitManager.h"
#include "game/AUnitTraits.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/strings/TCStringPool.h"
#include "toshi/terrain/THeightField.h"

using Toshi::TMath;
using Toshi::TPCString;
using Toshi::TSystem;
using Toshi::TVector3;

namespace
{

constexpr auto ATTACK_ANIM = static_cast<OBJECT_ANIM_STATES>(8);
constexpr float FRAMES_PER_SECOND = 30.0f;
constexpr float WASTE_SPEED = 0.25f;

AAnimatableObject* GetObject(AUnit& unit)
{
	return unit.IsA(AVisibleUnit::m_sClass) ? static_cast<AVisibleUnit&>(unit).GetAnimatableObject() : nullptr;
}

} // namespace

AParam AActiveUnit::CheckTailHittingTarget(const AParams& params)
{
	AUnitBehaviourMgr& behaviours = *m_pUnitManager->GetBehaviourManager();
	AParams arguments;
	ALocator* tail = GetAnimatableObject()->GetLocatorSet()->GetLocator("D_Tail2");
	if (!tail)
		return false;
	TVector3 tailPosition;
	tail->GetTranslate(tailPosition);
	const float searchRadius = params.GetParam(0).GetFloat();
	const float hitDistance = params.GetParam(1).GetFloat();
	unsigned int count;
	const AProxUnit* units =
	    m_pUnitManager->VicinityHashCompare(tailPosition, searchRadius, count, false, 5, false, nullptr);
	if (count <= 1 || !units)
		return false;

	// The tail swings from one side to the other and back.
	const AFSM* knockOver = behaviours.GetFSM("KnockOver");
	const int frame = static_cast<int>(GetAnimatableObject()->GetAnimTime(ATTACK_ANIM, "def") * FRAMES_PER_SECOND);
	if (frame < 20 || frame > 68)
		return false;
	const int knockDirection = frame >= 36 && frame < 52 ? 4 : 2; // as in SetPassedParamTargetKnockDir

	const AUnit* oldTarget = GetTargetedUnit();
	const unsigned int oldTargetId = oldTarget ? oldTarget->GetUID() : 0;
	for (unsigned int i = 0; i < count; ++i)
	{
		if (!units[i].m_pUnit->IsActiveUnit() || units[i].m_pUnit->GetUID() == GetUID())
			continue;
		AActiveUnit& unit = static_cast<AActiveUnit&>(*units[i].m_pUnit);
		if (unit.IsUnitDead() || unit.IsLatchedOn() || !unit.m_pBehaviour ||
		    unit.m_pBehaviour->GetRunningMachine() == knockOver)
			continue;
		TVector3 offset = unit.m_pSteer->GetPosition();
		offset.Subtract(tailPosition);
		offset.y = 0.0f;
		const float reach = unit.m_pSteer->GetCollisionRadius() + hitDistance;
		if (offset.MagnitudeSq() >= reach * reach)
			continue;

		if (IsKnockRecoil(&unit))
		{
			if (unit.HasFlags(STATE_HURT))
				continue;
			arguments.SetNumParams(4);
			arguments.SetParam(0, true);
			arguments.SetParam(1, static_cast<int>(GetUID()));
			arguments.SetParam(2, false);
			arguments.SetParam(3, knockDirection);
			unit.SetHurt(arguments);
			if (!unit.HasFlags(STATE_HURT))
				continue;
			const float damage = GetTrait(TRAIT_DAMAGE) * 0.5f;
			unit.HurtUnit(unit.GetTrait(TRAIT_PROTECTION) * damage, static_cast<UnitHurtType>(1), this);
			if (unit.IsUnitDead())
				static_cast<AUnitDinosaur*>(this)->AddKillExpScore(1, 0.0f, false);
		}
		else
		{
			m_pTarget = unit.m_pProxy;
			arguments.SetNumParams(1);
			arguments.SetParam(0, 1);
			SetNumPassedParamTarget(arguments);
			AParams& passed = unit.m_pBehaviour->GetPassedParams();
			if (passed.NumParams() != 1)
				continue;
			SetTargetToSlave(arguments);
			PushTarget(arguments);
			passed.SetParam(0, knockDirection);
			SetTargetsTargetToMe(arguments);
			arguments.SetParam(0, static_cast<const void*>(knockOver));
			SetTargetFSM(arguments);
			unit.SetFlags(STATE_UPDATE_TARGET_KILLS, true);
		}
	}
	if (oldTargetId != 0)
		m_pUnitManager->UnitRetrieveByUID(oldTargetId, m_pTarget);
	return false;
}

AParam AActiveUnit::CanGetUp(const AParams&)
{
	return !HasFlags(STATE_RAMPAGING) || HasFlags(STATE_ENRAGED);
}

AParam AActiveUnit::CreateKnockMusterZone(const AParams& params)
{
	return CreateKnockMusterZone(params.GetParam(1).GetBool(), nullptr);
}

AParam AActiveUnit::CreateKnockMusterZoneTarget(const AParams& params)
{
	AUnit* target = GetTargetedUnit();
	if (!target || !target->IsActiveUnit() || (params.GetParam(0).GetBool() && IsUnitScaredOfMe(*target)))
		return false;
	return static_cast<AActiveUnit*>(target)->CreateKnockMusterZone(params.GetParam(1).GetBool(), this);
}

AParam AActiveUnit::SetMusterAngry(const AParams& params)
{
	AUnit* unit = params.GetParam(1).GetBool() ? GetTargetedUnit() : this;
	if (!unit || !unit->IsActiveUnit())
		return false;
	static_cast<AActiveUnit*>(unit)->SetFlags(STATE_MUSTER_ANGRY, params.GetParam(0).GetBool());
	return true;
}

AParam AActiveUnit::SetMusterAngryAttack(const AParams& params)
{
	AUnit* unit = params.GetParam(1).GetBool() ? GetTargetedUnit() : this;
	if (!unit || !unit->IsActiveUnit())
		return false;
	static_cast<AActiveUnit*>(unit)->SetFlags(STATE_MUSTER_ANGRY_ATTACK, params.GetParam(0).GetBool());
	return true;
}

AParam AActiveUnit::IsKnockRecoil(const AParams&)
{
	AUnit* target = GetTargetedUnit();
	return target && IsKnockRecoil(target);
}

AParam AActiveUnit::IsTargetLatchedOn(const AParams&)
{
	return GetAnimatableObject()->GetLocatorSet()->AreAnyLocatorsLocked(); // on this unit
}

AParam AActiveUnit::IsTargetDead(const AParams&)
{
	const AUnit* target = GetTargetedUnit();
	return !target || target->IsUnitDead();
}

AParam AActiveUnit::CanGrabTarget(const AParams& params)
{
	const AUnit* target = GetTargetedUnit();
	if (!target)
		return false;
	if (target->IsHuman() && !target->IsUnitAttached())
		return true;
	if (!target->IsActiveUnit())
		return false;
	const int state = static_cast<const AActiveUnit*>(target)->m_iAttachState;
	return state == ATTACH_NONE || (params.GetParam(0).GetBool() && state == ATTACH_HELD);
}

AParam AActiveUnit::GrabTarget(const AParams&)
{
	AParams noParams;
	AUnit* unit = GetTargetedUnit();
	if (!unit || !unit->IsActiveUnit())
		return false;
	AActiveUnit& target = static_cast<AActiveUnit&>(*unit);
	AAnimatableObject* object = target.GetAnimatableObject();
	if (!object)
		return false;
	SetTargetToSlave(noParams);
	target.m_iAttachState = ATTACH_GRABBED;
	target.m_pSteer->StartSteeringEffect();
	if (target.m_pLatchLocator)
	{
		target.m_pLatchLocator->ReleaseLocator();
		target.m_pLatchLocator = nullptr;
	}
	ALocator* mouth = GetAnimatableObject()->GetLocatorSet()->GetLocator("Mouth");
	target.m_pLatchLocator = mouth;
	object->AttachToUnit(GetAnimatableObject(), mouth, nullptr);
	target.m_pTarget = m_pProxy;
	object->StopAllUserAnimations(false);
	object->SetAutoMovementBlending(false);
	target.LeaveFlock();
	return false;
}

AParam AActiveUnit::PreGrabTarget(const AParams&)
{
	AParams noParams;
	AUnit* unit = GetTargetedUnit();
	if (!unit || !unit->IsActiveUnit())
		return false;
	AActiveUnit& target = static_cast<AActiveUnit&>(*unit);
	SetTargetToSlave(noParams);
	target.m_iAttachState = ATTACH_HELD;
	target.m_pSteer->StartSteeringEffect();
	target.m_pTarget = m_pProxy;
	target.LeaveFlock();
	return false;
}

AParam AActiveUnit::ReleaseTarget(const AParams&)
{
	AParams noParams;
	if (m_pSteer->IsA(ACreatureSteer::m_sClass))
		static_cast<ACreatureSteer*>(m_pSteer)->SetNoAvoidanceSteer(false);
	AUnit* unit = GetTargetedUnit();
	AAnimatableObject* object = unit ? GetObject(*unit) : nullptr;
	if (!object || !unit->IsActiveUnit())
		return false;
	AActiveUnit& target = static_cast<AActiveUnit&>(*unit);
	if (target.GetTargetedUnit() != this)
		return false;
	if (target.m_iAttachState == ATTACH_GRABBED)
	{
		if (object->DetachFromUnit(GetAnimatableObject()))
		{
			target.HurtUnit(DAMAGE_INFINITE, static_cast<UnitHurtType>(1), this);
			target.m_iAttachState = ATTACH_FALLING;
			target.m_vEffectVelocity = TVector3::VEC_ZERO;
			if (target.m_pLatchLocator)
			{
				target.m_pLatchLocator->ReleaseLocator();
				target.m_pLatchLocator = nullptr;
			}
			if (target.m_pBehaviour)
			{
				SetTargetToSlave(noParams);
				if (const AFSM* machine = m_pUnitManager->GetBehaviourManager()->GetFSM("FallOver"))
					target.m_pBehaviour->RunMachine(machine);
			}
		}
		return true;
	}
	if (target.m_iAttachState == ATTACH_HELD)
	{
		target.m_iAttachState = ATTACH_NONE;
		target.DeleteAllCommands(noParams);
	}
	target.SetSize(1.0f);
	return false;
}

AParam AActiveUnit::AttachTarget(const AParams&)
{
	AUnit* target = GetTargetedUnit();
	AAnimatableObject* object = target ? GetObject(*target) : nullptr;
	if (object)
	{
		object->AttachToUnit(GetAnimatableObject(), GetAnimatableObject()->GetLocatorSet()->GetLocator("Mouth"),
		                     nullptr);
		object->StopAllUserAnimations(false);
		object->SetAutoMovementBlending(false);
		target->SetUnitIsAttached(true);
	}
	return false;
}

AParam AActiveUnit::DetachTarget(const AParams&)
{
	if (m_pSteer->IsA(ACreatureSteer::m_sClass))
		static_cast<ACreatureSteer*>(m_pSteer)->SetNoAvoidanceSteer(false);
	AUnit* target = GetTargetedUnit();
	AAnimatableObject* object = target ? GetObject(*target) : nullptr;
	if (!object)
		return false;
	if (object->DetachFromUnit(GetAnimatableObject()))
		target->SetUnitIsAttached(false);
	return true;
}

AParam AActiveUnit::SwallowScaleTarget(const AParams& params)
{
	AUnit* target = GetTargetedUnit();
	if (!target)
		return false;
	target->SetSizeDeltaDecr(params.GetParam(0).GetFloat() * m_fDeltaTime, params.GetParam(1).GetFloat());
	return true;
}

AParam AActiveUnit::SetDispInjured(const AParams& params)
{
	AUnit* unit = params.GetParam(0).GetBool() ? GetTargetedUnit() : this;
	if (unit && unit->IsActiveUnit())
		static_cast<AActiveUnit*>(unit)->SetFlags(STATE_DISPLAY_INJURED, params.GetParam(1).GetBool());
	return true;
}

AParam AActiveUnit::GetMusterTarget(const AParams&)
{
	if (!HasMusterTarget())
		return false;
	m_pTarget = m_pMusterTarget;
	return true;
}

AParam AActiveUnit::FleeMusterTarget(const AParams& params)
{
	if (!HasMusterTarget())
		return false;
	if (!params.GetParam(0).GetBool())
	{
		AUnit& target = *GetUnitFromProxy(m_pTarget); // quirk `unit-attack-range`: the range is the other unit's
		return m_pSteer->Command_SetAvoidUnit(target, GetUnitFromProxy(m_pMusterTarget)->GetMusterRange(), true);
	}
	TVector3 position = m_vMusterDirection;
	position.Multiply(m_pSteer->GetCollisionRadius() + params.GetParam(1).GetFloat());
	position.Add(m_pSteer->GetPosition());
	AParkManager::GetTerrain()->SafeGetHeightPositionSet(position);
	if (!m_pSteer->Command_SetTargetPoint(position, nullptr))
		return false;
	m_vTargetPosition = position;
	return true;
}

AParam AActiveUnit::InMusterTargetRange(const AParams&)
{
	if (!HasMusterTarget())
		return false;
	AUnit& target = *GetUnitFromProxy(m_pMusterTarget);
	const float range = target.GetMusterRange();
	TVector3 offset = m_pSteer->GetPosition();
	offset.Subtract(target.GetSteer().GetPosition());
	return offset.MagnitudeSq() < range * range;
}

AParam AActiveUnit::DefecateStart(const AParams&)
{
	if (!AParkManager::GetParkManager()->IsTimeCritical())
	{
		TVector3 position = m_pSteer->GetPosition() - m_pSteer->GetFacingDir() * m_pSteer->GetTraits().m_fRadius;
		position.y = -AParkManager::GetTerrain()->GetHeightField()->GetHeight(position.x, position.z);
		static const TPCString s_sType = TSystem::GetCStringPool()->Get("excrmnt");
		AUnit* waste = m_pUnitManager->CreateUnit(s_sType, position, TVector3::VEC_POSX);
		if (!waste)
			return false;
		waste->SetSize(0.0001f);
		m_pActionUnit = jpog::GetUnitProxy(*waste);
	}
	return true;
}

AParam AActiveUnit::DefecateUpdate(const AParams&)
{
	float amount = m_fDeltaTime * WASTE_SPEED;
	AUnit* waste = GetUnitFromProxy(m_pActionUnit);
	if (!waste)
	{
		m_afVars[VAR_WASTE] = TMath::DecrMinf(m_afVars[VAR_WASTE], amount, 0.0f);
		return false;
	}
	const float size = m_pSteer->GetTraits().m_fRadius;
	const bool isLast = amount > m_afVars[VAR_WASTE];
	if (isLast)
		amount = m_afVars[VAR_WASTE];
	m_afVars[VAR_WASTE] = m_afVars[VAR_WASTE] + -amount;
	waste->SetSizeDeltaIncr(size * amount, size);
	if (isLast)
		m_pActionUnit = nullptr;
	return true;
}

AParam AActiveUnit::DestroyTargetUnit(const AParams&)
{
	AUnit* target = GetTargetedUnit();
	if (!target)
		return false;
	m_pSteer->ClearTarget();
	m_pTarget = nullptr;
	DestroyUnit(target);
	return true;
}

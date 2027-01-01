// The functions that the state machines call for herds, and for the machine itself.

#include "game/AActiveUnit.h"
#include "game/AAnimatableObject.h"
#include "game/AFlock.h"
#include "game/ALocator.h"
#include "game/AParkManager.h"
#include "game/ASteer.h"
#include "game/AUnitSelection.h"
#include "game/AUnitTraits.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/terrain/THeightField.h"

using Toshi::TCString;
using Toshi::TVector3;

namespace
{

constexpr unsigned char NEED_HUNGER = 1;
constexpr float MAX_AWAY_TIME = 30.0f;

} // namespace

AParam AActiveUnit::IsInFlock(const AParams&)
{
	return GetFlock() != nullptr;
}

AParam AActiveUnit::CanJoinTargetFlock(const AParams&)
{
	const AUnit* target = GetTargetedUnit();
	if (!target || !IsPlaymate(target->GetUnitFlagID()) || target->IsUnitDead())
		return false;
	const AFlock* flock = target->GetFlock();
	return !flock || flock->GetFlockSize() < flock->GetMaxFlockSize();
}

AParam AActiveUnit::JoinTargetFlock(const AParams&)
{
	AUnit* target = GetTargetedUnit();
	return target && JoinFlock(*target);
}

AParam AActiveUnit::IsTargetFlockBetter(const AParams&)
{
	const AUnit* target = GetTargetedUnit();
	if (!target)
		return false;
	if (!GetFlock())
		return true;
	if (IsFlockAlpha())
		return false;
	const AFlock* flock = target->GetFlock();
	return flock && flock->GetFlockSize() > GetFlock()->GetFlockSize() &&
	       flock->GetFlockSize() < flock->GetMaxFlockSize();
}

AParam AActiveUnit::IsAwayFromFlock(const AParams& params)
{
	return IsAwayFromFlock(params.GetParam(0).GetFloat());
}

AParam AActiveUnit::SeekTowardsFlock(const AParams&)
{
	return m_pFlock && m_pSteer && m_pSteer->Command_SetTargetPoint(m_pFlock->GetCentreMass(), nullptr);
}

AParam AActiveUnit::CanFlock(const AParams&)
{
	return GetTrait(TRAIT_FLOCK_RADIUS) > 0.0f;
}

AParam AActiveUnit::SetFlockImpulse(const AParams& params)
{
	SetFlags(STATE_NO_FLOCK_IMPULSE, !params.GetParam(0).GetBool());
	return true;
}

AParam AActiveUnit::GetFlockTarget(const AParams&)
{
	AFlock* flock = GetFlock();
	AUnit* target = flock ? flock->GetFlockTarget() : nullptr;
	if (!target)
		return false;
	m_pTarget = jpog::GetUnitProxy(*target);
	return true;
}

AParam AActiveUnit::SetFlockTarget(const AParams&)
{
	const AUnit* target = GetTargetedUnit();
	AFlock* flock = GetFlock();
	if (!flock || !target)
		return false;
	flock->SetFlockTarget(target->GetUID());
	return true;
}

AParam AActiveUnit::ClearFlockTarget(const AParams&)
{
	if (AFlock* flock = GetFlock())
		flock->ClearFlockTarget();
	return true;
}

AParam AActiveUnit::FlockHasTarget(const AParams&)
{
	AFlock* flock = GetFlock();
	return flock && flock->GetFlockTarget();
}

AParam AActiveUnit::SetFlockHungerNeed(const AParams& params)
{
	AFlock* flock = GetFlock();
	if (!flock)
		return false;
	const bool isHungry = params.GetParam(0).GetBool();
	bool hasChanged = false;
	if (isHungry)
	{
		if (!IsEnraged() && !HasFlags(STATE_FLOCK_HUNGER))
		{
			hasChanged = true;
			SetFlags(STATE_FLOCK_HUNGER, true);
			if (flock->GetNeedCount() == 0)
			{
				if (const AUnit* target = GetTargetedUnit())
					flock->SetFlockTarget(target->GetUID());
			}
		}
	}
	else if (HasFlags(STATE_FLOCK_HUNGER))
	{
		hasChanged = true;
		SetFlags(STATE_FLOCK_HUNGER, false);
	}
	if (hasChanged)
		flock->SetFlockNeed(NEED_HUNGER, isHungry);
	return true;
}

AParam AActiveUnit::GetFlockHungerNeed(const AParams&)
{
	const AFlock* flock = GetFlock();
	return flock && flock->GetFlockNeed(NEED_HUNGER);
}

AParam AActiveUnit::InitFlockAway(const AParams&)
{
	if (!IsAwayFromFlock(1.0f))
		m_fFlockAwayTime = 0.0f;
	return true;
}

AParam AActiveUnit::UpdateFlockAway(const AParams&)
{
	if (IsAwayFromFlock(1.0f))
		m_fFlockAwayTime = m_fFlockAwayTime + m_fDeltaTime;
	if (m_fFlockAwayTime > MAX_AWAY_TIME)
	{
		m_fFlockAwayTime = 0.0f;
		LeaveFlock();
	}
	return true;
}

AParam AActiveUnit::CanAttackTarget(const AParams&)
{
	const AUnit* target = GetTargetedUnit();
	return target && !target->IsHelicopter() && !target->IsBuilding() && !target->IsVehicle() && !target->IsWall();
}

AParam AActiveUnit::Print(const AParams& params)
{
	const AUnit* selected = AParkManager::GetUnitSelection()->GetSelectedUnit();
	if (!selected || selected->GetUID() != GetUID())
		return AParam();
	for (int i = 0; i < params.NumParams(); ++i)
	{
		if (params.GetParam(i).GetType() != PARAM_CSTRING)
			continue;
		// Quirk `unit-print`: replaces the escapes in the argument itself.
		TCString& text = const_cast<TCString&>(params.GetParam(i).GetString());
		int j = 0;
		while (j < text.Length() - 1)
		{
			if (text[j] != '\\')
			{
				++j;
				continue;
			}
			text[j] = ' ';
			++j;
			switch (text[j])
			{
			case 'n':
				text[j] = '\n';
				break;
			case 't':
				text[j] = '\t';
				break;
			case '\\':
				text[j] = '\\';
				break;
			default:
				text[j] = ' ';
				break;
			}
		}
		text.Print();
	}
	return AParam();
}

AParam AActiveUnit::LockDeadPose(const AParams&)
{
	if (!HasFlags(STATE_DEAD_POSE))
	{
		SetFlags(STATE_DEAD_POSE, true);
		if (IsDinosaur() && WantKilledEvent())
			SendParkEventInternal(2);
		LeaveFlock();
	}
	return true;
}

AParam AActiveUnit::SetDeadTranslate(const AParams&)
{
	AAnimatableObject* object = GetAnimatableObject();
	ALocator* locator = object ? object->GetLocatorSet()->GetLocator("D") : nullptr;
	if (!locator)
		return false;
	locator->ForceBoneUpdate();
	TVector3 position;
	locator->GetTranslate(position);
	position.y = -AParkManager::GetTerrain()->GetHeightField()->GetHeight(position.x, position.z);
	m_pSteer->SetPosition(position);
	object->SetTranslateLock(true);
	return true;
}

AParam AActiveUnit::LockMachine(const AParams& params)
{
	SetFlags(STATE_MACHINE_LOCKED, params.GetParam(0).GetBool());
	return true;
}

AParam AActiveUnit::LockTargetMachine(const AParams& params)
{
	AUnit* target = GetTargetedUnit();
	if (!target || !target->IsActiveUnit())
		return false;
	return static_cast<AActiveUnit*>(target)->LockMachine(params);
}

AParam AActiveUnit::IsNextDrive(const AParams& params)
{
	return m_uiPrimaryDrive != m_uiCurrentDrive && m_uiPrimaryDrive == params.GetParam(0).GetInt32();
}

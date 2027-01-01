// The functions that the state machines call to move the unit.

#include "game/AActiveUnit.h"
#include "game/AAnimatableObject.h"
#include "game/ABuildingSteer.h"
#include "game/ACreatureSteer.h"
#include "game/AFlock.h"
#include "game/ALocator.h"
#include "game/AModel.h"
#include "game/AParkManager.h"
#include "game/APerception.h"
#include "game/ASoundManager.h"
#include "game/ASteer.h"
#include "game/ASteerManager.h"
#include "game/AUnitBehaviour.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitComponent.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitSelection.h"
#include "game/AUnitTraits.h"
#include "game/AVisShelterComponent.h"
#include "game/AVisibleUnit.h"
#include "game/ParkState.h"
#include "game/UnitLink.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TMatrix44.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/render/TGFXFileObject.h"
#include "toshi/render/TSceneObject.h"
#include "toshi/terrain/THeightField.h"

#include <algorithm>
#include <climits>
#include <cmath>

using Toshi::THeightField;
using Toshi::TMath;
using Toshi::TMatrix44;
using Toshi::TQuaternion;
using Toshi::TRandom;
using Toshi::TTransformData;
using Toshi::TTransformObject;
using Toshi::TVector2;
using Toshi::TVector3;

namespace
{

constexpr float FENCE_FALL_DISTANCE = 9.0f;
constexpr float FENCE_FALL_SPEED = 4.0f;
constexpr float MAX_RAMPAGE_TIME = 10000.0f;

void SetAvoidanceSteer(ASteer& steer, bool isOn)
{
	if (steer.IsA(ACreatureSteer::m_sClass))
		static_cast<ACreatureSteer&>(steer).SetNoAvoidanceSteer(!isOn);
}

TVector3 GetDirection(const TVector3& from, const TVector3& to)
{
	TVector3 direction = to - from;
	direction.Normalise();
	return direction;
}

// Its own facing if both are at the same place.
TVector3 GetDirectionTo(ASteer& steer, ASteer& target)
{
	TVector3 direction = target.GetPosition() - steer.GetPosition();
	direction.y = 0.0f;
	if (std::fabs(direction.MagnitudeSq()) < 1e-8f)
		return steer.GetFacingDir();
	direction.Normalise();
	return direction;
}

// The angle in the second and fourth parameter: a random one, or this one.
float GetOffsetAngle(const AParams& params)
{
	if (params.GetParam(3).GetBool())
		return jpog::GetGameRandom().GetFloat() * TMath::TWO_PI;
	return params.GetParam(1).GetFloat();
}

// A direction in the world, or relative to the facing if the fifth parameter says so.
TVector3 GetOffsetDirection(const AParams& params, float angle, ASteer& steer)
{
	if (params.NumParams() == 5 && params.GetParam(4).GetBool())
	{
		TVector3 direction = steer.GetFacingDir();
		direction.RotateY(angle);
		return direction;
	}
	const double exactAngle = angle;
	return TVector3(static_cast<float>(std::sin(exactAngle)), 0.0f, static_cast<float>(std::cos(exactAngle)));
}

// Where to go to the other side of a fence. `side` is its normal, on the side of the unit.
TVector3 GetPositionBehindFence(ASteer& steer, ASteer& fence, float distance, TVector3& side)
{
	const TVector3 away = GetDirection(fence.GetPosition(), steer.GetPosition());
	side = fence.GetFacingDir();
	side.RotateY(-TMath::HALF_PI);
	if (TVector3::DotProduct(side, away) < 0.0f)
		side.Multiply(-1.0f);

	TVector3 position = side;
	position.Multiply(-1.0f);
	position.Add(away);
	position.Add(fence.GetPosition());
	position.Add(side * distance);
	return position;
}

} // namespace

AParam AActiveUnit::SetTargetPoint(const AParams& params)
{
	if (m_pSteer && params.NumParams() == 2)
	{
		const TVector3 facing = params.GetParam(1).GetVector3();
		return m_pSteer->Command_SetTargetPoint(params.GetParam(0).GetVector3(), &facing);
	}
	if (m_pSteer && params.NumParams() == 1)
		return m_pSteer->Command_SetTargetPoint(params.GetParam(0).GetVector3(), nullptr);
	return false;
}

AParam AActiveUnit::SetWander(const AParams&)
{
	return m_pSteer && m_pSteer->Command_WanderPathfindingSpecific();
}

AParam AActiveUnit::PushTarget(const AParams&)
{
	AUnit* target = GetTargetedUnit();
	if (!target)
		return true;
	const float speed = std::clamp(m_pSteer->GetSpeed(), 1.5f, 3.5f);
	TVector3 direction = m_pSteer->GetMovementDir();
	direction.Multiply(speed);
	return target->GetSteer().Command_SetPushed(direction, -speed + -15.0f);
}

AParam AActiveUnit::LatchOnTarget(const AParams&)
{
	AUnit* target = GetTargetedUnit();
	if (!target)
		return false;
	AAnimatableObject* object = static_cast<AVisibleUnit*>(target)->GetAnimatableObject();
	if (!object)
		return false;
	if (m_pLatchLocator)
	{
		m_pLatchLocator->ReleaseLocator();
		m_pLatchLocator = nullptr;
	}

	ASteer& targetSteer = target->GetSteer();
	const TVector3 direction = GetDirection(m_pSteer->GetPosition(), targetSteer.GetPosition());
	TVector3 up;
	up.CrossProduct(m_pSteer->GetFacingDir(), direction);
	const float dot = TVector3::DotProduct(targetSteer.GetFacingDir(), m_pSteer->GetFacingDir());
	const bool isPositiveX = up.y > 0.0f ? dot > 0.0f : dot < 0.0f;
	m_pLatchLocator = object->GetLocatorSet()->GetClosestFreeLocator(
	    m_pSteer->GetPosition(), isPositiveX ? ALocator::FLAG_POINT | ALocator::FLAG_POSITIVE_X : ALocator::FLAG_POINT);
	if (!m_pLatchLocator)
	{
		m_iAttachState = ATTACH_NONE;
		m_pSteer->StopSteeringEffect();
		return false;
	}

	m_iAttachState = ATTACH_LATCHING;
	GetAnimatableObject()->SetUpdateModel(false);
	m_pSteer->StartSteeringEffect();
	object->GetLocatorSet()->LockLocator(*m_pLatchLocator);
	TVector3 offset;
	m_pLatchLocator->GetTranslate(offset);
	offset.Subtract(m_pSteer->GetPosition());
	const float distance = offset.Magnitude();
	m_vEffectVelocity.x = distance;
	m_vEffectVelocity.y = distance > 0.0f ? distance : 1.0f;
	::SetAvoidanceSteer(targetSteer, false);
	::SetAvoidanceSteer(*m_pSteer, false);
	m_pSteer->SetLockToGround(false);
	return true;
}

AParam AActiveUnit::IsAttached(const AParams&)
{
	return m_iAttachState == ATTACH_LATCHED;
}

AParam AActiveUnit::UnLatchFromTarget(const AParams&)
{
	AUnit* target = GetTargetedUnit();
	if (!target)
		return false;
	if (m_iAttachState == ATTACH_LATCHING || m_iAttachState == ATTACH_LATCHED)
	{
		const float speed = target->GetSteer().GetSpeedRatio();
		m_iAttachState = ATTACH_FALLING;
		m_vEffectVelocity = target->GetSteer().GetMovementDir();
		m_vEffectVelocity.Normalise();
		m_vEffectVelocity.Multiply(speed > 3.0f ? 3.0f : speed);
	}

	GetAnimatableObject()->DetachFromUnit(nullptr);
	TVector3 position = m_pSteer->GetPosition();
	position.y = position.y + 1.0f;
	m_pSteer->SetPosition(position);
	if (m_pLatchLocator)
	{
		m_pLatchLocator->ReleaseLocator();
		m_pLatchLocator = nullptr;
	}

	if (target->IsActiveUnit() && target->GetSteer().IsA(ACreatureSteer::m_sClass))
	{
		AActiveUnit& activeTarget = static_cast<AActiveUnit&>(*target);
		AAnimatableObject* object = activeTarget.GetAnimatableObject();
		if (object && !object->GetLocatorSet()->AreAnyLocatorsLocked() && activeTarget.m_afVars[VAR_HEALTH] > 0.0f)
			::SetAvoidanceSteer(target->GetSteer(), true);
	}
	::SetAvoidanceSteer(*m_pSteer, true);
	return false;
}

AParam AActiveUnit::SetStandStill(const AParams&)
{
	return m_pSteer && m_pSteer->Command_StandStill();
}

AParam AActiveUnit::SetStandStillTarget(const AParams&)
{
	AUnit* target = GetTargetedUnit();
	return target && target->GetSteer().Command_StandStill();
}

AParam AActiveUnit::HasArrived(const AParams&)
{
	return !m_pSteer || m_pSteer->HasArrived();
}

AParam AActiveUnit::SeekTarget(const AParams& params)
{
	AUnit* target = GetTargetedUnit();
	if (!target || !m_pSteer)
		return false;
	bool options[3] = {};
	const int count = params.NumParams();
	for (int i = 0; count <= 3 && i < count; ++i)
		options[i] = params.GetParam(i).GetBool();
	const bool isPossible = m_pSteer->Command_SetTargetUnit(*target, options[0], options[1], options[2]);
	APerception* perception = target->GetPerception();
	if (perception && isPossible)
		perception->AddUnitToPerception(*target, *this, true);
	return isPossible;
}

AParam AActiveUnit::SeekTargetOffset(const AParams& params)
{
	AUnit* target = GetTargetedUnit();
	if (!target || !m_pSteer)
		return false;
	const float angle = GetOffsetAngle(params);
	m_pSteer->ClearTarget();
	ASteer& targetSteer = target->GetSteer();
	m_vTargetPosition = targetSteer.GetPosition();
	TVector3 offset = GetOffsetDirection(params, angle, targetSteer);
	offset.Multiply(params.GetParam(0).GetFloat());
	m_vTargetPosition.Add(offset);
	AParkManager::GetTerrain()->SafeGetHeightPositionSet(m_vTargetPosition);
	const TVector3 facing = GetDirection(m_pSteer->GetPosition(), targetSteer.GetPosition());
	return m_pSteer->Command_SetTargetPoint(m_vTargetPosition, params.GetParam(2).GetBool() ? &facing : nullptr);
}

AParam AActiveUnit::SeekTargetOffsetParam(const AParams& params)
{
	AUnit* target = GetTargetedUnit();
	if (!target || !m_pSteer)
		return false;
	const float angle = GetOffsetAngle(params);
	m_pSteer->ClearTarget();
	ASteer& targetSteer = target->GetSteer();
	m_vTargetPosition = targetSteer.GetPosition();
	TVector3 offset = GetOffsetDirection(params, angle, targetSteer);
	const int index = params.GetParam(0).GetInt32();
	const float distance = m_pBehaviour->GetPassedParams().GetParam(index).GetFloat();
	offset.Multiply(distance);
	m_vTargetPosition.Add(offset);
	AParkManager::GetTerrain()->SafeGetHeightPositionSet(m_vTargetPosition);
	const TVector3 facing = GetDirection(m_pSteer->GetPosition(), targetSteer.GetPosition());
	if (m_pSteer->Command_SetTargetPoint(m_vTargetPosition, params.GetParam(2).GetBool() ? &facing : nullptr))
		return true;
	m_pBehaviour->GetPassedParams().SetParam(index, params.GetParam(5).GetFloat() + distance);
	return false;
}

AParam AActiveUnit::SeekBehindTarget(const AParams& params)
{
	AUnit* target = GetTargetedUnit();
	if (!target || !m_pSteer)
		return false;
	m_pSteer->ClearTarget();
	m_vTargetPosition = GetDirection(m_pSteer->GetPosition(), target->GetSteer().GetPosition());
	m_vTargetPosition.Multiply(params.GetParam(0).GetFloat());
	m_vTargetPosition.Add(target->GetSteer().GetPosition());
	return m_pSteer->Command_SetTargetPoint(m_vTargetPosition, nullptr);
}

AParam AActiveUnit::SeekPosOffset(const AParams& params)
{
	if (!m_pSteer)
		return false;
	// The original doesn't show whether this random number is from -1 or from 0.
	const float angle = GetOffsetAngle(params);
	m_pSteer->ClearTarget();
	m_vTargetPosition = m_pSteer->GetPosition();
	TVector3 offset = GetOffsetDirection(params, angle, *m_pSteer);
	const TVector3 facing = m_pSteer->GetFacingDir() - offset; // quirk `unit-facing-length`: not normalised
	offset.Multiply(params.GetParam(0).GetFloat());
	m_vTargetPosition.Add(offset);
	AParkManager::GetTerrain()->SafeGetHeightPositionSet(m_vTargetPosition);
	return m_pSteer->Command_SetTargetPoint(m_vTargetPosition, params.GetParam(2).GetBool() ? &facing : nullptr);
}

AParam AActiveUnit::AcquireWaterPoint(const AParams& params)
{
	TVector3 position;
	bool isFound;
	const bool hasHeight = params.NumParams() == 2;
	float height = 0.0f;
	if (hasHeight)
	{
		height = -jpog::GetWaterHeight() + params.GetParam(1).GetFloat();
		isFound = GetPerception()->GetClosestWaterHeight(*this, position, height);
	}
	else
	{
		isFound = GetPerception()->GetHighestAvailabilityPos(APerception::AVAILABILITY_WATER, *this, position);
	}
	if (isFound)
	{
		m_vTargetPosition = position;
		return true;
	}
	if (!params.GetParam(0).GetBool())
		return false;

	const unsigned int level =
	    m_pSteer->IsA(ACreatureSteer::m_sClass) ? static_cast<ACreatureSteer*>(m_pSteer)->GetLevel() : 0;
	TVector2 point;
	if (!ASteerManager::GetSteerManager()->GetRandomPoint(point, level, true))
		return false;
	m_vTargetPosition.Set(point.x, 0.0f, point.y);
	m_vTargetPosition.y = -AParkManager::GetTerrain()->GetHeightField()->GetHeight(point.x, point.y);
	return !hasHeight || height >= m_vTargetPosition.y;
}

AParam AActiveUnit::SeekWaterPoint(const AParams&)
{
	return m_pSteer && m_pSteer->Command_SetTargetPoint(m_vTargetPosition, nullptr);
}

AParam AActiveUnit::FaceWaterPoint(const AParams&)
{
	return m_pSteer && m_pSteer->Command_FaceDirection(GetDirection(m_pSteer->GetPosition(), m_vTargetPosition));
}

AParam AActiveUnit::AvoidTarget(const AParams& params)
{
	AUnit* target = GetTargetedUnit();
	return target && m_pSteer &&
	       m_pSteer->Command_SetAvoidUnit(*target, params.GetParam(0).GetFloat(), params.GetParam(1).GetBool());
}

AParam AActiveUnit::SetSpeedDirect(const AParams& params)
{
	if (!m_pSteer)
		return false;
	m_pSteer->SetSpeed(params.GetParam(0).GetFloat());
	return true;
}

AParam AActiveUnit::SetSpeedModifier(const AParams& params)
{
	return SetSpeedModifierInternal(params.GetParam(0).GetFloat());
}

AParam AActiveUnit::SetSpeedModifierWalk(const AParams& params)
{
	return SetSpeedModifierWalkInternal(params.GetParam(0).GetFloat());
}

AParam AActiveUnit::SetSpeedModifierRun(const AParams& params)
{
	if (!m_pSteer || !GetAnimatableObject())
		return false;
	const float animationSpeed = GetAnimatableObject()->GetWalkAnimSpeed();
	if (animationSpeed < TMath::FLOATEPSILON)
		return false;
	float modifier = 1.0f / animationSpeed * params.GetParam(0).GetFloat();
	modifier = (jpog::GetGameRandom().GetFloat2() * 0.2f + 1.0f) * modifier;
	if (IsFlockAlpha())
		modifier = modifier * 0.7f;
	return m_pSteer->SetSpeedModifier(modifier);
}

AParam AActiveUnit::UpdateFleeSpeed(const AParams& params)
{
	const float speed = params.GetParam(0).GetFloat();
	if (params.GetParam(1).GetBool())
	{
		m_fFleeSpeed = speed;
	}
	else if (m_afVars[VAR_USABLE_ENERGY] <= 0.0f)
	{
		const float slowest = GetTrait(TRAIT_FLEE_MODIFIER);
		m_fFleeSpeed = std::max(-(speed * m_fDeltaTime) + m_fFleeSpeed, slowest);
		SetSpeedModifierInternal(m_fFleeSpeed);
	}
	return true;
}

AParam AActiveUnit::ClearTarget(const AParams&)
{
	if (m_pSteer)
	{
		m_pTarget = nullptr;
		m_pSteer->ClearTarget();
	}
	return false;
}

AParam AActiveUnit::SeekRandomPointInsideTerritory(const AParams& params)
{
	return SeekRandomPointInsideTerritory(params.GetParam(0).GetFloat());
}

AParam AActiveUnit::FaceTarget(const AParams&)
{
	AUnit* target = GetTargetedUnit();
	if (!m_pSteer || !target)
		return false;
	m_pSteer->Command_FaceDirection(GetDirection(m_pSteer->GetPosition(), target->GetSteer().GetPosition()));
	return true;
}

AParam AActiveUnit::FaceTargetInstant(const AParams&)
{
	AUnit* target = GetTargetedUnit();
	if (!target)
		return false;
	TVector3 direction = target->GetSteer().GetPosition() - m_pSteer->GetPosition();
	direction.y = 0.0f;
	direction.Normalise();
	m_pSteer->SetFacingDir(direction);
	return true;
}

AParam AActiveUnit::FaceTargetLocator(const AParams& params)
{
	AUnit* target = GetTargetedUnit();
	if (!target || !target->IsA(AVisibleUnit::m_sClass))
		return false;
	ALocatorSet* locators = static_cast<AVisibleUnit*>(target)->GetAnimatableObject()->GetLocatorSet();
	ALocator* locator = locators->GetLocator(params.GetParam(0).GetString());
	if (!locator)
		return FaceTarget(AParams());
	TVector3 direction;
	locator->GetTranslate(direction);
	direction.Subtract(m_pSteer->GetPosition());
	direction.y = 0.0f;
	direction.Normalise();
	m_pSteer->Command_FaceDirection(direction);
	return true;
}

AParam AActiveUnit::FaceTargetsFacing(const AParams&)
{
	AUnit* target = GetTargetedUnit();
	return target && m_pSteer->Command_FaceDirection(target->GetSteer().GetFacingDir());
}

AParam AActiveUnit::FaceLand(const AParams&)
{
	constexpr int RANGE = 32;
	constexpr int STEP = 4;
	constexpr int MAX_DISTANCE = 64;
	const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	const TVector3 position = m_pSteer->GetPosition();
	const int x = static_cast<int>(position.x);
	const int z = static_cast<int>(position.z);
	const int sizeX = static_cast<int>(terrain.GetHeightField()->GetFieldSizeX());
	const int sizeZ = static_cast<int>(terrain.GetHeightField()->GetFieldSizeZ());
	const int endX = std::clamp(x + RANGE, 0, sizeX);
	const int endZ = std::clamp(z + RANGE, 0, sizeZ);

	int closest = INT_MAX;
	int landX = 0;
	int landZ = 0;
	for (int cellX = std::clamp(x - RANGE, 0, sizeX); cellX <= endX; cellX += STEP)
	{
		for (int cellZ = std::clamp(z - RANGE, 0, sizeZ); cellZ <= endZ; cellZ += STEP)
		{
			// Quirk `unit-face-land`: measures from the best land so far instead of this cell.
			const int distance = std::abs(landX - x) + std::abs(landZ - z);
			if (!terrain.IsWater(cellX, cellZ) && distance < closest)
			{
				landX = cellX;
				landZ = cellZ;
				closest = distance;
			}
		}
	}
	if (closest > MAX_DISTANCE)
		return false;
	TVector3 direction(static_cast<float>(landX), 0.0f, static_cast<float>(landZ));
	direction.Subtract(m_pSteer->GetPosition());
	direction.y = 0.0f;
	direction.Normalise();
	return m_pSteer->Command_FaceDirection(direction);
}

AParam AActiveUnit::FaceSetPosition(const AParams&)
{
	TVector3 direction = m_vTargetPosition;
	direction.Subtract(m_pSteer->GetPosition());
	direction.y = 0.0f;
	direction.Normalise();
	return m_pSteer->Command_FaceDirection(direction);
}

AParam AActiveUnit::FenceLeapSnap(const AParams& params)
{
	AUnit* target = GetTargetedUnit();
	if (!target)
		return false;
	TVector3 side;
	TVector3 position = GetPositionBehindFence(*m_pSteer, target->GetSteer(), params.GetParam(0).GetFloat(), side);
	m_pSteer->SetPosition(position);
	side.Multiply(-1.0f);
	m_pSteer->SetFacingDir(side);
	return true;
}

AParam AActiveUnit::FenceLeapInterp(const AParams& params)
{
	if (!params.GetParam(0).GetBool())
	{
		m_iAttachState = ATTACH_NONE;
		m_pSteer->StopSteeringEffect();
		return true;
	}
	AUnit* target = GetTargetedUnit();
	if (!target)
		return false;
	TVector3 side;
	m_vTargetPosition = GetPositionBehindFence(*m_pSteer, target->GetSteer(), params.GetParam(1).GetFloat(), side);
	m_vTargetPosition.y = target->GetSteer().GetPosition().y;
	side.Multiply(-1.0f);
	m_pSteer->SetFacingDir(side);
	m_iAttachState = ATTACH_FENCE_LEAP;
	m_pSteer->StartSteeringEffect();
	return true;
}

AParam AActiveUnit::FenceShockFall(const AParams& params)
{
	if (!params.GetParam(0).GetBool())
	{
		SetFlags(STATE_FENCE_SHOT, false);
		m_iAttachState = ATTACH_NONE;
		m_pSteer->StopSteeringEffect();
		return true;
	}

	TVector3& direction = m_vEffectVelocity;
	if (HasFlags(STATE_FENCE_SHOT))
	{
		direction.Subtract(m_pSteer->GetPosition());
		direction.y = 0.0f;
		direction.Normalise();
		direction.Multiply(-1.0f);
		if (AUnit* target = GetTargetedUnit())
		{
			// At least 45 degrees away from the line of the fence.
			const float angle = TMath::PI / 180.0f * 45.0f;
			ASteer& fence = target->GetSteer();
			TVector3 up;
			up.CrossProduct(fence.GetFacingDir(), direction);
			const float along = TVector3::DotProduct(fence.GetFacingDir(), direction);
			if (std::fabs(along) > static_cast<float>(std::cos(static_cast<double>(angle))))
			{
				const float turn = along >= 0.0f ? angle : -angle + TMath::PI;
				direction = fence.GetFacingDir();
				direction.RotateY(up.y < 0.0f ? -turn : turn);
			}

			// And away from the side on which it was hit.
			const bool isInFront = m_vAttachOffset.y < 0.0f;
			const float forward = TVector3::DotProduct(m_pSteer->GetFacingDir(), direction);
			if (isInFront && forward >= 0.0f)
			{
				TVector3 mirror = m_pSteer->GetFacingDir();
				mirror.Multiply(-1.0f);
				const float dot = TVector3::DotProduct(mirror, direction * -1.0f);
				mirror.Multiply(dot + dot);
				direction.Add(mirror);
			}
			else if (!isInFront && forward <= 0.0f)
			{
				TVector3 mirror = m_pSteer->GetFacingDir();
				const float dot = TVector3::DotProduct(mirror, direction * -1.0f);
				mirror.Multiply(dot + dot);
				direction.Add(mirror);
			}
		}
		TVector3 facing = direction;
		facing.Multiply(-1.0f);
		m_pSteer->SetFacingDir(facing);
	}
	else
	{
		direction = m_pSteer->GetFacingDir();
		direction.y = 0.0f;
		direction.Normalise();
		direction.Multiply(-1.0f);
	}

	m_vTargetPosition = direction;
	m_vTargetPosition.Multiply(FENCE_FALL_DISTANCE);
	m_vTargetPosition.Add(m_pSteer->GetPosition());
	AParkManager::GetTerrain()->SafeGetHeight(m_vTargetPosition);
	direction.Multiply(FENCE_FALL_SPEED);
	m_iAttachState = ATTACH_FENCE_FALL;
	m_pSteer->StartSteeringEffect();
	m_pSteer->SetLockToGround(false);
	return true;
}

AParam AActiveUnit::FaceSideOnToTarget(const AParams&)
{
	AUnit* target = GetTargetedUnit();
	if (m_pSteer && target)
	{
		const TVector3 direction = GetDirection(m_pSteer->GetPosition(), target->GetSteer().GetPosition());
		TVector3 left;
		TVector3 right;
		left.CrossProduct(direction, TVector3::VEC_NEGY);
		right.CrossProduct(TVector3::VEC_POSY, direction);
		const float rightDot = TVector3::DotProduct(right, m_pSteer->GetFacingDir());
		const float leftDot = TVector3::DotProduct(left, m_pSteer->GetFacingDir());
		m_pSteer->Command_FaceDirection(rightDot < leftDot ? right : left);
	}
	return false;
}

AParam AActiveUnit::SetAvoidanceSteer(const AParams& params)
{
	if (m_pSteer)
		::SetAvoidanceSteer(*m_pSteer, params.GetParam(0).GetBool());
	return true;
}

AParam AActiveUnit::SetAvoidanceWorld(const AParams& params)
{
	if (m_pSteer && m_pSteer->IsA(ACreatureSteer::m_sClass))
		static_cast<ACreatureSteer*>(m_pSteer)->SetNoAvoidanceWorld(!params.GetParam(0).GetBool());
	return true;
}

AParam AActiveUnit::SetMass(const AParams& params)
{
	SetMass(params.GetParam(0).GetFloat());
	return true;
}

AParam AActiveUnit::ScaleDeathRadius(const AParams& params)
{
	SetRadius(m_pSteer->GetCollisionRadius() * params.GetParam(0).GetFloat());
	return true;
}

AParam AActiveUnit::StepBackFromTarget(const AParams& params)
{
	if (!GetTargetedUnit())
		return true;
	TVector3 facing;
	m_pSteer->GetFacingDir(facing);
	facing.Multiply(-1.0f);
	TVector3 position = facing;
	position.Multiply(params.GetParam(0).GetFloat());
	position.Add(m_pSteer->GetPosition());
	const bool isPossible = m_pSteer->Command_SetTargetPoint(position, nullptr);
	if (isPossible)
	{
		m_pSteer->GetFacingDir(facing);
		facing.Multiply(-1.0f);
		m_pSteer->SetFacingDir(facing);
	}
	return isPossible;
}

AParam AActiveUnit::StepBack(const AParams& params)
{
	return StepBackFromTarget(params);
}

AParam AActiveUnit::SetLockFacing(const AParams& params)
{
	AAnimatableObject* object = GetAnimatableObject();
	if (!object)
		return false;
	const bool isLocked = params.GetParam(0).GetBool();
	if (!isLocked)
	{
		TVector3 facing = object->GetFacing();
		m_pSteer->SetFacingDir(facing);
	}
	object->SetFacingLock(isLocked);
	return true;
}

AParam AActiveUnit::SetTransfromFromLocator(const AParams& params)
{
	AAnimatableObject& object = *GetAnimatableObject();
	ALocator* locator = object.GetLocatorSet()->GetLocator(params.GetParam(0).GetString());
	if (!locator)
		return false;
	TVector3 forward;
	TVector3 position;
	locator->GetForwardZ(forward);
	locator->GetTranslate(position);
	forward.y = 0.0f;
	forward.Normalise();
	forward.RotateY(-object.GetRootNodeRotOffset().y);
	m_pSteer->SetFacingDir(forward);
	object.SetFacingDirect(forward);

	TVector3 offset = object.GetRootNodeOffset();
	const float angle = static_cast<float>(std::atan2(static_cast<double>(-forward.x), static_cast<double>(forward.z)));
	offset.RotateY(-angle);
	position.Add(offset);
	if (params.GetParam(1).GetBool())
		AParkManager::GetTerrain()->SafeGetHeight(position);
	m_pSteer->SetPosition(position);
	object.SetTranslateDirect(position);
	const AUnit* selected = AParkManager::GetUnitSelection()->GetSelectedUnit();
	if (selected && selected->GetUID() == GetUID())
		AParkManager::GetUnitSelection()->SetStateUpdatedNeeded();
	return true;
}

AParam AActiveUnit::IsTargetStationary(const AParams&)
{
	AUnit* target = GetTargetedUnit();
	return !target || target->GetSteer().GetSpeed() <= TMath::FLOATEPSILON;
}

AParam AActiveUnit::IsSteerStuck(const AParams&)
{
	return IsDinosaur() && static_cast<AUnitDinosaur*>(this)->GetStuckFlag();
}

AParam AActiveUnit::SetStuckFlag(const AParams& params)
{
	const bool isStuck = params.GetParam(0).GetBool();
	SetStuckFlag(isStuck);
	if (isStuck && IsDinosaur() && HasFlags(STATE_ENRAGED) && HasFlags(STATE_RAMPAGING))
		static_cast<AUnitDinosaur*>(this)->DecreaseRampageTime(MAX_RAMPAGE_TIME);
	return true;
}

AParam AActiveUnit::EnterBuilding(const AParams& params)
{
	AUnit* target = GetTargetedUnit();
	if (!target || !target->IsA(AUnitBuilding::m_sClass))
		return false;
	AUnitBuilding& building = static_cast<AUnitBuilding&>(*target);
	if (building.GetComponent(AVisShelterComponent::m_sClass))
		return false;
	if (params.GetParam(0).GetBool())
		building.UnitEnterBuildingNetwork(*this, static_cast<AInteriorNetworkNames::NetworkTypes>(5), 0);
	return true;
}

AParam AActiveUnit::SeekBuildingEntranceOffset(const AParams& params)
{
	const int index = params.GetParam(0).GetInt32();
	const float distance = m_pBehaviour->GetPassedParams().GetParam(index).GetFloat();
	const TVector3 position = m_vTargetPosition - m_vEffectVelocity * distance; // see AcquireBuilding
	if (m_pSteer->Command_SetTargetPoint(position, &m_vEffectVelocity))
		return true;
	m_pBehaviour->GetPassedParams().SetParam(index, params.GetParam(1).GetFloat() + distance);
	return false;
}

AParam AActiveUnit::IsInBuilding(const AParams&)
{
	return m_pSteer->IsA(ABuildingSteer::m_sClass);
}

AParam AActiveUnit::PlaySound(const AParams& params)
{
	ASoundManager& sounds = *ASoundManager::GetInstance();
	const int sound = params.GetParam(0).GetInt32();
	const int channel = sounds.PlaySound3D(sound, m_pSteer->GetPosition(), 1, 1.0f);
	if (channel < 0)
		return false;
	sounds.SetVolume(channel, params.GetParam(1).GetFloat());
	sounds.SetPitch(channel, jpog::GetGameRandom().GetFloat2() * 0.15f + 1.0f);
	sounds.SetPaused(channel, false);
	if (ASoundManager::IsLoopingSample(sound))
		AddLoopSound(channel);
	return true;
}

AParam AActiveUnit::StopLoopingSound(const AParams& params)
{
	return StopLoopSound(params.GetParam(0).GetInt32());
}

AParam AActiveUnit::PlayDistressedSound(const AParams&)
{
	constexpr int SMALL_SOUNDS[] = {0x4E, 0x4F};
	constexpr int LARGE_SOUNDS[] = {0x50, 0x5C, 0x5D};
	TRandom& random = jpog::GetGameRandom();
	int sound;
	float pitch;
	if (GetTrait(TRAIT_SIZE) <= 5.0f)
	{
		sound = SMALL_SOUNDS[random.GetInt(2)];
		pitch = 0.5f;
	}
	else
	{
		sound = LARGE_SOUNDS[random.GetInt(3)];
		pitch = GetTrait(TRAIT_SIZE) >= 10.0f ? 0.4f : 0.6f;
	}
	ASoundManager& sounds = *ASoundManager::GetInstance();
	const int channel = sounds.PlaySound3D(sound, m_pSteer->GetPosition(), 1, 1.0f);
	if (channel < 0)
		return false;
	sounds.SetVolume(channel, 1.0f);
	sounds.SetPitch(channel, pitch);
	sounds.SetPaused(channel, false);
	return true;
}

AParam AActiveUnit::IsTargetOnLeft(const AParams&)
{
	AUnit* target = GetTargetedUnit();
	if (!target)
		return false;
	const TVector3 direction = GetDirection(m_pSteer->GetPosition(), target->GetSteer().GetPosition());
	TVector3 up;
	up.CrossProduct(m_pSteer->GetFacingDir(), direction);
	return up.y <= 0.0f;
}

AParam AActiveUnit::IsFacingTarget(const AParams&)
{
	const TVector3 direction = GetDirection(m_pSteer->GetPosition(), m_vTargetPosition);
	return TVector3::DotProduct(m_pSteer->GetFacingDir(), direction) >= 0.7f;
}

AParam AActiveUnit::IsFacingTargetUnit(const AParams& params)
{
	AUnit* target = GetTargetedUnit();
	if (!target)
		return false;
	TVector3 direction = target->GetSteer().GetPosition() - m_pSteer->GetPosition();
	const float distanceSq = direction.MagnitudeSq();
	direction.Normalise();
	if (distanceSq < 0.01f)
		return true;
	const float limit = params.NumParams() == 1 ? params.GetParam(0).GetFloat() : 0.9f;
	return limit <= TVector3::DotProduct(m_pSteer->GetFacingDir(), direction);
}

AParam AActiveUnit::IsFacingTargetsFacing(const AParams& params)
{
	AUnit* target = GetTargetedUnit();
	if (!target)
		return false;
	float dot = TVector3::DotProduct(m_pSteer->GetFacingDir(), target->GetSteer().GetFacingDir());
	const float limit = params.NumParams() > 0 ? params.GetParam(0).GetFloat() : 0.7f;
	if (params.NumParams() > 1 && params.GetParam(1).GetBool())
		dot = std::fabs(dot);
	return limit <= dot;
}

AParam AActiveUnit::IsFacingOppositeTargetsFacing(const AParams&)
{
	AUnit* target = GetTargetedUnit();
	return target && TVector3::DotProduct(m_pSteer->GetFacingDir(), target->GetSteer().GetFacingDir()) <= -0.7f;
}

AParam AActiveUnit::SetRandomTimerBetween(const AParams& params)
{
	const float shortest = params.GetParam(1).GetFloat();
	const float range = -shortest + params.GetParam(2).GetFloat();
	const float time = shortest + range * jpog::GetGameRandom().GetFloat();
	m_oTimers.SetTimer(params.GetParam(0).GetInt32(), time);
	return true;
}

AParam AActiveUnit::IsTimerUp(const AParams& params)
{
	return m_oTimers.IsTimerUp(params.GetParam(0).GetInt32());
}

void AActiveUnit::Imp_GetSteeringEffect(float time, TVector3& position, TVector3& facing)
{
	const float amount = time < 1.0f ? time : 0.9999f;
	AAnimatableObject& object = *GetAnimatableObject();
	const THeightField& ground = *AParkManager::GetTerrain()->GetHeightField();
	switch (m_iAttachState)
	{
	case ATTACH_LATCHING: // flies to a place of the target, slower and slower
	{
		AUnit* target = GetTargetedUnit();
		if (!target)
			return;
		m_pLatchLocator->GetTranslate(position);
		TVector3 direction = position;
		direction.Subtract(m_pSteer->GetPosition());
		float& distance = m_vEffectVelocity.x;
		const float newDistance = -(12.0f * time) + distance;
		if (newDistance < 0.0f)
		{
			distance = 0.0f;
			m_iAttachState = ATTACH_LATCHED;
			object.SetUpdateModel(true);
			object.AttachToUnit(static_cast<AVisibleUnit*>(target)->GetAnimatableObject(), m_pLatchLocator, nullptr);
		}
		else
		{
			distance = newDistance;
		}
		direction.Normalise();
		const float part = distance / m_vEffectVelocity.y;
		facing = m_pSteer->GetFacingDir();
		facing.Multiply(part);
		TVector3 forward;
		m_pLatchLocator->GetForward(forward);
		forward.Multiply(-part + 1.0f);
		facing.Add(forward);
		direction.Multiply(-distance);
		position.Add(direction);
		object.SetTranslateDirect(position);

		TTransformObject& transform = *object.GetModelInstance()->GetSequence()->GetTransformObject();
		TQuaternion rotation;
		if (transform.GetMode() == TTransformData::MODE_QUATERNION)
			rotation = transform.GetQuat();
		else if (transform.GetMode() == TTransformData::MODE_EULER)
			rotation.SetFromEulerRollPitchYaw(transform.GetEuler().x, transform.GetEuler().y, transform.GetEuler().z);
		else if (transform.GetMode() == TTransformData::MODE_MATRIX)
			TMatrix44::MatToQuat(rotation, transform.GetMatrix());
		TQuaternion goal;
		m_pLatchLocator->GetQuaternion(goal);
		rotation.Slerp(rotation, goal, 0.1f);
		transform.SetMode(TTransformData::MODE_QUATERNION);
		transform.SetQuat(rotation);
		break;
	}
	case ATTACH_LATCHED:
		object.GetTranslateDirect(position);
		object.GetFacingDirect(facing);
		break;
	case ATTACH_FALLING:
	{
		const TVector3 current = m_pSteer->GetPosition();
		const float height = -current.y + -ground.GetHeight(current.x, current.z);
		float fall;
		if (height > 0.0001f)
		{
			fall = (4.9f * time + 3.0f) * time;
		}
		else
		{
			m_pSteer->StopSteeringEffect();
			m_iAttachState = ATTACH_NONE;
			m_pSteer->SetLockToGround(true);
			m_pSteer->Command_StandStill();
			fall = -height;
		}
		position = m_pSteer->GetPosition();
		position.y = fall + position.y;
		position.Add(m_vEffectVelocity * time);
		facing = m_pSteer->GetFacingDir();
		break;
	}
	case ATTACH_GRABBED:
		object.GetTranslateDirect(position);
		object.GetFacingDirect(facing);
		if (position.x < 5.0f || position.z < 5.0f) // the model isn't placed yet
			position = m_pSteer->GetPosition();
		break;
	case ATTACH_HELD: // in front of the target
	{
		AUnit* target = GetTargetedUnit();
		if (!target)
			return;
		TVector3 goal = target->GetSteer().GetFacingDir();
		goal.Multiply(3.0f);
		goal.Add(target->GetSteer().GetPosition());
		AParkManager::GetTerrain()->SafeGetHeight(goal);
		InterpolatePos(position, m_pSteer->GetPosition(), goal, target->GetSteer().GetFacingDir(), 0.0f, amount);
		facing = m_pSteer->GetFacingDir();
		break;
	}
	case ATTACH_TO_POSITION: // at some distance from the target, facing it
	{
		AUnit* target = GetTargetedUnit();
		if (!target)
			return;
		const float distance = m_pBehaviour->GetPassedParams().GetParam(8).GetFloat();
		const TVector3 direction = GetDirectionTo(*m_pSteer, target->GetSteer());
		InterpolatePos(position, m_pSteer->GetPosition(), target->GetSteer().GetPosition(), direction, distance,
		               amount);
		InterpolateDir(facing, m_pSteer->GetFacingDir(), direction, amount);
		break;
	}
	case ATTACH_VEHICLE: // both turn
	{
		AUnit* target = GetTargetedUnit();
		if (!target)
			return;
		TVector3 direction = GetDirectionTo(*m_pSteer, target->GetSteer());
		InterpolatePos(position, m_pSteer->GetPosition(), target->GetSteer().GetPosition(), direction,
		               m_vEffectVelocity.y, amount);
		InterpolateDir(facing, m_pSteer->GetFacingDir(), direction, amount);
		InterpolateDir(direction, target->GetSteer().GetFacingDir(), direction, amount);
		target->GetSteer().SetFacingDir(direction);
		break;
	}
	case ATTACH_FENCE_LEAP:
	{
		if (!GetTargetedUnit())
			return;
		TVector3 offset = m_vTargetPosition - m_pSteer->GetPosition();
		const float distance = offset.Magnitude();
		if (distance < 0.01f)
		{
			position = m_pSteer->GetPosition();
		}
		else
		{
			offset.Normalise();
			position = offset;
			position.Multiply(distance * amount);
			position.Add(m_pSteer->GetPosition());
		}
		facing = m_pSteer->GetFacingDir();
		break;
	}
	case ATTACH_FENCE_FALL:
	{
		const TVector3 current = m_pSteer->GetPosition();
		InterpolatePos(position, current, m_vTargetPosition, m_vEffectVelocity, 0.0f, amount);
		facing = m_pSteer->GetFacingDir();
		float y = amount * (4.9f * amount + 4.0f) + current.y;
		const float height = -y + -ground.GetHeight(position.x, position.z);
		if (height <= 0.0001f)
		{
			m_pSteer->SetLockToGround(true);
			y = height + y;
		}
		position.y = y;
		TVector3 offset = position;
		offset.Subtract(m_vTargetPosition);
		if (offset.MagnitudeSq() < 0.01f)
		{
			m_pSteer->StopSteeringEffect();
			m_iAttachState = ATTACH_NONE;
			m_pSteer->SetLockToGround(true);
			m_pSteer->Command_StandStill();
		}
		break;
	}
	default:
		break;
	}
}

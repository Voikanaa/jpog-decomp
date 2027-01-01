// The functions that the state machines call for fences.

#include "game/AActiveUnit.h"
#include "game/AConstants.h"
#include "game/ACreatureSteer.h"
#include "game/AParkEventSystem.h"
#include "game/AParkManager.h"
#include "game/AParkStatistics.h"
#include "game/ASecurityManager.h"
#include "game/ASoundManager.h"
#include "game/ASteer.h"
#include "game/ASteerManager.h"
#include "game/AUnitBehaviour.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "game/AUnitTraits.h"
#include "game/AWallManager.h"
#include "game/ParkState.h"
#include "game/UnitLink.h"
#include "ppropertyparser/PPropertyValue.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/strings/TCString.h"

using Toshi::TCString;
using Toshi::TMath;
using Toshi::TRandom;
using Toshi::TVector2;
using Toshi::TVector3;

namespace
{

constexpr int EVENT_FENCE_BROKEN = 0x26;
constexpr auto STATISTIC_FENCES_BROKEN = static_cast<AParkStatistics::StatisticType>(9);
constexpr int SOUND_WARNING = 0x217;
constexpr int SOUND_FENCE_BREAKS = 0x2F1;
constexpr int SOUND_FENCE_HIT = 0x2F2;
constexpr float SMALL_SIZE = 5.0f;

void PlaySoundAt(const TVector3& position, int sound)
{
	ASoundManager& sounds = *ASoundManager::GetInstance();
	const int channel = sounds.PlaySound3D(sound, position, 1, 1.0f);
	if (channel >= 0)
	{
		sounds.SetVolume(channel, 1.0f);
		sounds.SetPitch(channel, jpog::GetGameRandom().GetFloat2() * 0.15f + 1.0f);
		sounds.SetPaused(channel, false);
	}
}

TVector3 GetDirection(const TVector3& from, const TVector3& to)
{
	TVector3 direction = to - from;
	direction.Normalise();
	return direction;
}

// Across the fence, to one of its sides.
TVector3 GetFenceSide(ASteer& fence)
{
	TVector3 side = fence.GetFacingDir();
	side.RotateY(-TMath::HALF_PI);
	return side;
}

bool IsPassable(const TVector3& position, ASteer& steer)
{
	TVector2 point(position.x, position.z);
	return ASteerManager::GetSteerManager()->IsPassable(point, static_cast<ACreatureSteer&>(steer).GetLevel());
}

} // namespace

AParam AActiveUnit::RamFence(const AParams& params)
{
	AUnit* fence = GetTargetedUnit();
	if (!fence)
		return true;
	ASteer& fenceSteer = fence->GetSteer();
	AWallManager& walls = *AParkManager::GetWallManager();
	if (params.GetParam(0).GetBool())
	{
		// Breaks the fence. The unit goes on to the other side.
		walls.BreakWall(*fence, this);
		m_vTargetPosition = GetDirection(m_pSteer->GetPosition(), fenceSteer.GetPosition());
		TVector3 cross;
		cross.CrossProduct(fenceSteer.GetFacingDir(), m_vTargetPosition);
		m_vTargetPosition = fenceSteer.GetFacingDir();
		m_vTargetPosition.RotateY(cross.y < 0.0f ? -TMath::HALF_PI : TMath::HALF_PI);
		m_vTargetPosition.Multiply(params.GetParam(1).GetFloat());
		m_vTargetPosition.Add(fenceSteer.GetPosition());
		AParkManager::GetTerrain()->SafeGetHeight(m_vTargetPosition);
		SetFlags(STATE_FENCE_EXCLUDED, true);
		return true;
	}

	ASoundManager::GetInstance()->PlaySound(SOUND_WARNING);
	AParkManager::GetParkManager()->TriggerFenceBreakPopup();
	TVector3 splash = fenceSteer.GetPosition();
	splash.y = -4.0f + splash.y;
	jpog::CreateFootstepSplash(splash, m_pSteer->GetFacingDir());
	const PPropertyValue fenceType(fence->GetTypeInfo()->GetScreenName());
	const PPropertyValue ownType(GetTypeInfo()->GetScreenName());
	AParkManager::GetParkEventSystem()->AddLocationEvent(EVENT_FENCE_BROKEN, fenceSteer.GetPosition(), ownType,
	                                                     fenceType);
	SendEnclosureEvent("destroy_structure");
	walls.BreakWallSection(fenceSteer.GetPosition(), this);
	SetFlags(STATE_FENCE_EXCLUDED, false);
	AParkManager::GetParkStats()->AccumulateStatistic(STATISTIC_FENCES_BROKEN, 1.0f);
	PlaySoundAt(m_pSteer->GetPosition(), SOUND_FENCE_BREAKS);
	return true;
}

AParam AActiveUnit::DetermineFenceSide(const AParams& params)
{
	AUnit* fence = GetTargetedUnit();
	if (!fence)
		return false;
	ASteer& fenceSteer = fence->GetSteer();
	const float distance = params.GetParam(0).GetFloat();
	const TVector3 direction = GetDirection(fenceSteer.GetPosition(), m_pSteer->GetPosition());
	TVector3 side = GetFenceSide(fenceSteer);
	if (TVector3::DotProduct(side, direction) > 0.0f)
	{
		side.Multiply(distance); // quirk `unit-fence-side`: the other side is then only 1 away
		m_vTargetPosition = fenceSteer.GetPosition();
		m_vTargetPosition.Add(side);
		AParkManager::GetTerrain()->SafeGetHeight(m_vTargetPosition);
		if (m_pSteer->Command_SetTargetPoint(m_vTargetPosition, nullptr))
			return true;
	}
	m_vTargetPosition = fenceSteer.GetPosition();
	m_vTargetPosition.Subtract(side);
	AParkManager::GetTerrain()->SafeGetHeight(m_vTargetPosition);
	return m_pSteer->Command_SetTargetPoint(m_vTargetPosition, nullptr);
}

AParam AActiveUnit::SetFenceExclusion(const AParams& params)
{
	AUnit* fence = GetTargetedUnit();
	if (!fence)
		return false;
	const bool isRemoved = params.GetParam(0).GetBool();
	if (!isRemoved || HasFlags(STATE_FENCE_EXCLUDED))
	{
		SetFlags(STATE_FENCE_EXCLUDED, !isRemoved);
		AParkManager::GetWallManager()->SetFenceExclusionZone(*fence, isRemoved);
	}
	return false;
}

AParam AActiveUnit::SeekFenceOffset(const AParams& params)
{
	AUnit* fence = GetTargetedUnit();
	if (!fence)
		return false;
	ASteer& fenceSteer = fence->GetSteer();
	const TVector3 direction = GetDirection(fenceSteer.GetPosition(), m_pSteer->GetPosition());
	TVector3 side = GetFenceSide(fenceSteer);
	if (TVector3::DotProduct(side, direction) > 0.0f)
		side.Multiply(-1.0f);
	AParams& passed = m_pBehaviour->GetPassedParams();
	const float offset = passed.GetParam(params.GetParam(0).GetInt32()).GetFloat();
	m_vTargetPosition = side;
	m_vTargetPosition.Multiply(offset);
	m_vTargetPosition.Add(fenceSteer.GetPosition());
	AParkManager::GetTerrain()->SafeGetHeight(m_vTargetPosition);
	if (m_pSteer->Command_SetTargetPoint(m_vTargetPosition, nullptr))
		return true;
	// The next time further away.
	passed.SetParam(params.GetParam(0).GetInt32(), params.GetParam(1).GetFloat() + offset);
	return false;
}

AParam AActiveUnit::FaceFence(const AParams&)
{
	AUnit* fence = GetTargetedUnit();
	if (!fence)
		return false;
	ASteer& fenceSteer = fence->GetSteer();
	const TVector3 direction = GetDirection(fenceSteer.GetPosition(), m_pSteer->GetPosition());
	TVector3 side = GetFenceSide(fenceSteer);
	if (TVector3::DotProduct(side, direction) > 0.0f)
		side.Multiply(-1.0f);
	return m_pSteer->Command_FaceDirection(side);
}

AParam AActiveUnit::LeaveFence(const AParams&)
{
	if (!IsDinosaur())
		return false;
	const TVector3 facing = m_pSteer->GetFacingDir();
	TVector3 side;
	side.CrossProduct(facing, TVector3::VEC_NEGY);

	// Straight ahead, or a bit to one of the sides.
	TVector3 position = m_pSteer->GetPosition();
	position.Add(facing * 8.0f);
	position.Add(facing * 10.0f);
	if (IsPassable(position, *m_pSteer))
	{
		m_vTargetPosition = m_pSteer->GetPosition();
		m_vTargetPosition.Add(facing * 3.0f);
		return true;
	}
	position.Add(side * 6.0f);
	if (IsPassable(position, *m_pSteer))
	{
		m_vTargetPosition = m_pSteer->GetPosition();
		m_vTargetPosition.Add(facing * 3.0f);
		m_vTargetPosition.Add(side * 4.0f);
		return true;
	}
	position.Subtract(side * 12.0f);
	if (IsPassable(position, *m_pSteer))
	{
		m_vTargetPosition = m_pSteer->GetPosition();
		m_vTargetPosition.Add(facing * 3.0f);
		m_vTargetPosition.Subtract(side * 4.0f);
		return true;
	}
	return false;
}

AParam AActiveUnit::IsTargetMedFence(const AParams&)
{
	const AUnit* fence = GetTargetedUnit();
	if (!fence)
		return false;
	const TCString type(fence->GetTypeInfo()->GetName());
	return type.Length() > 3 && type.GetString(0)[2] == '2';
}

AParam AActiveUnit::IsFenceElectrified(const AParams&)
{
	AUnit* fence = GetTargetedUnit();
	return fence && IsFenceElectrified(fence);
}

bool AActiveUnit::IsFenceElectrified(AUnit* unit)
{
	AWallUnitNode* wall = AParkManager::GetWallManager()->GetWall(unit);
	return wall && wall->IsElectric();
}

AParam AActiveUnit::CanBreakFence(const AParams& params)
{
	AUnit* fence = GetTargetedUnit();
	if (!fence)
		return false;
	AWallUnitNode* wall = AParkManager::GetWallManager()->GetWall(fence); // the original crashes without one
	if (wall && !wall->IsElectric())
		return true;
	TRandom random;
	const float range = params.GetParam(1).GetFloat() + -params.GetParam(0).GetFloat();
	const float strength = random.GetFloat() * range + params.GetParam(0).GetFloat();
	return strength >= wall->GetHealth();
}

AParam AActiveUnit::DamageFence(const AParams& params)
{
	AUnit* fence = GetTargetedUnit();
	if (!fence)
		return false;
	if (params.GetParam(1).GetBool())
	{
		TVector3 direction = fence->GetSteer().GetPosition() - m_pSteer->GetPosition();
		direction.y = 0.0f;
		direction.Normalise();
		for (const auto& [distance, height] : {std::pair(2.0f, 2.0f), std::pair(3.0f, 1.0f), std::pair(4.0f, 2.0f)})
		{
			TVector3 position = direction;
			position.Multiply(distance);
			position.Add(m_pSteer->GetPosition());
			position.y = -(m_pSteer->GetCollisionRadius() * height) + position.y;
			jpog::CreateSparks(position);
		}
	}
	PlaySoundAt(m_pSteer->GetPosition(), SOUND_FENCE_HIT);

	AWallManager& walls = *AParkManager::GetWallManager();
	AWallUnitNode* wall = walls.GetWall(fence);
	if (!wall)
		return false;
	float damage = params.GetParam(0).GetFloat();
	if (params.GetParam(2).GetBool())
	{
		damage = AConstants::GetFloatConstant(GetTrait(TRAIT_SIZE) > SMALL_SIZE
		                                          ? AConstantTypes::LargeDinoDamageFenceAmount
		                                          : AConstantTypes::SmallDinoDamageFenceAmount);
	}
	wall->DecrHealth(damage);
	if (wall->GetHealth() <= 0.0f)
	{
		wall->SetElectric(false);
		walls.SetRenderBufDirty(static_cast<int>(wall->GetPosition().x), static_cast<int>(wall->GetPosition().z));
	}
	return true;
}

AParam AActiveUnit::AlertFenceJumpBreakout(const AParams&)
{
	TVector2 position;
	position.SetXZFromVector3(m_pSteer->GetPosition());
	AParkManager::GetSecurityManager()->AlertBreakout(position, m_pProxy);
	return true;
}

AParam AActiveUnit::ShockDamage(const AParams&)
{
	const float damage =
	    AConstants::GetFloatConstant(GetTrait(TRAIT_SIZE) > SMALL_SIZE ? AConstantTypes::FenceShockDamageLargeDino
	                                                                   : AConstantTypes::FenceShockDamageSmallDino);
	m_afVars[VAR_HEALTH] = TMath::DecrMinf(m_afVars[VAR_HEALTH], damage, 0.0f);
	if (IsDinosaur())
		static_cast<AUnitDinosaur*>(this)->SetHealthFlash();
	return true;
}

AParam AActiveUnit::CanLandOnOtherFenceSide(const AParams& params)
{
	AUnit* fence = GetTargetedUnit();
	if (!fence)
		return false;
	ASteer& fenceSteer = fence->GetSteer();
	const float distance = params.GetParam(0).GetFloat();
	TVector3 direction = fenceSteer.GetPosition() - m_pSteer->GetPosition();
	direction.y = 0.0f;
	direction.Normalise();
	TVector3 side = GetFenceSide(fenceSteer);
	if (TVector3::DotProduct(side, direction) < 0.0f)
		side.Multiply(-1.0f);
	TVector3 position = fenceSteer.GetPosition();
	position.x = distance * side.x + position.x;
	position.z = distance * side.z + position.z;
	return IsPassable(position, *m_pSteer);
}

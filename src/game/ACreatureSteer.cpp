#include "game/ACreatureSteer.h"

#include "game/AActionPoint.h"
#include "game/AAnimatableObject.h"
#include "game/AFlock.h"
#include "game/AParkManager.h"
#include "game/ASaveData.h"
#include "game/ASteerTraits.h"
#include "game/ATreeManager.h"
#include "game/AUnitManager.h"
#include "game/AVisibleUnit.h"
#include "game/Ground.h"
#include "game/ParkState.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <cmath>
#include <limits>

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TNodeList;
using Toshi::TObject;
using Toshi::TVector2;
using Toshi::TVector3;

JPOG_DEFINE_CLASS_WITH_VERSION(ACreatureSteer, ASteer, 0x10000)

const float ACreatureSteer::scm_fAngleTollerance = static_cast<float>(std::cos(static_cast<double>(0.1f)));
const float ACreatureSteer::scm_fDefaultTargetRange = 15.0f;
const float ACreatureSteer::scm_fSlowCosAngle = 0.2f;
const float ACreatureSteer::scm_fStopSlowCosAngle = 0.9f;
const int ACreatureSteer::scm_iMaxLOD = 0;
const float ACreatureSteer::scm_fConsistantTimeDelta = 1.0f / 30.0f;
const float ACreatureSteer::scm_fSplitTimeDelta = 1.0f / 30.0f;
const float ACreatureSteer::scm_fMinTimeDelta = 0.0001f;

namespace
{

constexpr unsigned char BLOCKED = 0xFB; // cells from here on; see ASteerManager
constexpr unsigned char SOLID = 0xFD;
constexpr unsigned int MAX_WAY = 10; // the number of cells to plan ahead

// From the direction of the unit to another one, in radians.
float GetAngle(const TVector2& from, const TVector2& to)
{
	return static_cast<float>(std::atan2(static_cast<double>(to.x * from.y + -(to.y * from.x)),
	                                     static_cast<double>(TVector2::DotProduct(to, from))));
}

// `value` moves to `target` by at most `step`.
float Approach(float value, float target, float step)
{
	return value < target ? std::min(value + step, target) : std::max(value + -step, target);
}

} // namespace

ACreatureSteer::ACreatureSteer()
    : m_eVehicleType(static_cast<ASteerType>(0)), m_fPathStraightening(0.0f), m_fPlanStraightening(0.5f),
      m_fFieldWeight(3.0f), m_fTurnSpeedDampener(0.0f), m_fMinTurnRate(0.0f), m_uiLevel(0), m_eDetail(DETAIL_LOW),
      m_pTraits(nullptr), m_oVelocity(TVector3::VEC_ZERO), m_uiFlags(0), m_uiObstructFlags(0)
{
}

ACreatureSteer::~ACreatureSteer()
{
	DiscardCurrentPath();
}

bool ACreatureSteer::Serialise(ASaveData& data, AUnit&, int)
{
	data.PutValue("Pos", GetPosition());
	data.PutValue("Dir", GetFacingDir());
	return true;
}

bool ACreatureSteer::Deserialise(ASaveData& data, AUnit& unit, int lod)
{
	TVector3 position;
	TVector3 facing;
	data.GetValue("Pos", position);
	data.GetValue("Dir", facing);
	ValidateLOD(lod);
	SetOwner(unit);
	Imp_Create(*unit.GetUnitSteerTraits(), position, lod);
	Imp_SetFacing(facing);
	return true;
}

void ACreatureSteer::PostDeserialiseLink()
{
}

ASteer::ASteerType ACreatureSteer::GetVehicleType()
{
	return m_eVehicleType;
}

void ACreatureSteer::SetVehicleType(ASteerType type)
{
	m_eVehicleType = type;
}

void ACreatureSteer::SetPosition(TVector3& position)
{
	m_oLastPosition = position;
	m_oPosition = position;
}

void ACreatureSteer::GetPosition(TVector3& position)
{
	position = m_oPosition;
}

TVector3 ACreatureSteer::GetPosition()
{
	return m_oPosition;
}

void ACreatureSteer::GetFacingDir(TVector3& direction)
{
	direction = m_oFacing.GetVector3XZ();
}

TVector3 ACreatureSteer::GetFacingDir()
{
	return m_oFacing.GetVector3XZ();
}

void ACreatureSteer::GetVelocity(TVector3& velocity)
{
	velocity = (m_oFacing * m_fSpeed).GetVector3XZ();
}

TVector3 ACreatureSteer::GetVelocity()
{
	TVector3 velocity;
	GetVelocity(velocity);
	return velocity;
}

void ACreatureSteer::GetMovementDir(TVector3& direction)
{
	direction = m_oFacing.GetVector3XZ();
}

TVector3 ACreatureSteer::GetMovementDir()
{
	return m_oFacing.GetVector3XZ();
}

float ACreatureSteer::GetSpeed()
{
	return m_fSpeed;
}

const ASteerTraits& ACreatureSteer::GetTraits()
{
	return *m_pTraits;
}

float ACreatureSteer::GetSpeedRatio()
{
	if (m_pTraits->m_fMaxSpeed < TMath::FLOATEPSILON)
		return 0.0f;
	return GetEffectiveSpeed() / m_pTraits->m_fMaxSpeed;
}

float ACreatureSteer::GetAngularVelocity()
{
	return m_fTurnSpeed;
}

float ACreatureSteer::GetSpeedFromModifier(float modifier)
{
	return modifier * m_pTraits->m_fMaxSpeed;
}

bool ACreatureSteer::IsAvoidanceSteer()
{
	return !IsFlags(FLAG_NO_AVOIDANCE_STEER);
}

void ACreatureSteer::SetSpeed(float speed)
{
	m_fDesiredSpeed = speed;
	m_fSpeed = speed;
}

void ACreatureSteer::SetDesiredSpeed(float speed)
{
	m_fDesiredSpeed = speed;
}

void ACreatureSteer::SetFacingDir(TVector3& direction)
{
	Imp_SetFacing(direction);
}

unsigned char ACreatureSteer::GetObstructFlags()
{
	return m_uiObstructFlags;
}

void ACreatureSteer::ValidatePosition(const TVector3&, const TVector3&)
{
}

void ACreatureSteer::ToggleSteerLOG()
{
}

void ACreatureSteer::ClearCreaturePaths(const TVector3& centre, float range)
{
	constexpr unsigned int MAX_UNITS = 60;
	unsigned int count = 0;
	const AProxUnit* units =
	    AUnitManager::GetUnitManager()->VicinityHashCompare(centre, range, count, false, MAX_UNITS, false, nullptr);
	for (unsigned int i = 0; i < count; ++i)
	{
		AUnit* unit = units[i].m_pUnit;
		if (unit && !unit->IsDying() && unit->GetSteer().IsA(m_sClass))
			static_cast<ACreatureSteer&>(unit->GetSteer()).DiscardCurrentPath();
	}
}

void ACreatureSteer::SetSteerProcessing(bool isOn)
{
	SetFlagsConditionally(FLAG_NO_PROCESSING, !isOn);
}

float ACreatureSteer::GetNHRMin() const
{
	return m_fMinTurnRate;
}

void ACreatureSteer::SetNHRMin(float rate)
{
	m_fMinTurnRate = rate;
}

float ACreatureSteer::GetTurnSpeedDampener() const
{
	return m_fTurnSpeedDampener;
}

void ACreatureSteer::SetTurnSpeedDampener(float dampener)
{
	m_fTurnSpeedDampener = dampener;
}

float ACreatureSteer::GetFieldWeight() const
{
	return m_fFieldWeight;
}

void ACreatureSteer::SetFieldWeight(float weight)
{
	m_fFieldWeight = weight;
}

float ACreatureSteer::GetPlanStaightening() const
{
	return m_fPlanStraightening;
}

void ACreatureSteer::SetPlanStaightening(float straightening)
{
	m_fPlanStraightening = straightening;
}

float ACreatureSteer::GetPathStraightening() const
{
	return m_fPathStraightening;
}

void ACreatureSteer::SetPathStraightening(float straightening)
{
	m_fPathStraightening = straightening;
}

void ACreatureSteer::SetNoAvoidanceWorld(bool isOff)
{
	SetFlagsConditionally(FLAG_NO_AVOIDANCE_WORLD, isOff);
}

void ACreatureSteer::SetNoAvoidanceSteer(bool isOff)
{
	SetFlagsConditionally(FLAG_NO_AVOIDANCE_STEER, isOff);
}

unsigned int ACreatureSteer::GetLevel() const
{
	return m_uiLevel;
}

void ACreatureSteer::SetLevel(unsigned int level)
{
	m_uiLevel = level;
}

float ACreatureSteer::GetRadius()
{
	switch (static_cast<int>(m_eVehicleType))
	{
	case 0:
		return m_pTraits->m_fRadius;
	case 1:
		return m_pTraits->m_fRadius + m_pTraits->m_fHalfRadius;
	default:
		return 0.0f;
	}
}

float ACreatureSteer::GetEffectiveSpeed()
{
	return std::sqrt(TVector3::DotProduct(m_oVelocity, m_oVelocity));
}

float ACreatureSteer::GetMaxSpeed()
{
	return m_pTraits->m_fMaxSpeed * GetSpeedModifier();
}

TVector3& ACreatureSteer::GetTargetPosition()
{
	return m_oTarget;
}

void ACreatureSteer::SetAngularSpeed(float)
{
	m_fTurnSpeed = 0.0f;
}

void ACreatureSteer::PredictFuturePosition(float time, TVector3& position)
{
	TVector2::AddXZ(position, m_oPosition, m_oFacing * (time * m_fSpeed));
}

bool ACreatureSteer::CollisionOccured(AUnit&, TVector3&, bool&)
{
	return true;
}

void ACreatureSteer::DiscardCurrentPath()
{
	// Without a manager there never was a way.
	if (!m_oPath.IsEmpty())
		ASteerManager::GetSteerManager()->DiscardPath(&m_oPath);
}

bool ACreatureSteer::GetSteerStuck() const
{
	return IsFlags(FLAG_STUCK);
}

void ACreatureSteer::ClearSteerStuck()
{
	ClearFlags(FLAG_STUCK);
}

void ACreatureSteer::SetSteerStuck()
{
	if (IsFlags(FLAG_STUCK))
		return;
	GetParentUnit().SetUnitStuck(true);
	SetFlags(FLAG_STUCK);
}

void ACreatureSteer::SetFlagsConditionally(unsigned int flags, bool isSet)
{
	if (isSet)
		m_uiFlags |= flags;
	else
		m_uiFlags &= ~flags;
}

bool ACreatureSteer::IsFlags(unsigned int flags) const
{
	return (flags & m_uiFlags) != 0;
}

void ACreatureSteer::ClearFlags(unsigned int flags)
{
	m_uiFlags &= ~flags;
}

void ACreatureSteer::SetFlags(unsigned int flags)
{
	m_uiFlags |= flags;
}

bool ACreatureSteer::Imp_Create(ASteer& other, int)
{
	m_eCommand = COMMAND_STAND;
	m_fAvoidDistance = scm_fDefaultTargetRange;
	SetFlags(FLAG_CREATED | FLAG_ARRIVED);
	if (other.IsA(m_sClass))
	{
		const auto& creature = static_cast<ACreatureSteer&>(other);
		m_oLastPosition = creature.m_oLastPosition;
		m_oPosition = creature.m_oPosition;
		m_oFacing = creature.m_oFacing;
		m_oDesiredFacing = creature.m_oDesiredFacing;
		m_fSpeed = creature.m_fSpeed;
		m_fTurnSpeed = creature.m_fTurnSpeed;
		m_fDesiredSpeed = creature.m_fDesiredSpeed;
		m_fMaxTurnRate = creature.m_fMaxTurnRate;
		m_fTimeLeft = creature.m_fTimeLeft;
		m_oLastTarget = creature.m_oLastTarget;
		m_pTraits = creature.m_pTraits; // the original forgets them and would crash
		return true;
	}

	m_oLastPosition = other.GetPosition();
	m_oPosition = m_oLastPosition;
	m_oDesiredFacing.SetXZFromVector3(other.GetFacingDir());
	m_oFacing = m_oDesiredFacing;
	m_fSpeed = other.GetSpeed();
	m_fTurnSpeed = 0.0f;
	m_fDesiredSpeed = 0.0f;
	m_fTimeLeft = 0.0f;
	m_pTraits = &other.GetTraits();
	m_fMaxTurnRate = m_pTraits->m_fMaxTurnRate;
	jpog::PutOnGround(m_oPosition);
	return true;
}

bool ACreatureSteer::Imp_Create(const ASteerTraits& traits, const TVector3& position, int)
{
	m_eCommand = COMMAND_STAND;
	m_fAvoidDistance = scm_fDefaultTargetRange;
	SetFlags(FLAG_CREATED | FLAG_ARRIVED);
	m_oLastPosition = position;
	m_oPosition = position;
	m_oFacing.Set(0.0f, 1.0f);
	m_oDesiredFacing.Set(0.0f, 1.0f);
	m_fSpeed = 0.0f;
	m_fTurnSpeed = 0.0f;
	m_fDesiredSpeed = 0.0f;
	m_fTimeLeft = 0.0f;
	m_fMaxTurnRate = traits.m_fMaxTurnRate;
	m_oLastTarget.Set(std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest());
	m_pTraits = &traits;
	return true;
}

void ACreatureSteer::Imp_Draw()
{
}

void ACreatureSteer::Imp_ChangedLOD(int)
{
}

int ACreatureSteer::Imp_GetMaxLOD() const
{
	return scm_iMaxLOD;
}

float ACreatureSteer::Imp_GetCollisionRadius()
{
	return GetRadius();
}

void ACreatureSteer::Imp_ClearTarget()
{
	SetFlags(FLAG_ARRIVED);
}

bool ACreatureSteer::Imp_SetPosition(const TVector3& position)
{
	DiscardCurrentPath();
	m_oPosition = position;
	m_oLastPosition = position;
	return true;
}

void ACreatureSteer::Imp_SetFacing(const TVector3& facing)
{
	m_oFacing.SetXZFromVector3(facing);
	m_oDesiredFacing = m_oFacing;
}

void ACreatureSteer::Imp_StartSteeringEffect()
{
	SetFlags(FLAG_STEERING_EFFECT);
}

void ACreatureSteer::Imp_StopSteeringEffect()
{
	ClearFlags(FLAG_STEERING_EFFECT);
}

void ACreatureSteer::Imp_SetLockToGround(bool isLocked)
{
	SetFlagsConditionally(FLAG_NOT_ON_GROUND, !isLocked);
}

bool ACreatureSteer::Imp_HasArrived() const
{
	return IsFlags(FLAG_ARRIVED);
}

void ACreatureSteer::ResetCommandFlags()
{
	ClearFlags(FLAG_EXACT | FLAG_FOLLOWING | FLAG_HAS_FACING | FLAG_ARRIVED);
}

bool ACreatureSteer::SetSeekPoint(const TVector3& target, const TVector3*)
{
	if (!IsFlags(FLAG_NO_AVOIDANCE_WORLD))
	{
		TVector2 position(target.x, target.z);
		if (!ASteerManager::GetSteerManager()->IsPassable(position, m_uiLevel))
			return false;
	}
	m_oTarget = target;
	ClearFlags(FLAG_ARRIVED);
	return true;
}

bool ACreatureSteer::Imp_Command_SetTargetPoint(const TVector3& target, const TVector3* facing)
{
	if (!IsFlags(FLAG_CREATED) || !SetSeekPoint(target, facing))
		return false;
	ResetCommandFlags();
	if (facing)
	{
		m_oTargetFacing = *facing;
		SetFlags(FLAG_HAS_FACING);
	}
	m_eCommand = COMMAND_SEEK_POINT;
	return true;
}

bool ACreatureSteer::Imp_Command_WanderPathfindingSpecific()
{
	constexpr float RANGE = 60.0f;
	ResetCommandFlags();
	TVector2 target;
	if (!ASteerManager::GetSteerManager()->GetRandomRangePoint(target, m_oPosition, RANGE, m_uiLevel, false))
	{
		m_eCommand = COMMAND_STAND;
		return false;
	}
	m_oTarget = target.GetVector3XZ();
	m_eCommand = COMMAND_WANDER;
	return true;
}

// Quirk `steer-wander-lines`: chooses a place, but ProcessTick doesn't go there: this command isn't finished in the
// original.
bool ACreatureSteer::Imp_Command_WanderLines()
{
	constexpr float MIN_DISTANCE = 12.0f;
	constexpr float MAX_DISTANCE = 20.0f;
	ResetCommandFlags();
	const float angle = jpog::GetGameRandom().GetFloat() * TMath::PI * 2.0f;
	TVector3 target = GetFacingDir();
	target.RotateY(angle);
	target.Multiply(jpog::GetGameRandom().GetFloat() * (-MIN_DISTANCE + MAX_DISTANCE) + MIN_DISTANCE);
	target.Add(m_oPosition);
	if (!SetSeekPoint(target, nullptr))
		return false;
	m_eCommand = COMMAND_WANDER_LINES;
	return true;
}

bool ACreatureSteer::Imp_Command_SeekRandomly()
{
	return false;
}

bool ACreatureSteer::Imp_Command_StandStill()
{
	m_eCommand = COMMAND_STAND;
	ResetCommandFlags();
	return true;
}

bool ACreatureSteer::Imp_Command_None()
{
	ResetCommandFlags();
	m_eCommand = COMMAND_NONE;
	Imp_ClearTarget();
	return true;
}

bool ACreatureSteer::Imp_Command_SetTargetUnit(AUnit& unit, bool hasFacing, bool isFollowing, bool isExact)
{
	if (!SetSeekPoint(unit.GetSteer().GetPosition(), nullptr))
		return false;
	m_pTarget = jpog::GetUnitProxy(unit);
	m_eCommand = COMMAND_SEEK_UNIT;
	ResetCommandFlags();
	SetFlagsConditionally(FLAG_HAS_FACING, hasFacing);
	SetFlagsConditionally(FLAG_FOLLOWING, isFollowing);
	SetFlagsConditionally(FLAG_EXACT, isExact);
	return true;
}

bool ACreatureSteer::Imp_Command_SetAvoidUnit(AUnit& unit, float distance, bool isFollowing)
{
	if (distance < 0.0f)
		return false;
	// It keeps the place where it flees to if it avoids the same unit already.
	const AUnit* last = AUnit::GetUnitFromProxy(m_pTarget);
	if (m_eCommand != COMMAND_AVOID_UNIT || (last && last != &unit))
		m_oTarget = unit.GetSteer().GetPosition();
	m_pTarget = jpog::GetUnitProxy(unit);
	m_eCommand = COMMAND_AVOID_UNIT;
	ResetCommandFlags();
	m_fAvoidDistance = distance;
	SetFlagsConditionally(FLAG_FOLLOWING, isFollowing);
	return true;
}

bool ACreatureSteer::Imp_Command_MaintainDistance(AUnit&, float)
{
	return false;
}

// As WanderLines: ProcessTick doesn't go there.
bool ACreatureSteer::Imp_Command_SeekActionPoint(const AUnit& unit, const AActionPoint& point, bool)
{
	m_pTarget = jpog::GetUnitProxy(unit);
	m_pActionPoint = &point;
	m_eCommand = COMMAND_SEEK_ACTION_POINT;
	ResetCommandFlags();
	SetFlags(FLAG_EXACT);
	m_oTarget = const_cast<AUnit&>(unit).GetSteer().GetPosition();
	m_oTarget.Add(point.GetRelativePos());
	return SetSeekPoint(m_oTarget, nullptr);
}

bool ACreatureSteer::Imp_Command_SeekDrive(unsigned char)
{
	return false;
}

bool ACreatureSteer::Imp_Command_FaceDirection(const TVector3& direction)
{
	m_eCommand = COMMAND_FACE;
	ResetCommandFlags();
	m_oTargetFacing.Set(direction.x, 0.0f, direction.z);
	m_oTargetFacing.Normalise();
	return true;
}

bool ACreatureSteer::Imp_Command_SetPushed(const TVector3& velocity, float acceleration)
{
	m_eCommand = COMMAND_PUSHED;
	ResetCommandFlags();
	TVector3 direction(velocity.x, 0.0f, velocity.z);
	const float speed = direction.Magnitude();
	direction.Normalise();
	static_cast<AVisibleUnit&>(GetParentUnit()).GetAnimatableObject()->SetFacingLock(true);
	Imp_SetFacing(direction);
	SetSpeed(speed);
	m_fPushAcceleration = acceleration;
	return true;
}

bool ACreatureSteer::Imp_Update(float time)
{
	if (!IsFlags(FLAG_CREATED))
		return false;
	if (IsFlags(FLAG_NO_PROCESSING))
		return true;
	m_oLastPosition = m_oPosition;
	ProcessTick(time);
	if (time != 0.0f)
	{
		m_oVelocity = m_oPosition - m_oLastPosition;
		m_oVelocity.Multiply(1.0f / time);
	}
	return true;
}

bool ACreatureSteer::SetTimeQuantum(float& time, float& step)
{
	const float consistant = scm_fConsistantTimeDelta;
	bool isStep = true;
	if (time > consistant && time < scm_fSplitTimeDelta + consistant)
	{
		step = time * 0.5f; // two equal ones
	}
	else if (time >= consistant)
	{
		step = consistant;
	}
	else
	{
		isStep = time >= scm_fMinTimeDelta;
		step = isStep ? time : 0.0f;
	}
	time = -step + time;
	return isStep;
}

void ACreatureSteer::ProcessTick(float time)
{
	ClearFlags(FLAG_SPEED_LIMIT | FLAG_TURNING);
	// The original has a random direction here if the command doesn't give one.
	TVector3 direction = m_oDesiredFacing.GetVector3XZ();
	GetCommandDir(direction, time);
	m_oDesiredFacing.SetXZFromVector3(direction);
	const float maxSpeed = GetMaxSpeed();
	m_fDesiredSpeed = IsFlags(FLAG_SPEED_LIMIT) ? m_fSpeedLimit : maxSpeed;
	m_fTimeLeft = m_fTimeLeft + time;

	AUnit& unit = GetParentUnit();
	if (IsFlags(FLAG_STEERING_EFFECT))
	{
		TVector3 position = m_oPosition;
		TVector3 facing = m_oFacing.GetVector3XZ();
		unit.GetSteeringEffect(time, position, facing);
		m_oPosition = position;
		m_fDesiredSpeed = 0.0f;
		m_fSpeed = 0.0f;
		m_oFacing.SetXZFromVector3(facing);
		m_oFacing.Normalise();
		m_oDesiredFacing = m_oFacing;
		m_fTimeLeft = 0.0f;
		return;
	}

	// There also is a level in between, which is never used.
	m_eDetail = DETAIL_HIGH;
	if (unit.IsActiveUnit() && !jpog::IsModelRendered(*static_cast<AVisibleUnit&>(unit).GetAnimatableObject()))
		m_eDetail = DETAIL_LOW;

	if (m_eDetail == DETAIL_LOW)
	{
		m_fSpeed = m_fDesiredSpeed;
		m_oFacing = m_oDesiredFacing;
		m_oFacing.Normalise();
		TVector2::AddXZ(m_oPosition, m_oPosition, m_oFacing * (m_fDesiredSpeed * time));
		m_fTimeLeft = 0.0f;
	}
	else
	{
		float step = 0.0f;
		while (SetTimeQuantum(m_fTimeLeft, step))
		{
			// It turns so fast that it can still stop in the right direction.
			const float deceleration = m_pTraits->m_fDeceleration;
			const float angle = -GetAngle(m_oDesiredFacing, m_oFacing);
			const bool isLeft = angle < 0.0f;
			const float squared = angle * (isLeft ? -2.0f * deceleration : deceleration + deceleration);
			float turnSpeed = m_fMaxTurnRate * m_fMaxTurnRate < squared ? m_fMaxTurnRate : std::sqrt(squared);
			if (isLeft)
				turnSpeed = -turnSpeed;
			const bool isFaster = isLeft ? m_fTurnSpeed >= turnSpeed : m_fTurnSpeed <= turnSpeed;
			const bool isOtherWay = isLeft ? m_fTurnSpeed > 0.0f : m_fTurnSpeed < 0.0f;
			const float rate = isFaster && !isOtherWay ? m_pTraits->m_fAcceleration : deceleration;
			m_fTurnSpeed = Approach(m_fTurnSpeed, turnSpeed, step * rate);
			m_fSpeed = Approach(m_fSpeed, m_fDesiredSpeed, m_pTraits->m_fMaxForce / m_pTraits->m_fMass * step);

			m_oFacing.Rotate(m_fTurnSpeed * step);
			m_oFacing.Normalise();
			TVector2::AddXZ(m_oPosition, m_oPosition, m_oFacing * (m_fSpeed * step));
		}
		constexpr unsigned int MAX_COLLISIONS = 8;
		DynamicObjectCollision(step, MAX_COLLISIONS);

		// Large ones shake the trees that they walk past.
		constexpr float MIN_STRENGTH = 0.05f;
		constexpr float MAX_STRENGTH = 0.2f;
		constexpr int TREE_CELL = 8;
		const float strength = GetSpeed() * (m_pTraits->m_fMass * 0.00025f) * 0.04f;
		if (strength > MIN_STRENGTH)
		{
			const TVector3 position = GetPosition();
			const auto x = static_cast<int>(position.x);
			const auto z = static_cast<int>(position.z);
			const auto radius = static_cast<int>(m_pTraits->m_fRadius);
			const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
			const auto toCell = [](int value) { return value - (value & (TREE_CELL - 1)); };
			for (int treeX = toCell(x - radius); treeX <= x + radius; treeX += TREE_CELL)
				for (int treeZ = toCell(z - radius); treeZ <= z + radius; treeZ += TREE_CELL)
					if (terrain.IsTree(treeX, treeZ))
						AParkManager::GetTreeManager()->ApplyAnimation(treeX, treeZ, ATreeManager::TREEANIMATION_UNIT,
						                                               std::min(strength, MAX_STRENGTH), GetPosition(),
						                                               GetFacingDir(), 3.0f);
		}
	}

	if (!IsFlags(FLAG_NO_AVOIDANCE_WORLD))
		HardAvoidWorld(*ASteerManager::GetSteerManager(), time);
	if (!IsFlags(FLAG_NOT_ON_GROUND))
		jpog::PutOnGround(m_oPosition);
}

void ACreatureSteer::GetCommandDir(TVector3& direction, float time)
{
	switch (m_eCommand)
	{
	case COMMAND_STAND:
		ProcessStationary(direction);
		return;
	case COMMAND_AVOID_UNIT:
		ProcessAvoidUnit(direction, time);
		return;
	case COMMAND_PUSHED:
		ProcessPushed(direction, time);
		return;
	case COMMAND_SEEK_UNIT:
		ProcessSeekUnit(direction, time);
		break;
	case COMMAND_FACE:
		ProcessFaceDirection(direction);
		break;
	case COMMAND_SEEK_POINT:
	case COMMAND_WANDER:
	{
		TVector2 target(m_oTarget.x, m_oTarget.z);
		const bool hasArrived = ProcessSeekPoint(target, direction, time);
		if (hasArrived && (m_eCommand == COMMAND_WANDER || !IsFlags(FLAG_FOLLOWING)))
		{
			m_eCommand = COMMAND_STAND;
			SetFlags(FLAG_ARRIVED);
		}
		break;
	}
	default:
		break;
	}
	if (m_eDetail == DETAIL_HIGH) // that of the last tick
		GetFlockImpulses(direction);
}

bool ACreatureSteer::ProcessSeekPoint(TVector2& target, TVector3& direction, float)
{
	ASteerManager& manager = *ASteerManager::GetSteerManager();
	TVector2 position(m_oPosition.x, m_oPosition.z);
	TVector2 start = position; // of the way
	const float cellX = position.x * manager.GetOOLandScale();
	const float cellZ = position.y * manager.GetOOLandScale();
	const int lastX = static_cast<int>(manager.GetLandSizeX()) - 1;
	const int lastZ = static_cast<int>(manager.GetLandSizeZ()) - 1;
	int x = TMath::FloorToInt(cellX);
	int z = TMath::FloorToInt(cellZ);
	TMath::Clip(x, 0, lastX);
	TMath::Clip(z, 0, lastZ);
	bool isBlocked = manager.GetBytePassability(x, z, m_uiLevel) >= BLOCKED;
	if (isBlocked)
	{
		// At the edge of a cell, the next one may be free: the closest one first, then the other one, then both.
		const float partX = cellX - static_cast<float>(x);
		const float partZ = cellZ - static_cast<float>(z);
		const int sideX = partX > 0.5f ? 1 : -1;
		const int sideZ = partZ > 0.5f ? 1 : -1;
		const bool isCloserInZ = (partZ > partX) == (partZ > -partX + 1.0f);
		const int neighbours[3][2] = {
		    {isCloserInZ ? 0 : sideX, isCloserInZ ? sideZ : 0},
		    {isCloserInZ ? sideX : 0, isCloserInZ ? 0 : sideZ},
		    {sideX, sideZ},
		};
		for (const auto& neighbour : neighbours)
		{
			int nextX = x + neighbour[0];
			int nextZ = z + neighbour[1];
			TMath::Clip(nextX, 0, lastX);
			TMath::Clip(nextZ, 0, lastZ);
			if (manager.GetBytePassability(nextX, nextZ, m_uiLevel) < BLOCKED)
			{
				start += TVector2(static_cast<float>(neighbour[0]) * manager.GetLandScale(),
				                  static_cast<float>(neighbour[1]) * manager.GetLandScale());
				isBlocked = false;
				break;
			}
		}
	}

	TVector2 way(0.0f, 0.0f); // the original leaves it unset if the unit is stuck
	if (!isBlocked)
	{
		bool isFound = false;
		if (m_oLastTarget.IsEqual(target))
			isFound = ComputeTarget(way, position, true);
		else
			m_oLastTarget = target;

		// If the unit is at the end of the way already, that way turned too much: tries again with other weights.
		unsigned int length = MAX_WAY;
		for (const float weight : {1.0f, 2.0f, 4.0f})
		{
			if (isFound || length == 0)
				break;
			DiscardCurrentPath();
			unsigned int newLength = 0;
			manager.AStar(&m_oPath, &start, &target, length, m_uiLevel, m_oFacing, m_fPathStraightening * weight,
			              m_fFieldWeight, newLength);
			isFound = ComputeTarget(way, position, false);
			length = std::min(length, newLength);
		}
		if (!isFound)
		{
			// In the last cell: straight to the target.
			way = target - position;
			way.Normalise();
		}
	}
	else if (!ComputeTarget(way, position, false))
	{
		// It is inside of something: to the closest cell that is free.
		DiscardCurrentPath();
		if (!manager.BredthFirst(&m_oPath, &position, MAX_WAY, m_uiLevel))
			return false;
		unsigned short targetX = 0;
		unsigned short targetZ = 0;
		GetTargetCoordinates(targetX, targetZ);
		if (BresCheckConnected(x, z, targetX, targetZ))
			ComputeTarget(way, position, false);
		else
			SetSteerStuck();
	}

	const bool hasArrived = SetSpeedStates(IsFlags(FLAG_FOLLOWING), m_pTraits->m_fArrival > 0.0f);
	const float turn = GetAngle(m_oFacing, way) / TMath::PI;
	float treeTurn;
	float treeWeight;
	ComputeTreeImpulses(treeTurn, treeWeight, turn);
	const float newTurn = treeTurn * treeWeight + (-treeWeight + 1.0f) * turn;
	direction = m_oFacing.GetVector3XZ();
	direction.RotateY(newTurn * TMath::PI);
	ModifyTurningForSpeed(newTurn);
	if (m_fMinTurnRate != 0.0f)
	{
		const float ratio = GetEffectiveSpeed() / GetMaxSpeed();
		m_fMaxTurnRate = m_pTraits->m_fMaxTurnRate * ratio + (-ratio + 1.0f) * m_fMinTurnRate;
	}
	return hasArrived;
}

bool ACreatureSteer::ProcessSeekUnit(TVector3& direction, float time)
{
	AUnit* unit = AUnit::GetUnitFromProxy(m_pTarget);
	if (!unit)
	{
		m_eCommand = COMMAND_STAND;
		return false;
	}
	const TVector3 position = unit->GetSteer().GetPosition();
	TVector2 target(position.x, position.z);
	if (!ProcessSeekPoint(target, direction, time) || IsFlags(FLAG_FOLLOWING))
		return false;
	m_eCommand = COMMAND_STAND;
	SetFlags(FLAG_ARRIVED);
	return true;
}

bool ACreatureSteer::ProcessStationary(TVector3& direction)
{
	SetFlags(FLAG_SPEED_LIMIT | FLAG_ARRIVED);
	direction = GetFacingDir();
	m_fSpeedLimit = 0.0f;
	return false;
}

bool ACreatureSteer::ProcessAvoidUnit(TVector3& direction, float time)
{
	AUnit* unit = AUnit::GetUnitFromProxy(m_pTarget);
	if (!unit)
	{
		m_eCommand = COMMAND_STAND;
		return true;
	}
	const TVector3 unitPosition = unit->GetSteer().GetPosition();
	TVector3 away = m_oPosition - unitPosition;
	away.y = 0.0f;
	const float distanceSq = away.MagnitudeSq();
	away.Multiply(1.0f / std::sqrt(distanceSq));
	if (m_fAvoidDistance * m_fAvoidDistance < distanceSq)
	{
		// Far enough: looks at it.
		away.Negate();
		direction = away;
		SetFlags(FLAG_TURNING | FLAG_ARRIVED);
		if (IsFlags(FLAG_FOLLOWING))
			return ProcessStationary(direction);
		m_eCommand = COMMAND_STAND;
		return true;
	}

	// Tries another place at each tick, and goes to the best one.
	TVector2 enemy(unitPosition.x, unitPosition.z);
	TVector2 awayXZ(away.x, away.z);
	TVector2 target(m_oTarget.x, m_oTarget.z);
	const float weight = WeighAvoidPosition(target, enemy, awayXZ);
	direction = away;
	TVector2 other = target; // the original leaves it unset
	ASteerManager::GetSteerManager()->GetRandomPoint(other, m_uiLevel, false);
	if (WeighAvoidPosition(other, enemy, awayXZ) > weight)
		target = other;
	m_oTarget = target.GetVector3XZ();
	ProcessSeekPoint(target, direction, time);
	return true;
}

bool ACreatureSteer::ProcessFaceDirection(TVector3& direction)
{
	const TVector3 facing = GetFacingDir();
	const bool isDone = TVector3::DotProduct(m_oTargetFacing, facing) > scm_fAngleTollerance;
	m_fSpeedLimit = 0.0f;
	SetFlags(FLAG_SPEED_LIMIT | (isDone ? FLAG_ARRIVED : FLAG_TURNING));
	direction = isDone ? facing : m_oTargetFacing;
	return true;
}

bool ACreatureSteer::ProcessPushed(TVector3& direction, float time)
{
	direction = m_oFacing.GetVector3XZ();
	float speed = m_fPushAcceleration * time + m_fSpeed;
	if (speed < TMath::FLOATEPSILON)
	{
		speed = 0.0f;
		SetFlags(FLAG_ARRIVED);
		m_eCommand = COMMAND_STAND;
		// The model stays locked, as in the original.
		static_cast<AVisibleUnit&>(GetParentUnit()).GetAnimatableObject()->SetFacingLock(true);
		Imp_SetFacing(direction);
		ClearFlags(FLAG_NO_AVOIDANCE_STEER);
	}
	SetSpeed(speed);
	return true;
}

float ACreatureSteer::WeighAvoidPosition(TVector2& position, TVector2& enemy, TVector2&)
{
	ASteerManager& manager = *ASteerManager::GetSteerManager();
	TVector2 start(m_oPosition.x, m_oPosition.z);
	TNodeList<APathElement> way;
	unsigned int length = 0;
	manager.AStar(&way, &start, &position, MAX_WAY, m_uiLevel, m_oFacing, m_fPathStraightening, m_fFieldWeight, length);

	// How close the way there comes to the enemy.
	const float rangeSq = m_fAvoidDistance * m_fAvoidDistance;
	float closestSq = rangeSq;
	if (way.IsEmpty())
		closestSq = std::min(closestSq, TVector2::DistanceSq(position, start));
	for (const APathElement* element = way.Begin(); element != way.End(); element = element->Next())
	{
		TVector2 place;
		manager.PFToPos_Offset(place, m_uiLevel, element->m_sX, element->m_sZ);
		closestSq = std::min(closestSq, TVector2::DistanceSq(enemy, place));
	}
	manager.DiscardPath(&way);
	const float scale = 1.0f / rangeSq;
	return std::min(TVector2::DistanceSq(position, enemy) * scale, 1.0f) * (scale * closestSq);
}

float ACreatureSteer::ModifyTurningForSpeed(float turn)
{
	constexpr float CREEP_SPEED = 0.1f;
	const float amount = std::fabs(turn);
	if (m_fTurnSpeedDampener <= 0.0f || amount == 0.0f)
		return GetMaxSpeed();
	if (amount > 0.5f)
	{
		m_fSpeedLimit = CREEP_SPEED; // it has to turn back
	}
	else
	{
		const float speed = IsFlags(FLAG_SPEED_LIMIT) ? m_fSpeedLimit : GetMaxSpeed();
		m_fSpeedLimit = speed * (-((amount + amount) * m_fTurnSpeedDampener) + 1.0f);
	}
	SetFlags(FLAG_SPEED_LIMIT);
	return m_fSpeedLimit;
}

// Mixes in where the herd is and where it goes. Always returns false.
bool ACreatureSteer::GetFlockImpulses(TVector3& direction)
{
	constexpr float LOCAL_WEIGHT = 4.0f;
	constexpr float ALIGNMENT_WEIGHT = 0.2f;
	constexpr float CENTRE_WEIGHT = 0.3f;
	AUnit& unit = GetParentUnit();
	if (unit.IsDying() || unit.IsUnitDead())
		return false;
	AFlock* flock = unit.GetFlock();
	const AUnit* alpha = flock ? flock->GetAlphaUnit() : nullptr;
	if (!alpha || alpha->GetUID() == unit.GetUID())
		return false;
	// The original doesn't look at the class of the steer.
	ASteer& alphaSteer = const_cast<AUnit*>(alpha)->GetSteer();
	if (alphaSteer.IsA(m_sClass) && static_cast<ACreatureSteer&>(alphaSteer).m_eCommand == COMMAND_STAND)
		return false;
	TVector3 local;
	if (!unit.WantFlockImpulse() || !flock->CalcLocalParams(unit, local))
		return false;

	const auto mixIn = [&](const TVector3& impulse, float weight)
	{
		direction.Add(impulse * weight);
		direction.Multiply(1.0f / (weight + 1.0f));
	};
	mixIn(local, LOCAL_WEIGHT);
	mixIn(flock->GetAlignmentDir(), ALIGNMENT_WEIGHT);
	TVector3 toCentre = flock->GetCentreMass() - GetPosition();
	toCentre.Normalise();
	mixIn(toCentre, CENTRE_WEIGHT);
	ClearFlags(FLAG_SPEED_LIMIT | FLAG_ARRIVED);
	return false;
}

// Not used in the original.
void ACreatureSteer::InterpolateDir(TVector2& result, const TVector2& from, const TVector2& to, float part)
{
	constexpr float MIN_ANGLE = 0.00001f;
	float turn = 0.0f;
	const float cosine = TVector2::DotProduct(to, from);
	if (cosine < 1.0f)
	{
		const float angle = TMath::ACos(cosine);
		if (std::fabs(angle) >= MIN_ANGLE)
		{
			turn = angle * std::min(part, 1.0f);
			if (TVector2::CrossProduct(from, to) > 0.0f)
				turn = -turn;
		}
	}
	result = from;
	result.Rotate(turn);
}

bool ACreatureSteer::SetSpeedStates(bool isFollowing, bool isSlowing)
{
	const TVector2 way(-m_oPosition.x + m_oTarget.x, -m_oPosition.z + m_oTarget.z);
	const float distanceSq = TVector2::DotProduct(way, way);
	const float arrival = m_pTraits->m_fArrival;
	if (distanceSq >= arrival * arrival)
		return false;
	if (distanceSq < m_pTraits->m_fGoalToleranceSquared)
	{
		if (!isFollowing)
			SetSpeed(0.0f);
		return true;
	}
	if (isSlowing)
	{
		const float maxSpeed = GetMaxSpeed();
		const float speed = std::sqrt(distanceSq) / arrival * maxSpeed;
		if (speed <= maxSpeed)
		{
			m_fSpeedLimit = speed;
			SetFlags(FLAG_SPEED_LIMIT);
		}
	}
	return false;
}

bool ACreatureSteer::ComputeTarget(TVector2& direction, TVector2& position, bool isChecking)
{
	constexpr int MAX_CELLS = 10;
	constexpr int MAX_BEHIND = 4;
	constexpr float MIN_RANGE = 12.0f;
	constexpr float RANGE_PER_RADIUS = 3.5f;
	const float radius = GetRadius();
	const float radiusSq = radius * radius;
	const bool isStraightening = m_fPathStraightening != 0.0f;
	ASteerManager& manager = *ASteerManager::GetSteerManager();

	// To the next cells of the way.
	TVector2 ways[MAX_CELLS];
	int count = 0;
	int index = 0;
	bool isFirst = true;
	for (APathElement* element = m_oPath.Begin(); element != m_oPath.End(); element = element->Next(), ++index)
	{
		if (element->m_bIsShortcut)
			continue;
		TVector2 place;
		manager.PFToPos_Offset(place, m_uiLevel, element->m_sX, element->m_sZ);
		const float distanceSq = TVector2::DistanceSq(place, position);
		const TVector2 way(-position.x + place.x, -position.y + place.y);
		const bool isBehind = isChecking && TVector2::DotProduct(way, m_oFacing) <= 0.0f;
		if (!isStraightening)
		{
			if (radiusSq >= distanceSq || isBehind)
			{
				element->m_bIsShortcut = 1;
				continue;
			}
			direction = way;
			direction.Normalise();
			return true;
		}

		if (isFirst)
		{
			isFirst = false;
			const float range = std::max(MIN_RANGE, radius * RANGE_PER_RADIUS);
			if (distanceSq > range * range)
				break; // it has left the way
			if (isBehind && index < MAX_BEHIND)
			{
				element->m_bIsShortcut = 1;
				continue;
			}
		}
		if (radiusSq >= distanceSq)
		{
			element->m_bIsShortcut = 1;
			continue;
		}
		ways[count++] = way;
		if (count == MAX_CELLS)
			break;
	}
	if (count == 0)
		return false;

	// The last one that is almost in the same direction as those before it.
	direction = ways[0];
	direction.Multiply(1.0f / std::sqrt(TVector2::DotProduct(direction, direction)));
	for (int i = 1; i < count; ++i)
	{
		TVector2 next = ways[i];
		next.Normalise();
		float deviation = 0.0f;
		for (int j = 0; j < i; ++j)
			deviation = TVector2::CrossProduct(next, ways[j]) + deviation;
		if (std::fabs(deviation) < m_fPathStraightening)
			direction = next;
	}
	return true;
}

bool ACreatureSteer::BresCheckConnected(int startX, int startZ, int endX, int endZ)
{
	const ASteerManager& manager = *ASteerManager::GetSteerManager();
	const int stepX = endX - startX < 0 ? -1 : 1;
	const int stepZ = endZ - startZ < 0 ? -1 : 1;
	const int sizeX = TMath::Abs(endX - startX);
	const int sizeZ = TMath::Abs(endZ - startZ);
	const bool isAlongX = sizeX > sizeZ;
	const int size = isAlongX ? sizeX : sizeZ;
	const auto isSolid = [&](int x, int z) { return manager.GetBytePassability(x, z, m_uiLevel) >= SOLID; };
	int error = 0;
	bool hasTurned = false; // stays set, as in the original
	int x = startX;
	int z = startZ;
	for (int i = 0; i < size; ++i)
	{
		error += isAlongX ? sizeZ : sizeX;
		if (error > size)
		{
			error -= size;
			hasTurned = true;
			(isAlongX ? z : x) += isAlongX ? stepZ : stepX;
		}
		(isAlongX ? x : z) += isAlongX ? stepX : stepZ;
		if (isSolid(x, z) || (hasTurned && isSolid(x - stepX, z) && isSolid(x, z - stepZ)))
			return false;
	}
	return true;
}

bool ACreatureSteer::GetTargetCoordinates(unsigned short& x, unsigned short& z)
{
	if (m_oPath.IsEmpty())
		return false;
	const APathElement* last = m_oPath.Last();
	x = static_cast<unsigned short>(last->m_sX);
	z = static_cast<unsigned short>(last->m_sZ);
	return true;
}

bool ACreatureSteer::IsPathObstructed(ASteerManager& manager, unsigned int startX, unsigned int startZ,
                                      unsigned int endX, unsigned int endZ, int& x, int& z)
{
	const int stepX = endX > startX ? 1 : -1;
	const int stepZ = endZ > startZ ? 1 : -1;
	const int sizeX = TMath::Abs(static_cast<int>(endX) - static_cast<int>(startX));
	const int sizeZ = TMath::Abs(static_cast<int>(endZ) - static_cast<int>(startZ));
	const bool isAlongX = sizeX >= sizeZ;
	const int size = isAlongX ? sizeX : sizeZ;
	int error = size / 2;
	int nextX = static_cast<int>(startX);
	int nextZ = static_cast<int>(startZ);
	x = nextX;
	z = nextZ;
	for (int i = 0; i <= size + 1; ++i) // also the cell behind the end
	{
		if (!manager.IsPassable(nextX, nextZ, m_uiLevel, SOLID))
			return true;
		x = nextX;
		z = nextZ;
		error += isAlongX ? sizeZ : sizeX;
		if (error >= size)
		{
			error -= size;
			(isAlongX ? nextZ : nextX) += isAlongX ? stepZ : stepX;
		}
		(isAlongX ? nextX : nextZ) += isAlongX ? stepX : stepZ;
	}
	return false;
}

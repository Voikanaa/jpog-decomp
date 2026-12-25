#include "game/AAirSteer.h"

#include "game/AActiveUnit.h"
#include "game/AParkManager.h"
#include "game/ASaveData.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitHelicopter.h"
#include "game/AUnitManager.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/strings/TCStringPool.h"
#include "toshi/render/DefineClass.h"
#include "toshi/terrain/THeightField.h"

#include <algorithm>
#include <cmath>
#include <limits>

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TSystem;
using Toshi::TVector2;
using Toshi::TVector3;

JPOG_DEFINE_NO_STATICS(AAirSteer)
JPOG_DEFINE_CLASS_COMMON_WITH_VERSION(AAirSteer, ASteer, 0x20000)

TObject* AAirSteer::CreateObject()
{
	return nullptr;
}

TObject* AAirSteer::CreateObjectInPlace(void*)
{
	return nullptr;
}

namespace
{

constexpr float NO_TIME_OUT = -1.0f;
constexpr float NO_COLLISION = -1.0f;

// The next speed on the way to a target in `distance`: it doesn't go further than there in `time`.
float GetArrivalSpeed(float distance, float arrivalDistance, float maxSpeed, float time)
{
	constexpr float MIN_SPEED = 0.5f;
	const float speed = distance / arrivalDistance * maxSpeed + MIN_SPEED;
	return distance < speed * time ? distance / time : speed;
}

} // namespace

AAirSteer::AAirSteer()
    : m_oForce(TVector3::VEC_ZERO), m_oRotationForce(TVector3::VEC_ZERO), m_oRotationVelocity(TVector3::VEC_ZERO),
      m_oPosition(TVector3::VEC_ZERO), m_oFacing(TVector3::VEC_POSX), m_oVelocity(TVector3::VEC_ZERO),
      m_oMovementDir(TVector3::VEC_ZERO), m_oActualTranslateControl(TVector2::VEC_ZERO), m_fMaxForceForwards(0.0f),
      m_fMaxForceRight(0.0f), m_fMaxForceUp(0.0f), m_fMaxForceDown(0.0f), m_fMaxAccelPosRot(0.0f),
      m_fMaxAccelNegRot(0.0f), m_fRotationalDamping(0.0f), m_fElevateArrivalUp(0.0f), m_fElevateArrivalDown(0.0f),
      m_fMaxSpeedUp(0.0f), m_fMaxSpeedDown(0.0f), m_fAreaSide(0.0f), m_fAreaFront(0.0f), m_fAreaTop(0.0f),
      m_fDragSide(0.0f), m_fDragFront(0.0f), m_fDragTop(0.0f), m_iNumNearUnits(0), m_fHashRadius(30.0f),
      m_bHandleArrival(false), m_oArrivalTarget(TVector3::VEC_ZERO), m_fArrivalDist(0.0f), m_bArrivalComplete(false),
      m_bHandleRotationArrival(false), m_oRotationArrivalTarget(TVector2::VEC_ZERO), m_fRotationArrivalDist(0.0f),
      m_bHardCollisions(false), m_bNearUnitsUpdated(false), m_fControlFactor(1.0f),
      m_pTornadoClass(TClass::Find("AUnitTornado", &AActiveUnit::m_sClass)), m_fArrivalTimeOut(NO_TIME_OUT),
      m_fArrivalTime(0.0f)
{
}

AAirSteer::~AAirSteer() = default;

bool AAirSteer::Serialise(ASaveData& data, AUnit& unit, int lod)
{
	ASteer::Serialise(data, unit, lod);
	data.StartSubSection("AAirSteer");
	data.PutValue("ForceAccum", m_oForce);
	data.PutValue("RotationAccum", m_oRotationForce);
	data.PutValue("RotationalVelocity", m_oRotationVelocity);
	data.PutValue("Position", m_oPosition);
	data.PutValue("Facing", m_oFacing);
	data.PutValue("Velocity", m_oVelocity);
	data.PutValue("MovementDir", m_oMovementDir);
	data.PutValue("ActualTranslateControl", m_oActualTranslateControl);
	data.PutValue("MaxForceForwards", m_fMaxForceForwards);
	data.PutValue("MaxForceRight", m_fMaxForceRight);
	data.PutValue("MaxForceUp", m_fMaxForceUp);
	data.PutValue("MaxForceDown", m_fMaxForceDown);
	data.PutValue("MaxAccelPosRot", m_fMaxAccelPosRot);
	data.PutValue("MaxAccelNegRot", m_fMaxAccelNegRot);
	data.PutValue("ElevateArrivalUp", m_fElevateArrivalUp);
	data.PutValue("ElevateArrivalDown", m_fElevateArrivalDown);
	data.PutValue("HashRadius", m_fHashRadius);
	data.PutValue("HandleArrival", m_bHandleArrival);
	data.PutValue("ArrivalTarget", m_oArrivalTarget);
	data.PutValue("ArrivalDist", m_fArrivalDist);
	data.PutValue("ArrivalComplete", m_bArrivalComplete);
	data.PutValue("HandleRotationalArrival", m_bHandleRotationArrival);
	data.PutValue("RotationArrivalTarget", m_oRotationArrivalTarget);
	data.PutValue("RotationArrivalDist", m_fRotationArrivalDist);
	data.PutValue("HardCollisions", m_bHardCollisions);
	data.PutValue("ArrivalTimeOut", m_fArrivalTimeOut);
	data.PutValue("ArrivalTimeOutAccum", m_fArrivalTime);
	data.EndSubSection("AAirSteer");
	return true;
}

bool AAirSteer::Deserialise(ASaveData& data, AUnit& unit, int lod)
{
	ASteer::Deserialise(data, unit, lod);
	Imp_Create(*unit.GetUnitSteerTraits(), TVector3::VEC_ZERO, lod);
	data.StartSubSection("AAirSteer");
	data.GetValue("ForceAccum", m_oForce);
	data.GetValue("RotationAccum", m_oRotationForce);
	data.GetValue("RotationalVelocity", m_oRotationVelocity);
	data.GetValue("Position", m_oPosition);
	data.GetValue("Facing", m_oFacing);
	data.GetValue("Velocity", m_oVelocity);
	data.GetValue("MovementDir", m_oMovementDir);
	data.GetValue("ActualTranslateControl", m_oActualTranslateControl);
	// Those of the unit's file count.
	for (const char* name : {"MaxForceForwards", "MaxForceRight", "MaxForceUp", "MaxForceDown", "MaxAccelPosRot",
	                         "MaxAccelNegRot", "ElevateArrivalUp", "ElevateArrivalDown"})
	{
		float ignored = 0.0f;
		data.GetValue(name, ignored);
	}
	m_iNumNearUnits = 0;
	data.GetValue("HashRadius", m_fHashRadius);
	m_oTraits = *unit.GetUnitSteerTraits();
	data.GetValue("HandleArrival", m_bHandleArrival);
	data.GetValue("ArrivalTarget", m_oArrivalTarget);
	data.GetValue("ArrivalDist", m_fArrivalDist);
	data.GetValue("ArrivalComplete", m_bArrivalComplete);
	data.GetValue("HandleRotationalArrival", m_bHandleRotationArrival);
	data.GetValue("RotationArrivalTarget", m_oRotationArrivalTarget);
	data.GetValue("RotationArrivalDist", m_fRotationArrivalDist);
	data.GetValue("HardCollisions", m_bHardCollisions);
	m_bNearUnitsUpdated = false;
	m_fControlFactor = 0.0f;
	if (data.GetClassVersionMajor(m_sClass) >= 2)
	{
		data.GetValue("ArrivalTimeOut", m_fArrivalTimeOut);
		data.GetValue("ArrivalTimeOutAccum", m_fArrivalTime);
	}
	data.EndSubSection("AAirSteer");
	return true;
}

void AAirSteer::SetPosition(TVector3& position)
{
	m_oPosition = position;
}

void AAirSteer::GetPosition(TVector3& position)
{
	position = m_oPosition;
}

TVector3 AAirSteer::GetPosition()
{
	return m_oPosition;
}

void AAirSteer::GetFacingDir(TVector3& direction)
{
	direction = m_oFacing;
}

TVector3 AAirSteer::GetFacingDir()
{
	return m_oFacing;
}

void AAirSteer::GetVelocity(TVector3& velocity)
{
	velocity = m_oVelocity;
}

TVector3 AAirSteer::GetVelocity()
{
	return m_oVelocity;
}

void AAirSteer::GetMovementDir(TVector3& direction)
{
	direction = m_oMovementDir;
}

TVector3 AAirSteer::GetMovementDir()
{
	return m_oMovementDir;
}

float AAirSteer::GetSpeed()
{
	return m_oVelocity.Magnitude();
}

const ASteerTraits& AAirSteer::GetTraits()
{
	return m_oTraits;
}

float AAirSteer::GetSpeedRatio()
{
	return 1.0f;
}

float AAirSteer::GetAngularVelocity()
{
	return 0.0f;
}

bool AAirSteer::SetSeekOffset(float)
{
	return false;
}

float AAirSteer::GetSpeedFromModifier(float)
{
	return GetSpeed();
}

void AAirSteer::SetSpeed(float)
{
}

void AAirSteer::SetDesiredSpeed(float)
{
}

void AAirSteer::SetFacingDir(TVector3& direction)
{
	m_oFacing = direction;
}

bool AAirSteer::SeekConstant()
{
	return false;
}

void AAirSteer::StopMovement()
{
	m_oVelocity = TVector3::VEC_ZERO;
	m_oForce = TVector3::VEC_ZERO;
	m_oRotationForce = TVector3::VEC_ZERO;
	m_oRotationVelocity = TVector3::VEC_ZERO;
	m_bHandleRotationArrival = false;
	m_bHandleArrival = false;
	m_fArrivalTimeOut = NO_TIME_OUT;
	m_fArrivalTime = 0.0f;
}

bool AAirSteer::Imp_Update(float)
{
	m_bNearUnitsUpdated = false;
	return true;
}

bool AAirSteer::Imp_Command_SetTargetPoint(const TVector3&, const TVector3*)
{
	return false;
}

bool AAirSteer::Imp_Command_WanderPathfindingSpecific()
{
	return false;
}

bool AAirSteer::Imp_Command_WanderLines()
{
	return false;
}

bool AAirSteer::Imp_Command_SeekRandomly()
{
	return false;
}

bool AAirSteer::Imp_Command_StandStill()
{
	return false;
}

bool AAirSteer::Imp_Command_None()
{
	return false;
}

bool AAirSteer::Imp_Command_SetTargetUnit(AUnit&, bool, bool, bool)
{
	return false;
}

bool AAirSteer::Imp_Command_SetAvoidUnit(AUnit&, float, bool)
{
	return false;
}

bool AAirSteer::Imp_Command_MaintainDistance(AUnit&, float)
{
	return false;
}

bool AAirSteer::Imp_Command_SeekActionPoint(const AUnit&, const AActionPoint&, bool)
{
	return false;
}

bool AAirSteer::Imp_Command_SeekDrive(unsigned char)
{
	return false;
}

bool AAirSteer::Imp_Command_FaceDirection(const TVector3&)
{
	return false;
}

void AAirSteer::Imp_Draw()
{
}

void AAirSteer::Imp_ChangedLOD(int)
{
}

float AAirSteer::Imp_GetCollisionRadius()
{
	return m_oTraits.m_fRadius;
}

void AAirSteer::Imp_ClearTarget()
{
}

bool AAirSteer::Imp_SetPosition(const TVector3& position)
{
	m_oPosition = position;
	return true;
}

bool AAirSteer::Imp_Create(ASteer&, int)
{
	return false;
}

bool AAirSteer::Imp_Create(const ASteerTraits& traits, const TVector3& position, int)
{
	m_oTraits = traits;
	TVector3 start = position;
	SetPosition(start);

	AUnit& unit = GetParentUnit();
	const auto load = [&](float& value, const char* name)
	{ unit.GetTypeInfo()->GetUnitAttribute(value, name, "UnitSpecific"); };
	load(m_fMaxForceForwards, "MaxForceForwards");
	load(m_fMaxForceRight, "MaxForceRight");
	load(m_fMaxForceUp, "MaxForceUp");
	load(m_fMaxForceDown, "MaxForceDown");
	load(m_fMaxAccelPosRot, "MaxAccelPosRot");
	load(m_fMaxAccelNegRot, "MaxAccelNegRot");
	load(m_fRotationalDamping, "RotationalDamping");
	load(m_fElevateArrivalUp, "ElevateArrivalDistUp");
	load(m_fElevateArrivalDown, "ElevateArrivalDistDown");
	load(m_fMaxSpeedUp, "MaxSpeedUp");
	load(m_fMaxSpeedDown, "MaxSpeedDown");
	load(m_fAreaSide, "CrossSectionalArea_Side");
	load(m_fAreaFront, "CrossSectionalArea_Front");
	load(m_fAreaTop, "CrossSectionalArea_Top");
	load(m_fDragSide, "DragCoeff_Side");
	load(m_fDragFront, "DragCoeff_Front");
	load(m_fDragTop, "DragCoeff_Top");
	static_cast<AVisibleUnit&>(unit).SetHashing(true);
	return true;
}

void AAirSteer::Imp_SetFacing(const TVector3& facing)
{
	m_oFacing = facing;
}

int AAirSteer::Imp_GetMaxLOD() const
{
	return 0;
}

void AAirSteer::Imp_StartSteeringEffect()
{
}

void AAirSteer::Imp_StopSteeringEffect()
{
}

bool AAirSteer::Imp_SetSpeedModifier(float)
{
	return true;
}

float AAirSteer::GetMaxSpeed()
{
	return GetTraits().m_fMaxSpeed * GetSpeedModifier();
}

void AAirSteer::SetHardCollisions(bool isOn)
{
	m_bHardCollisions = isOn;
}

bool AAirSteer::ArrivalComplete()
{
	return m_bArrivalComplete;
}

void AAirSteer::AttachArrival(const TVector3& target, float distance)
{
	constexpr float MIN_DISTANCE = 0.01f;
	constexpr float TIME_OUT = 15.0f;
	m_oArrivalTarget = target;
	ClipCoordsToMap(m_oArrivalTarget.x, m_oArrivalTarget.z);
	m_bHandleArrival = true;
	m_fArrivalTimeOut = TIME_OUT;
	m_fArrivalTime = 0.0f;
	m_fArrivalDist = std::max(distance, MIN_DISTANCE);
}

void AAirSteer::RemoveArrival()
{
	m_fArrivalTimeOut = NO_TIME_OUT;
	m_fArrivalTime = 0.0f;
	m_bHandleArrival = false;
	m_bArrivalComplete = false;
}

void AAirSteer::AttachRotationArrival(const TVector3& direction, float distance)
{
	constexpr float MIN_DISTANCE = 0.001f;
	m_oRotationArrivalTarget.SetXZFromVector3(direction);
	m_bHandleRotationArrival = true;
	m_fRotationArrivalDist = std::max(distance, MIN_DISTANCE);
}

void AAirSteer::DetachRotationArrival(float speed)
{
	m_bHandleRotationArrival = false;
	if (m_oRotationVelocity.Magnitude() < speed)
		m_oRotationVelocity = TVector3::VEC_ZERO;
}

void AAirSteer::ApplyForce(const TVector3& force)
{
	m_oForce.Add(force);
}

void AAirSteer::ApplyRotation(float yaw, float pitch, float roll)
{
	m_oRotationForce.Add(TVector3(yaw, pitch, roll));
}

void AAirSteer::UpdateForces(float time)
{
	m_bArrivalComplete = false;
	const TVector3 ownForce = GetRelativeToVehicle(m_oForce); // before the drag
	const TVector3 speed = GetRelativeToVehicle(GetVelocity());
	const float dragRight = CalcAirResistance(speed.x, m_fDragSide, m_fAreaSide);
	const float dragForwards = CalcAirResistance(speed.z, m_fDragFront, m_fAreaFront);
	ApplyForce(GetRelativeToWorld(TVector3(dragRight, 0.0f, dragForwards)));

	float maxTurn = GetTraits().m_fMaxTurnRate;
	m_oRotationForce.x = m_oRotationForce.x * m_fMaxAccelPosRot;
	const float turn = m_oRotationVelocity.x;
	ApplyRotation(TMath::Sign(turn) * -m_fRotationalDamping * turn * turn, 0.0f, 0.0f);
	UpdateVelocity(time);

	// Not faster than the unit can.
	TVector2 velocity(m_oVelocity.x, m_oVelocity.z);
	const float magnitude = velocity.Magnitude();
	if (magnitude > GetMaxSpeed() && magnitude > TMath::FLOATEPSILON)
	{
		velocity.Multiply(GetMaxSpeed() / magnitude);
		m_oVelocity.x = velocity.x;
		m_oVelocity.z = velocity.y;
	}
	TMath::Clip(m_oVelocity.y, -m_fMaxSpeedUp * GetSpeedModifier(), GetSpeedModifier() * m_fMaxSpeedDown);
	if (!m_bHandleArrival)
	{
		constexpr float MIN_SPEED = 0.2f;
		for (float* value : {&m_oVelocity.x, &m_oVelocity.z, &m_oVelocity.y})
			if (std::fabs(*value) < MIN_SPEED)
				*value = 0.0f;
	}

	float turnSpeed = m_oRotationVelocity.Magnitude();
	if (m_bHandleRotationArrival)
	{
		const TVector2 facing(m_oFacing.x, m_oFacing.z);
		const float cosine = TVector2::DotProduct(m_oRotationArrivalTarget, facing);
		const float sine = -TVector2::CrossProduct(facing, m_oRotationArrivalTarget);
		const auto angle = static_cast<float>(std::atan2(static_cast<double>(sine), static_cast<double>(cosine)));
		maxTurn = std::min(2.0f * m_fMaxAccelPosRot * std::fabs(angle), maxTurn);
	}
	if (turnSpeed > 0.0f && turnSpeed > maxTurn)
	{
		m_oRotationVelocity.Multiply(maxTurn / turnSpeed);
		turnSpeed = maxTurn;
	}
	constexpr float MIN_TURN_SPEED = 0.01f;
	if (std::fabs(turnSpeed) < MIN_TURN_SPEED)
		m_oRotationVelocity = TVector3::VEC_ZERO;

	m_oActualTranslateControl.Set(ownForce.x / m_fMaxForceRight, ownForce.z / m_fMaxForceForwards);
	float control = 1.0f;
	const auto getWay = [&]
	{
		const TVector3 position = GetPosition();
		return TVector2(-position.x + m_oArrivalTarget.x, -position.z + m_oArrivalTarget.z);
	};
	const auto getHeight = [&] { return std::fabs(-GetPosition().y + m_oArrivalTarget.y); };
	const TVector2 way = m_bHandleArrival ? getWay() : TVector2::VEC_ZERO;
	const float distance = way.Magnitude();
	if (m_bHandleArrival && distance < m_fArrivalDist)
	{
		constexpr float MIN_SPEED = 0.5f;
		constexpr float MAX_DEVIATION = 0.05f; // from the target
		velocity.Set(m_oVelocity.x, m_oVelocity.z);
		float currentSpeed = velocity.Magnitude();
		control = distance / m_fArrivalDist;
		if (distance < MAX_DEVIATION)
		{
			velocity = TVector2::VEC_ZERO;
		}
		else
		{
			// Slower and more and more in the direction of the target.
			currentSpeed = std::max(currentSpeed, MIN_SPEED);
			const float newSpeed = GetArrivalSpeed(distance, m_fArrivalDist, GetMaxSpeed(), time);
			if (currentSpeed > newSpeed)
			{
				velocity.Multiply(newSpeed / currentSpeed);
				currentSpeed = newSpeed;
			}
			TVector2 straight = way;
			straight.Divide(distance);
			straight.Multiply(currentSpeed);
			float part = distance / m_fArrivalDist;
			TMath::Clip(part, 0.0f, 1.0f);
			velocity = straight * (-part + 1.0f) + velocity * part;
		}
		m_oVelocity.x = velocity.x;
		m_oVelocity.z = velocity.y;

		const float height = getHeight();
		const float maxRise =
		    height < MAX_DEVIATION ? 0.0f : GetArrivalSpeed(height, m_fArrivalDist, GetMaxSpeed() * 0.5f, time);
		if (m_oVelocity.y > maxRise)
			m_oVelocity.y = maxRise;
		else if (m_oVelocity.y < -maxRise)
			m_oVelocity.y = -maxRise;

		if (UpdatePosition(time))
		{
			m_fArrivalTime = 0.0f;
		}
		else if (m_fArrivalTimeOut > 0.0f)
		{
			if (m_fArrivalTime + time >= m_fArrivalTimeOut)
			{
				m_fArrivalTimeOut = NO_TIME_OUT;
				m_fArrivalTime = 0.0f;
				m_oPosition = m_oArrivalTarget;
				m_bArrivalComplete = true;
				StopMovement();
			}
			else
			{
				m_fArrivalTime = m_fArrivalTime + time;
			}
		}
		if (getWay().Magnitude() < MAX_DEVIATION && getHeight() < MAX_DEVIATION)
		{
			m_fArrivalTimeOut = NO_TIME_OUT;
			m_fArrivalTime = 0.0f;
			m_bArrivalComplete = true;
		}
	}
	else
	{
		UpdatePosition(time);
	}
	m_fControlFactor = TMath::LERP(m_fControlFactor, control, time);
	m_oActualTranslateControl.x = m_oActualTranslateControl.x * m_fControlFactor;
	m_oActualTranslateControl.y = m_fControlFactor * m_oActualTranslateControl.y;
}

void AAirSteer::UpdateVelocity(float time)
{
	TVector3 acceleration = m_oForce;
	acceleration.Divide(GetTraits().m_fMass);
	m_oVelocity.Add(acceleration * time);
	m_oRotationVelocity.Add(m_oRotationForce * time);
	m_oRotationForce = TVector3::VEC_ZERO;
	m_oForce = TVector3::VEC_ZERO;
}

bool AAirSteer::UpdatePosition(float time)
{
	TVector3 position = m_oPosition;
	position.Add(m_oVelocity * time);
	bool hasHit = false;
	if (m_bHardCollisions)
	{
		UpdateProxUnits(m_fHashRadius, false);
		const AUnit& unit = GetParentUnit();
		const int priority = GetCollisionPriority(&GetParentUnit());
		const float radius = GetRadius();
		const auto getCentre = [](const AAirSteer& steer, const TVector3& place)
		{ return TVector3(place.x, (steer.GetMaxHeight() + steer.GetMinHeight()) / 2.0f + place.y, place.z); };
		const TVector3 centre = getCentre(*this, position);
		for (int i = 0; i < m_iNumNearUnits; ++i)
		{
			AUnit* other = AUnit::GetUnitFromProxy(m_aNearUnits[i].m_pUnit);
			if (!other)
				continue;
			const int otherPriority = GetCollisionPriority(other);
			if (priority < otherPriority || (priority == otherPriority && unit.GetUID() >= other->GetUID()))
				continue;

			ASteer& otherSteer = other->GetSteer();
			const TVector3 otherPosition = otherSteer.GetPosition();
			if (m_pTornadoClass && other->IsExactly(*m_pTornadoClass))
			{
				// Out of the tornado, at the same height.
				const float reach = radius + otherSteer.GetTraits().m_fRadius;
				const TVector3 otherCentre(otherPosition.x, position.y, otherPosition.z);
				TVector3 away = centre - otherCentre;
				away.y = 0.0f;
				const float distanceSq = away.MagnitudeSq();
				if (distanceSq >= reach * reach)
					continue;
				if (distanceSq < TMath::FLOATEPSILON)
					away = TVector3::VEC_POSX;
				else
					away.Divide(std::sqrt(distanceSq));
				position = otherCentre;
				position.Add(away * reach);
				hasHit = true;
				continue;
			}

			// To the side until the spheres around both only touch each other.
			const auto& otherAir = static_cast<AAirSteer&>(otherSteer);
			const float reach = radius + otherAir.GetRadius();
			const float reachSq = reach * reach;
			const TVector3 distance = centre - getCentre(otherAir, otherPosition);
			const float distanceSq = distance.MagnitudeSq();
			if (distanceSq >= reachSq)
				continue;
			TVector3 direction(distance.x, 0.0f, distance.z);
			const float magnitude = direction.Magnitude();
			if (magnitude < TMath::FLOATEPSILON)
			{
				position.Add(TVector3::VEC_POSZ * std::sqrt(-distanceSq + reachSq));
			}
			else
			{
				direction.Divide(magnitude);
				const float half = TVector3::DotProduct(distance, direction);
				const float b = half + half;
				const float root = std::sqrt(b * b + -((-reachSq + distanceSq) * 4.0f));
				position.Add(direction * ((-b + root) / 2.0f));
			}
			hasHit = true;
		}
	}
	ClipCoordsToMap(position.x, position.z);
	m_oPosition = position;
	m_oFacing.RotateY(m_oRotationVelocity.x * time);
	return hasHit;
}

TVector3 AAirSteer::GetRelativeToVehicle(const TVector3& vector) const
{
	TVector3 forwards = m_oFacing;
	forwards.Normalise();
	const TVector3 up = TVector3::VEC_POSY;
	TVector3 right;
	right.CrossProduct(up, forwards);
	right.Normalise();
	return TVector3(TVector3::DotProduct(right, vector), TVector3::DotProduct(up, vector),
	                TVector3::DotProduct(forwards, vector));
}

TVector3 AAirSteer::GetRelativeToWorld(const TVector3& vector) const
{
	TVector3 forwards = m_oFacing;
	forwards.Normalise();
	const TVector3 up = TVector3::VEC_POSY;
	TVector3 right;
	right.CrossProduct(up, forwards);
	right.Normalise();
	return forwards * vector.z + right * vector.x + up * vector.y;
}

void AAirSteer::ClipCoordsToMap(float& x, float& z) const
{
	constexpr float MARGIN = 0.1f;
	const Toshi::THeightField& field = *AParkManager::GetTerrain()->GetHeightField();
	TMath::Clip(x, MARGIN, static_cast<float>(field.GetFieldSizeX()) + -MARGIN);
	TMath::Clip(z, MARGIN, static_cast<float>(field.GetFieldSizeZ()) + -MARGIN);
}

float AAirSteer::CalcAirResistance(float speed, float drag, float area)
{
	if (std::fabs(speed) <= TMath::FLOATEPSILON)
		return 0.0f;
	return speed * speed * area / 2.0f * -TMath::Sign(speed) / drag;
}

TVector3 AAirSteer::CalcAirResistance(const TVector3& velocity, float drag, float area)
{
	const float speed = velocity.Magnitude();
	if (speed <= TMath::FLOATEPSILON)
		return TVector3::VEC_ZERO;
	return velocity * (-(speed * speed * area / 2.0f) / (speed * drag));
}

void AAirSteer::UpdateProxUnits(float, bool isForced)
{
	if (m_bNearUnitsUpdated && !isForced)
		return;
	m_bNearUnitsUpdated = true;
	constexpr unsigned int MAX_UNITS = 500;
	unsigned int count = 0;
	const AProxUnit* units = AUnitManager::GetUnitManager()->VicinityHashCompare(GetPosition(), m_fHashRadius, count,
	                                                                             true, MAX_UNITS, false, nullptr);
	const AUnit* own = &GetParentUnit();
	m_iNumNearUnits = 0;
	for (unsigned int i = 0; i < count && m_iNumNearUnits < MAX_NEAR_UNITS; ++i)
	{
		AUnit* unit = units[i].m_pUnit;
		if (unit == own || !unit->IsHashing())
			continue;
		if (!unit->GetSteer().IsA(m_sClass) && !(m_pTornadoClass && unit->IsA(*m_pTornadoClass)))
			continue;
		jpog::NearAirUnit& near = m_aNearUnits[m_iNumNearUnits++];
		near.m_pUnit = jpog::GetUnitProxy(*unit);
		near.m_fReach = units[i].m_fReach;
		near.m_bUnused = false;
	}
}

int AAirSteer::GetCollisionPriority(AUnit* unit)
{
	enum Priority : int // our names
	{
		NOT_MOVING,
		TORNADO,
		CONTROLLED, // by the player
		VISITOR_HELICOPTER,
		RANGER_HELICOPTER,
		OTHER
	};
	ASteer& steer = unit->GetSteer();
	if (steer.IsA(m_sClass) && !static_cast<AAirSteer&>(steer).m_bHardCollisions)
		return NOT_MOVING;
	if (m_pTornadoClass && unit->IsExactly(*m_pTornadoClass))
		return TORNADO;
	if (!unit->IsHelicopter())
		return OTHER;
	if (static_cast<AUnitHelicopterCommon*>(unit)->UserHasControl())
		return CONTROLLED;
	const TPCString& type = unit->GetTypeInfo()->GetTypeName();
	if (type == TSystem::GetCStringPool()->Get("rgrcopt"))
		return RANGER_HELICOPTER;
	if (type == TSystem::GetCStringPool()->Get("viscopt"))
		return VISITOR_HELICOPTER;
	return std::numeric_limits<int>::max();
}

float AAirSteer::CalcCollisionAvoid(TVector3& direction)
{
	constexpr float MAX_TIME = 3.0f;
	const float speed = m_oVelocity.Magnitude();
	direction = TVector3::VEC_ZERO;
	if (speed < TMath::FLOATEPSILON)
		return NO_COLLISION;
	UpdateProxUnits(m_fHashRadius, false);
	const AUnit& own = GetParentUnit();
	const int priority = GetCollisionPriority(&GetParentUnit());
	float first = std::numeric_limits<float>::max();
	bool isFound = false;
	for (int i = 0; i < m_iNumNearUnits; ++i)
	{
		AUnit* other = AUnit::GetUnitFromProxy(m_aNearUnits[i].m_pUnit);
		if (!other)
			continue;
		const int otherPriority = GetCollisionPriority(other);
		if (otherPriority > priority || (otherPriority == priority && own.GetUID() > other->GetUID()))
			continue;
		ASteer& steer = other->GetSteer();
		const float time = FindCollision(m_oPosition, m_oVelocity, GetTraits().m_fRadius, steer.GetPosition(),
		                                 steer.GetVelocity(), steer.GetTraits().m_fRadius);
		if (first <= time || time <= 0.0f || time >= MAX_TIME)
			continue;
		direction = m_oVelocity;
		first = time;
		isFound = true;
	}
	if (!isFound)
		return NO_COLLISION;
	direction.Multiply(-1.0f);
	direction.Normalise();
	return first;
}

float AAirSteer::FindCollision(const TVector3& position, const TVector3& velocity, float radius,
                               const TVector3& otherPosition, const TVector3& otherVelocity, float otherRadius) const
{
	// As if the other one stood still.
	const TVector3 movement = velocity - otherVelocity;
	const float speed = movement.Magnitude();
	if (speed < TMath::FLOATEPSILON)
		return NO_COLLISION;
	const TVector3 direction = movement / speed;
	const TVector3 way = otherPosition - position;
	const float distance = way.Magnitude();
	const float reach = otherRadius + radius;
	if (distance <= reach)
		return 0.0f;
	if (TVector3::DotProduct(way, movement) < 0.0f)
		return NO_COLLISION;
	const float along = TVector3::DotProduct(way, direction);
	const float sideSq = distance * distance + -(along * along);
	const float reachSq = reach * reach;
	if (reachSq < sideSq)
		return NO_COLLISION;
	return (-std::sqrt(reachSq + -sideSq) + along) / speed;
}

bool AAirSteer::HardAvoidSphere(float radius, const TVector3& centre, float otherRadius)
{
	TVector3 away = GetPosition() - centre;
	const float distance = away.Magnitude();
	away.Normalise();
	if (distance >= otherRadius + radius)
		return false;
	TVector3 position = centre + away * (radius + otherRadius);
	SetPosition(position);
	return true;
}

#include "game/AHelicopterSteer.h"

#include "game/ASaveData.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitManager.h"
#include "game/AVisibleUnit.h"
#include "game/Ground.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <cmath>

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TVector2;
using Toshi::TVector3;

JPOG_DEFINE_CLASS_WITH_VERSION(AHelicopterSteer, AAirSteer, 0x30000)

const float AHelicopterSteer::m_cfNoLoopDist = 20.0f;
const float AHelicopterSteer::m_cfFlightBandHeight = 8.0f;
const float AHelicopterSteer::m_cfMaxFlightHeight = 50.0f;
const float AHelicopterSteer::m_cfMinFlightHeight = 0.5f;

AHelicopterSteer::AHelicopterSteer()
    : m_eCommandMode(COMMAND_USER_CONTROL), m_eState(STATE_USER_CONTROL), m_oOrientation(TVector2::VEC_ZERO),
      m_bArrived(false), m_fFlightHeight(22.0f), m_eTargetMode(TARGET_POINT), m_oWaypoint(TVector3::VEC_ZERO),
      m_oWaypointDir(TVector3::VEC_ZERO), m_bWaypointDirValid(false), m_oTargetPos(TVector3::VEC_ZERO),
      m_oTargetDir(TVector3::VEC_ZERO), m_bTargetDirValid(false), m_bTargetAngleValid(false), m_fTargetAngle(0.0f),
      m_fTargetDist(0.0f), m_fUnused2C8(TMath::PI / 16.0f), m_fStrafeAngle(0.0f), m_fMaxStrafeDist(100.0f),
      m_fMinStrafeDist(25.0f), m_fElevateControl(0.0f), m_fRotateControl(0.0f), m_oTranslateControl(TVector2::VEC_ZERO),
      m_fAestheticYaw(0.0f), m_fAestheticPitch(0.0f), m_fAestheticRoll(0.0f), m_fAestheticRotorSpeed(1.0f),
      m_fUnused2F8(1.0f), m_fUnused2FC(0.2f), m_fSwayModifier(1.0f), m_bAvoidCollisions(false),
      m_fTimeSinceLastCollision(-1.0f), m_oLastCollisionSteerControl(TVector3::VEC_ZERO), m_bOnGround(false),
      m_iLandingHelipad(-1), m_bCheckLandingPad(false), m_oLastLandingPad(TVector3::VEC_ZERO)
{
	ClipCoordsToMap(m_oPosition.x, m_oPosition.z);
}

AHelicopterSteer::~AHelicopterSteer() = default;

bool AHelicopterSteer::Serialise(ASaveData& data, AUnit& unit, int lod)
{
	AAirSteer::Serialise(data, unit, lod);
	data.StartSubSection("AHelicopterSteer");
	data.PutValue("CommandMode", static_cast<int>(m_eCommandMode));
	data.PutValue("State", static_cast<int>(m_eState));
	data.PutValue("Orientation", m_oOrientation);
	data.PutValue("Arrived", m_bArrived);
	data.PutValue("FlightHeight", m_fFlightHeight);
	data.PutValue("TargetMode", static_cast<int>(m_eTargetMode));
	data.PutValue("CurrWaypoint", m_oWaypoint);
	data.PutValue("CurrWaypointDir", m_oWaypointDir);
	data.PutValue("CurrWaypointDirValid", m_bWaypointDirValid);
	data.PutValue("TargetPos", m_oTargetPos);
	data.PutValue("TargetDir", m_oTargetDir);
	data.PutValue("TargetDirValid", m_bTargetDirValid);
	AUnitManager::GetUnitManager()->SerialiseUnitProxy(data, m_pTarget);
	data.PutValue("TargetAngleValid", m_bTargetAngleValid);
	data.PutValue("TargetAngle", m_fTargetAngle);
	data.PutValue("TargetDist", m_fTargetDist);
	data.PutValue("StrafeAngle", m_fStrafeAngle);
	data.PutValue("TargetMaxStrafeDist", m_fMaxStrafeDist);
	data.PutValue("TargetMinStrafeDist", m_fMinStrafeDist);
	data.PutValue("ElevateControl", m_fElevateControl);
	data.PutValue("RotateControl", m_fRotateControl);
	data.PutValue("TranslateControl", m_oTranslateControl);
	data.PutValue("AestheticYaw", m_fAestheticYaw);
	data.PutValue("AestheticPitch", m_fAestheticPitch);
	data.PutValue("AestheticRoll", m_fAestheticRoll);
	data.PutValue("AestheticRotorSpeed", m_fAestheticRotorSpeed);
	data.PutValue("CopterOnGround", m_bOnGround);
	data.PutValue("SwayModifier", m_fSwayModifier);
	data.PutValue("AvoidCollisions", m_bAvoidCollisions);
	data.PutValue("TimeSinceLastCollision", m_fTimeSinceLastCollision);
	data.PutValue("LastCollisionSteerControl", m_oLastCollisionSteerControl);
	data.PutValue("LandingHelipad", m_iLandingHelipad);
	data.PutValue("CheckLandingPad", m_bCheckLandingPad);
	data.PutValue("LastLandingPad", m_oLastLandingPad);
	data.EndSubSection("AHelicopterSteer");
	return true;
}

bool AHelicopterSteer::Deserialise(ASaveData& data, AUnit& unit, int lod)
{
	AAirSteer::Deserialise(data, unit, lod);
	data.StartSubSection("AHelicopterSteer");
	int value = 0;
	data.GetValue("CommandMode", value);
	m_eCommandMode = static_cast<CommandMode>(value);
	data.GetValue("State", value);
	m_eState = static_cast<State>(value);
	data.GetValue("Orientation", m_oOrientation);
	data.GetValue("Arrived", m_bArrived);
	data.GetValue("FlightHeight", m_fFlightHeight);
	data.GetValue("TargetMode", value);
	m_eTargetMode = static_cast<TargetMode>(value);
	data.GetValue("CurrWaypoint", m_oWaypoint);
	data.GetValue("CurrWaypointDir", m_oWaypointDir);
	data.GetValue("CurrWaypointDirValid", m_bWaypointDirValid);
	data.GetValue("TargetPos", m_oTargetPos);
	data.GetValue("TargetDir", m_oTargetDir);
	data.GetValue("TargetDirValid", m_bTargetDirValid);
	AUnitManager::GetUnitManager()->DeserialiseUnitProxy(data, m_pTarget);
	data.GetValue("TargetAngleValid", m_bTargetAngleValid);
	data.GetValue("TargetAngle", m_fTargetAngle);
	data.GetValue("TargetDist", m_fTargetDist);
	data.GetValue("StrafeAngle", m_fStrafeAngle);
	data.GetValue("TargetMaxStrafeDist", m_fMaxStrafeDist);
	data.GetValue("TargetMinStrafeDist", m_fMinStrafeDist);
	data.GetValue("ElevateControl", m_fElevateControl);
	data.GetValue("RotateControl", m_fRotateControl);
	data.GetValue("TranslateControl", m_oTranslateControl);
	data.GetValue("AestheticYaw", m_fAestheticYaw);
	data.GetValue("AestheticPitch", m_fAestheticPitch);
	data.GetValue("AestheticRoll", m_fAestheticRoll);
	data.GetValue("AestheticRotorSpeed", m_fAestheticRotorSpeed);
	data.GetValue("CopterOnGround", m_bOnGround);
	data.GetValue("SwayModifier", m_fSwayModifier);
	data.GetValue("AvoidCollisions", m_bAvoidCollisions);
	data.GetValue("TimeSinceLastCollision", m_fTimeSinceLastCollision);
	data.GetValue("LastCollisionSteerControl", m_oLastCollisionSteerControl);
	m_iLandingHelipad = -1;
	m_bCheckLandingPad = false;
	m_oLastLandingPad = TVector3::VEC_ZERO;
	if (data.GetClassVersionMajor(m_sClass) >= 2)
		data.GetValue("LandingHelipad", m_iLandingHelipad);
	if (data.GetClassVersionMajor(m_sClass) >= 3)
	{
		data.GetValue("CheckLandingPad", m_bCheckLandingPad);
		data.GetValue("LastLandingPad", m_oLastLandingPad);
	}
	data.EndSubSection("AHelicopterSteer");
	return true;
}

void AHelicopterSteer::Command_Elevate(float amount)
{
	if (std::fabs(amount) > TMath::FLOATEPSILON)
		m_fElevateControl = amount;
}

void AHelicopterSteer::Command_Rotate(float amount)
{
	if (std::fabs(amount) > TMath::FLOATEPSILON)
		m_fRotateControl = amount;
}

void AHelicopterSteer::Command_Translate(const TVector2& amount)
{
	if (std::fabs(amount.x) > TMath::FLOATEPSILON)
		m_oTranslateControl.x = amount.x;
	if (std::fabs(amount.y) > TMath::FLOATEPSILON)
		m_oTranslateControl.y = amount.y;
}

void AHelicopterSteer::Command_TranslateWorld(const TVector2& amount)
{
	m_oTranslateControl.SetXZFromVector3(GetRelativeToVehicle(amount.GetVector3XZ()));
}

void AHelicopterSteer::Command_RotateWorld(float amount)
{
	Command_Rotate(amount);
}

void AHelicopterSteer::Command_ElevateWorld(float amount)
{
	Command_Elevate(amount);
}

void AHelicopterSteer::Command_RotateTo(TVector3& direction)
{
	AttachRotationArrival(direction, 0.0f);
	TVector2 target;
	target.SetXZFromVector3(direction);
	TVector2 facing;
	facing.SetXZFromVector3(m_oFacing);
	Command_Rotate(AngleBetween(target, facing) > 0.0f ? 1.0f : -1.0f);
}

void AHelicopterSteer::SetPosition(TVector3& position)
{
	m_oPosition = position;
	ClipCoordsToMap(m_oPosition.x, m_oPosition.z);
}

AUnit* AHelicopterSteer::GetTargetedUnit() const
{
	return TargettedUnit();
}

bool AHelicopterSteer::IsAvoidanceSteer()
{
	return false;
}

void AHelicopterSteer::StopMovement()
{
	AAirSteer::StopMovement();
	m_oOrientation = TVector2::VEC_ZERO;
	m_oTranslateControl = TVector2::VEC_ZERO;
	m_fElevateControl = 0.0f;
	m_fRotateControl = 0.0f;
}

void AHelicopterSteer::Command_SetUserControl()
{
	SetCommandMode(COMMAND_USER_CONTROL);
}

void AHelicopterSteer::Command_Hover()
{
	InitTargetData();
	SetCommandMode(COMMAND_HOVER);
}

void AHelicopterSteer::Command_FlyTo(const TVector3& target, float distance)
{
	InitTargetData(target, distance);
	SetCommandMode(COMMAND_FLY_TO);
}

void AHelicopterSteer::Command_FlyTo(const TVector3& target, float distance, float angle)
{
	InitTargetData(target, distance);
	m_bTargetAngleValid = true;
	m_fTargetAngle = angle;
	SetCommandMode(COMMAND_FLY_TO);
}

void AHelicopterSteer::Command_FlyTo(AUnit& target, float distance)
{
	InitTargetData(target, distance);
	SetCommandMode(COMMAND_FLY_TO);
}

void AHelicopterSteer::Command_FlyTo(AUnit& target, float distance, float angle)
{
	InitTargetData(target, distance);
	m_bTargetAngleValid = true;
	m_fTargetAngle = angle;
	SetCommandMode(COMMAND_FLY_TO);
}

void AHelicopterSteer::Command_FlyToStrafe(AUnit& target, float distance, float angle, float minDistance,
                                           float maxDistance)
{
	InitTargetData(target, distance);
	m_fMaxStrafeDist = maxDistance;
	m_fMinStrafeDist = minDistance;
	m_bTargetAngleValid = true;
	m_fTargetAngle = angle;
	SetCommandMode(COMMAND_STRAFE);
}

void AHelicopterSteer::Command_Land(const AUnitBuilding& building)
{
	InitTargetData(building);
	SetCommandMode(COMMAND_LAND);
}

void AHelicopterSteer::Command_Land(const TVector3& position)
{
	InitTargetData(position, 0.0f);
	SetCommandMode(COMMAND_LAND);
}

void AHelicopterSteer::Command_Land(const TVector3& position, const TVector3& direction)
{
	InitTargetData(position, 0.0f);
	m_bTargetDirValid = true;
	m_oTargetDir = direction;
	SetCommandMode(COMMAND_LAND);
}

const AHelicopterSteer::State& AHelicopterSteer::GetSteerState()
{
	return m_eState;
}

AUnit* AHelicopterSteer::TargettedUnit() const
{
	return m_eTargetMode == TARGET_UNIT ? AUnit::GetUnitFromProxy(m_pTarget) : nullptr;
}

bool AHelicopterSteer::IsTakingOff() const
{
	return m_bCheckLandingPad && (m_eState == STATE_FLY_TO_FLIGHT_HEIGHT || m_eState == STATE_TAKEOFF);
}

bool AHelicopterSteer::IsLanding() const
{
	return m_eState == STATE_LANDING;
}

bool AHelicopterSteer::IsFlying() const
{
	return !m_bOnGround;
}

float AHelicopterSteer::GetFlyingHeight(const TVector3& position) const
{
	const float height = GetTerrainHeightAt(position) + m_fFlightHeight + m_cfFlightBandHeight / 2.0f;
	return std::min(height, m_cfMaxFlightHeight);
}

float AHelicopterSteer::GetSwayModifier() const
{
	return m_fSwayModifier;
}

void AHelicopterSteer::GetAestheticData(float& yaw, float& pitch, float& roll, float& rotorSpeed) const
{
	yaw = m_fAestheticYaw;
	pitch = m_fAestheticPitch;
	roll = m_fAestheticRoll;
	rotorSpeed = m_fAestheticRotorSpeed;
}

void AHelicopterSteer::ResetOrientationAesthetics()
{
	m_fAestheticRoll = 0.0f;
	m_fAestheticPitch = 0.0f;
}

bool AHelicopterSteer::Imp_Update(float time)
{
	constexpr float STEP = 0.1f;
	constexpr float MIN_TIME = 0.001f;
	TMath::Clip(time, 0.0f, STEP);
	float step = STEP;
	for (float left = time; left > MIN_TIME; left = -step + left)
	{
		step = std::min(step, left);
		static_cast<AVisibleUnit&>(GetParentUnit()).SetHashing(m_eState != STATE_LANDED);
		UpdateWaypoint(false, time);
		ExecCurrState(time);
		UpdateForces(step);
		AAirSteer::Imp_Update(step);
		UpdateAesthetics(step);
	}
	return true;
}

bool AHelicopterSteer::Imp_HasArrived() const
{
	return m_bArrived;
}

bool AHelicopterSteer::Imp_Command_SetTargetPoint(const TVector3& target, const TVector3*)
{
	InitTargetData(target, 0.0f);
	SetCommandMode(COMMAND_FLY_TO);
	return true;
}

bool AHelicopterSteer::Imp_Command_SetTargetUnit(AUnit& unit, bool, bool, bool)
{
	InitTargetData(unit, 0.0f);
	SetCommandMode(COMMAND_FLY_TO);
	return true;
}

bool AHelicopterSteer::Imp_Create(const ASteerTraits& traits, const TVector3& position, int lod)
{
	AAirSteer::Imp_Create(traits, position, lod);
	return true;
}

float AHelicopterSteer::GetMinHeight() const
{
	return 0.0f;
}

float AHelicopterSteer::GetMaxHeight() const
{
	return -5.0f;
}

float AHelicopterSteer::GetRadius() const
{
	return 7.0f;
}

void AHelicopterSteer::UpdateForces(float time)
{
	// The controls work with a delay.
	static const TVector2 speed(3.0f, 3.0f);
	m_oOrientation.Add((m_oTranslateControl - m_oOrientation) * speed * time);
	TMath::Clip(m_oOrientation.x, -1.0f, 1.0f);
	TMath::Clip(m_oOrientation.y, -1.0f, 1.0f);
	const float elevate = -m_fElevateControl;
	const TVector3 force(m_oOrientation.x * m_fMaxForceRight,
	                     elevate * (elevate < 0.0f ? m_fMaxForceUp : m_fMaxForceDown),
	                     m_oOrientation.y * m_fMaxForceForwards);
	ApplyForce(GetRelativeToWorld(force));
	ApplyRotation(m_fRotateControl, 0.0f, 0.0f);
	m_oTranslateControl = TVector2::VEC_ZERO;
	m_fElevateControl = 0.0f;
	m_fRotateControl = 0.0f;
	AAirSteer::UpdateForces(time);

	const auto stopAt = [this](float y)
	{
		m_oPosition.y = y;
		m_oVelocity.y = 0.0f;
	};
	if (m_bCheckLandingPad && m_oVelocity.y > 0.0f)
	{
		const TVector2 distance(-m_oLastLandingPad.x + m_oPosition.x, -m_oLastLandingPad.z + m_oPosition.z);
		if (distance.MagnitudeSq() < 1.0f && -m_oPosition.y < -m_oLastLandingPad.y)
			stopAt(m_oLastLandingPad.y);
	}
	if (m_eState == STATE_USER_CONTROL)
	{
		const float height = GetHeightFromCoord(m_oPosition);
		if (height < m_fFlightHeight)
			stopAt(-(GetTerrainHeightAt(m_oPosition) + m_fFlightHeight));
		else if (height > m_cfFlightBandHeight + m_fFlightHeight)
			stopAt(-(GetTerrainHeightAt(m_oPosition) + (m_fFlightHeight + m_cfFlightBandHeight)));
	}
	if (m_cfMaxFlightHeight < -m_oPosition.y)
		stopAt(-m_cfMaxFlightHeight);
	if (-m_oPosition.y < m_cfMinFlightHeight)
		stopAt(-m_cfMinFlightHeight);
}

void AHelicopterSteer::InitTargetData()
{
	m_eTargetMode = TARGET_POINT;
	m_oTargetPos = TVector3::VEC_ZERO;
	m_oWaypoint = TVector3::VEC_ZERO;
	m_oTargetDir = TVector3::VEC_ZERO;
	m_bWaypointDirValid = false;
	m_bTargetDirValid = false;
	m_iLandingHelipad = -1;
	m_fTargetAngle = 0.0f;
	m_fTargetDist = 0.0f;
	m_bTargetAngleValid = false;
	ClipCoordsToMap(m_oTargetPos.x, m_oTargetPos.z);
	ClipCoordsToMap(m_oWaypoint.x, m_oWaypoint.z);
}

void AHelicopterSteer::InitTargetData(const TVector3& target, float distance)
{
	InitTargetData();
	m_oTargetPos = target;
	m_fTargetDist = distance;
	ClipCoordsToMap(m_oTargetPos.x, m_oTargetPos.z);
}

void AHelicopterSteer::InitTargetData(const AUnit& target, float distance)
{
	InitTargetData();
	m_pTarget = jpog::GetUnitProxy(target);
	m_eTargetMode = TARGET_UNIT;
	m_fTargetDist = distance;
}

void AHelicopterSteer::InitTargetData(const AUnitBuilding& building)
{
	InitTargetData();
	m_iLandingHelipad = 0;
	m_eTargetMode = TARGET_BUILDING;
	m_pTarget = jpog::GetUnitProxy(building);
	m_bTargetDirValid = true;
	building.GetHelipadPosition(m_oTargetPos, m_oTargetDir, 0);
}

void AHelicopterSteer::SetCommandMode(CommandMode mode)
{
	m_bArrived = false;
	m_eCommandMode = mode;
	m_eState = STATE_NEW_COMMAND;
	UpdateWaypoint(true, 0.0f);
	SetNextState();
}

void AHelicopterSteer::SetAvoidCollisions(bool isOn)
{
	m_bAvoidCollisions = isOn;
}

float AHelicopterSteer::GetTerrainHeightAt(const TVector3& position) const
{
	TVector3 place = position;
	ClipCoordsToMap(place.x, place.z);
	return jpog::GetGroundHeight(place.x, place.z);
}

float AHelicopterSteer::GetHeightFromCoord(const TVector3& position) const
{
	return -(GetTerrainHeightAt(position) + position.y);
}

float AHelicopterSteer::GetDirToWaypoint2d(TVector2& direction) const
{
	direction.Set(-m_oPosition.x + m_oWaypoint.x, -m_oPosition.z + m_oWaypoint.z);
	const float distance = direction.Magnitude();
	if (distance > TMath::FLOATEPSILON)
		direction.Divide(distance);
	return distance;
}

float AHelicopterSteer::GetDistToWaypoint2d() const
{
	return TVector2(-m_oPosition.x + m_oWaypoint.x, -m_oPosition.z + m_oWaypoint.z).Magnitude();
}

bool AHelicopterSteer::OverWaypoint() const
{
	return GetDistToWaypoint2d() < 0.1f;
}

bool AHelicopterSteer::AtFlightHeight() const
{
	const float height = std::min(GetHeightFromCoord(m_oPosition), m_cfMaxFlightHeight);
	return m_fFlightHeight <= height && height <= m_cfFlightBandHeight + m_fFlightHeight;
}

float AHelicopterSteer::AngleBetween(const TVector2& a, const TVector2& b) const
{
	const float cosine = TVector2::DotProduct(a, b);
	const float sine = -TVector2::CrossProduct(b, a);
	return static_cast<float>(std::atan2(static_cast<double>(sine), static_cast<double>(cosine)));
}

void AHelicopterSteer::UpdateWaypoint(bool isForced, float time)
{
	bool isNew = isForced;
	if (m_eTargetMode == TARGET_UNIT)
	{
		if (AUnit* unit = AUnit::GetUnitFromProxy(m_pTarget))
		{
			unit->GetSteer().GetPosition(m_oTargetPos);
			ClipCoordsToMap(m_oTargetPos.x, m_oTargetPos.z);
			isNew = true;
		}
		else
		{
			m_eState = STATE_NO_TARGET;
		}
	}
	else if (m_eTargetMode == TARGET_BUILDING)
	{
		if (AUnit* unit = AUnit::GetUnitFromProxy(m_pTarget))
		{
			// As in the original: a new way if it has not moved.
			constexpr float MAX_MOVEMENT_SQ = 0.001f;
			const TVector3 before = m_oTargetPos;
			static_cast<AUnitBuilding*>(unit)->GetHelipadPosition(m_oTargetPos, m_oTargetDir, m_iLandingHelipad);
			isNew = (before - m_oTargetPos).MagnitudeSq() < MAX_MOVEMENT_SQ;
		}
	}
	if (!isNew)
		return;

	TVector3 target;
	if (m_eState == STATE_FLY_TO_TARGET_STRAFE)
	{
		PredictTargetPosition(target, 1.0f);
		UpdateStrafeWaypoint(target, time);
		return;
	}
	CalcOffsetTarget(target);
	const auto landOnTarget = [this]
	{
		m_bCheckLandingPad = true;
		m_oLastLandingPad = m_oTargetPos;
	};
	switch (m_eState)
	{
	case STATE_NEW_COMMAND:
		m_oWaypoint = target;
		break;
	case STATE_TAKEOFF:
		SetFacePosition(target);
		break;
	case STATE_LANDING:
		m_oWaypoint = m_oTargetPos;
		m_bWaypointDirValid = m_bTargetDirValid;
		if (m_bTargetDirValid)
			m_oWaypointDir = m_oTargetDir;
		AttachArrival(m_oWaypoint, m_fElevateArrivalDown);
		landOnTarget();
		break;
	case STATE_LANDED:
	{
		constexpr float MAX_DISTANCE_SQ = 0.2f;
		if ((GetPosition() - m_oTargetPos).MagnitudeSq() > MAX_DISTANCE_SQ)
			SetPosition(m_oTargetPos);
		landOnTarget();
		break;
	}
	case STATE_FLY_TO_OFFSET_TARGET:
		m_oWaypoint = target;
		ClipCoordsToMap(m_oWaypoint.x, m_oWaypoint.z);
		m_oWaypoint.y = -GetFlyingHeight(target);
		AttachArrival(m_oWaypoint, GetTraits().m_fArrival);
		break;
	default:
		break;
	}
}

void AHelicopterSteer::UpdateStrafeWaypoint(const TVector3& target, float)
{
	m_bWaypointDirValid = false;
	const TVector2 way(-m_oPosition.x + target.x, -m_oPosition.z + target.z);
	const float distanceSq = way.MagnitudeSq();
	if (distanceSq > m_fMinStrafeDist * m_fMinStrafeDist && distanceSq < m_fMaxStrafeDist * m_fMaxStrafeDist)
	{
		// The next place on the circle.
		constexpr float PARTS = 4.0f;
		const TVector3 centre(target.x, 0.0f, target.z);
		TVector2 direction(-centre.x + m_oPosition.x, -centre.z + m_oPosition.z);
		direction.Normalise();
		m_fStrafeAngle = AngleBetween(direction, TVector2::VEC_POSX) + TMath::PI / PARTS;
		TVector3 outwards = TVector3::VEC_POSX;
		outwards.RotateY(m_fStrafeAngle);
		m_oWaypoint = outwards * m_fTargetDist + centre;
		ClipCoordsToMap(m_oWaypoint.x, m_oWaypoint.z);
		m_oWaypoint.y = -GetFlyingHeight(m_oWaypoint);
		m_oWaypointDir = outwards * -1.0f;
		m_oWaypointDir.RotateY(-m_fTargetAngle + -(TMath::PI / PARTS));
		m_bWaypointDirValid = true;
	}
	else
	{
		CalcOffsetTarget(m_oWaypoint);
		ClipCoordsToMap(m_oWaypoint.x, m_oWaypoint.z);
		m_oWaypoint.y = -GetFlyingHeight(m_oWaypoint);
		m_bWaypointDirValid = false;
	}
}

void AHelicopterSteer::CalcOffsetTarget(TVector3& result) const
{
	TVector3 target;
	PredictTargetPosition(target, 1.0f);
	if (m_bTargetAngleValid)
	{
		const TVector3 way(-m_oPosition.x + m_oWaypoint.x, 0.0f, -m_oPosition.z + m_oWaypoint.z);
		if (way.MagnitudeSq() > TMath::FLOATEPSILON)
		{
			TVector3 direction = m_oFacing;
			direction.RotateY(m_fTargetAngle);
			target = target - direction * m_fTargetDist;
		}
	}
	result = target;
}

void AHelicopterSteer::PredictTargetPosition(TVector3& result, float time) const
{
	AUnit* unit = TargettedUnit();
	if (!unit)
	{
		result = m_oTargetPos;
		return;
	}
	ASteer& steer = unit->GetSteer();
	const TVector3 position = steer.GetPosition();
	result = position + steer.GetVelocity() * time;
}

void AHelicopterSteer::SetFacePosition(const TVector3& position)
{
	TVector2 direction(-m_oPosition.x + position.x, -m_oPosition.z + position.z);
	const float distance = direction.Magnitude();
	m_bWaypointDirValid = distance > TMath::FLOATEPSILON;
	if (!m_bWaypointDirValid)
		return;
	direction.Divide(distance);
	m_oWaypointDir = direction.GetVector3XZ();
}

void AHelicopterSteer::UpdateAesthetics(float)
{
	m_fAestheticPitch = TMath::LERP(m_fAestheticPitch, m_oActualTranslateControl.y, 0.5f);
	float roll = m_oActualTranslateControl.x;
	TMath::Clip(roll, -1.0f, 1.0f);
	m_fAestheticRoll = TMath::LERP(m_fAestheticRoll, roll, 0.5f);
}

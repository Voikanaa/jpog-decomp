// The states of AHelicopterSteer: what it does on its way.

#include "game/AConstants.h"
#include "game/AHelicopterSteer.h"
#include "game/FlightControl.h"
#include "toshi/kernel/math/TMath.h"

#include <algorithm>
#include <cmath>

using Toshi::TMath;
using Toshi::TVector2;
using Toshi::TVector3;

namespace
{

constexpr float LOOK_AHEAD = 1.0f;            // seconds
constexpr float MAX_DIRECT_CLIMB_DIST = 5.0f; // from here on it goes straight to the waypoint's height
constexpr float MIN_TURN_SPEED = 0.5f;        // slower ones don't turn to where they fly
constexpr float DETACH_TURN_SPEED = 0.5f;

void ClipControl(float& value)
{
	TMath::Clip(value, -1.0f, 1.0f);
}

} // namespace

void AHelicopterSteer::ExecCurrState(float time)
{
	if (m_eState != STATE_USER_CONTROL)
	{
		m_fElevateControl = 0.0f;
		m_oTranslateControl = TVector2::VEC_ZERO;
		m_fRotateControl = 0.0f;
	}
	bool isFinished = false;
	switch (m_eState)
	{
	case STATE_USER_CONTROL:
		isFinished = DoState_UserControl(time);
		break;
	case STATE_NEW_COMMAND:
	case STATE_NO_TARGET:
		isFinished = true;
		break;
	case STATE_HOVER:
		StopMovement();
		break;
	case STATE_LANDING:
		isFinished = DoState_Landing(time);
		break;
	case STATE_LANDED:
		isFinished = DoState_Landed(time);
		break;
	case STATE_PRE_TAKEOFF:
		isFinished = DoState_PreTakeoff(time);
		break;
	case STATE_FLY_TO_FLIGHT_HEIGHT:
		isFinished = DoState_Flying(time);
		if (isFinished)
			m_bCheckLandingPad = false;
		break;
	case STATE_TAKEOFF:
		isFinished = DoState_Takeoff(time);
		break;
	case STATE_FLY_TO_WAYPOINT:
	case STATE_FLY_TO_OFFSET_TARGET:
		isFinished = DoState_Flying(time);
		break;
	case STATE_FLY_TO_TARGET_STRAFE:
		isFinished = DoState_FlyingToTarget_Strafe(time);
		break;
	}
	if (isFinished)
		SetNextState();
	if (m_eState == STATE_NO_TARGET || m_eState == STATE_LANDED)
		m_bArrived = true;
}

void AHelicopterSteer::SetNextState()
{
	const auto flyToTarget = [this]
	{
		if (m_eCommandMode == COMMAND_STRAFE)
			SetState_FlyToTarget_Strafe();
		else
			SetState_FlyToOffsetTarget();
	};
	switch (m_eCommandMode)
	{
	case COMMAND_USER_CONTROL:
		if (m_eState == STATE_NEW_COMMAND && m_bOnGround)
			SetState_PreTakeoff();
		else if (m_eState == STATE_NEW_COMMAND || m_eState == STATE_TAKEOFF)
			AtFlightHeight() ? SetState_UserControl() : SetState_FlyToFlightHeight();
		else if (m_eState == STATE_FLY_TO_FLIGHT_HEIGHT)
			SetState_UserControl();
		break;
	case COMMAND_HOVER:
		m_eState = STATE_HOVER;
		SetHardCollisions(false);
		SetAvoidCollisions(false);
		m_bArrived = true;
		break;
	case COMMAND_FLY_TO:
	case COMMAND_STRAFE:
		if (m_eState == STATE_NEW_COMMAND && m_bOnGround)
			SetState_PreTakeoff();
		else if (m_eState == STATE_NEW_COMMAND && !AtFlightHeight())
			SetState_FlyToFlightHeight();
		else if (m_eState == STATE_NEW_COMMAND || m_eState == STATE_FLY_TO_FLIGHT_HEIGHT || m_eState == STATE_TAKEOFF)
			flyToTarget();
		else if (m_eState == STATE_FLY_TO_OFFSET_TARGET || m_eState == STATE_FLY_TO_TARGET_STRAFE)
			m_bArrived = true;
		break;
	case COMMAND_LAND:
		if (m_eState == STATE_NEW_COMMAND)
		{
			if (OverWaypoint())
				m_bOnGround ? SetState_Landed() : SetState_Landing();
			else
				AtFlightHeight() ? SetState_FlyToOffsetTarget() : SetState_FlyToFlightHeight();
		}
		else if (m_eState == STATE_FLY_TO_FLIGHT_HEIGHT)
			SetState_FlyToOffsetTarget();
		else if (m_eState == STATE_FLY_TO_OFFSET_TARGET)
			SetState_Landing();
		else if (m_eState == STATE_LANDING)
			SetState_Landed();
		else if (m_eState == STATE_NO_TARGET)
			m_fSwayModifier = 0.0f;
		break;
	}
}

void AHelicopterSteer::SetState_UserControl()
{
	RemoveArrival();
	DetachRotationArrival(DETACH_TURN_SPEED);
	SetHardCollisions(true);
	SetAvoidCollisions(true);
	m_eState = STATE_USER_CONTROL;
}

void AHelicopterSteer::SetState_PreTakeoff()
{
	m_eState = STATE_PRE_TAKEOFF;
}

void AHelicopterSteer::SetState_Takeoff()
{
	m_oWaypoint = GetPosition();
	m_oWaypoint.y = -GetFlyingHeight(m_oWaypoint);
	m_bWaypointDirValid = false;
	StopMovement();
	RemoveArrival();
	AttachArrival(m_oWaypoint, m_fElevateArrivalUp);
	SetHardCollisions(false);
	SetAvoidCollisions(false);
	m_eState = STATE_TAKEOFF;
}

void AHelicopterSteer::SetState_FlyToFlightHeight()
{
	m_oWaypoint = m_oPosition;
	m_oWaypoint.y = -GetFlyingHeight(m_oWaypoint);
	m_bWaypointDirValid = true;
	RemoveArrival();
	AttachArrival(m_oWaypoint, m_fElevateArrivalUp);
	SetHardCollisions(true);
	SetAvoidCollisions(true);
	m_eState = STATE_FLY_TO_FLIGHT_HEIGHT;
}

void AHelicopterSteer::SetState_FlyToWaypoint()
{
	m_oWaypoint = m_oTargetPos;
	m_oWaypoint.y = -GetFlyingHeight(m_oWaypoint);
	m_bWaypointDirValid = false;
	RemoveArrival();
	AttachArrival(m_oWaypoint, GetTraits().m_fArrival);
	SetHardCollisions(true);
	SetAvoidCollisions(true);
	m_eState = STATE_FLY_TO_WAYPOINT;
}

void AHelicopterSteer::SetState_FlyToOffsetTarget()
{
	SetState_FlyToWaypoint();
	m_eState = STATE_FLY_TO_OFFSET_TARGET;
}

void AHelicopterSteer::SetState_FlyToTarget_Strafe()
{
	SetState_FlyToWaypoint();
	m_fStrafeAngle = 0.0f;
	m_eState = STATE_FLY_TO_TARGET_STRAFE;
}

void AHelicopterSteer::SetState_Landing()
{
	StopMovement();
	m_oWaypoint = m_oTargetPos;
	m_bWaypointDirValid = m_bTargetDirValid;
	if (m_bTargetDirValid)
		m_oWaypointDir = m_oTargetDir;
	RemoveArrival();
	AttachArrival(m_oWaypoint, m_fElevateArrivalDown);
	SetHardCollisions(false);
	SetAvoidCollisions(false);
	m_eState = STATE_LANDING;
}

void AHelicopterSteer::SetState_Landed()
{
	StopMovement();
	RemoveArrival();
	SetHardCollisions(false);
	SetAvoidCollisions(false);
	m_bOnGround = true;
	m_eState = STATE_LANDED;
}

bool AHelicopterSteer::DoState_UserControl(float)
{
	m_fElevateControl = 0.0f;
	TVector3 next = GetPosition();
	next.Add(GetVelocity() * LOOK_AHEAD);
	ClipCoordsToMap(next.x, next.z);
	float elevate = (GetFlyingHeight(next) + next.y) / 2.0f;
	ClipControl(elevate);
	Command_Elevate(elevate);
	return false;
}

bool AHelicopterSteer::DoState_PreTakeoff(float time)
{
	if (m_fAestheticRotorSpeed < 1.0f)
	{
		const float part = time / AConstants::GetFloatConstant(AConstantTypes::HelicopterTimeIdleToTakeoff);
		m_fAestheticRotorSpeed = std::min(part + m_fAestheticRotorSpeed, 1.0f);
	}
	if (m_fAestheticRotorSpeed >= 1.0f)
	{
		m_fAestheticRotorSpeed = 1.0f;
		m_bOnGround = false;
		SetState_Takeoff();
	}
	return false;
}

bool AHelicopterSteer::DoState_Takeoff(float)
{
	float elevate = -m_oPosition.y + m_oWaypoint.y;
	ClipControl(elevate);
	Command_Elevate(-elevate);
	m_fSwayModifier = std::fabs(-m_oPosition.y + m_oWaypoint.y) / m_fElevateArrivalUp;
	TMath::Clip(m_fSwayModifier, 0.0f, 1.0f);
	m_fSwayModifier = -m_fSwayModifier + 1.0f;
	return m_bArrivalComplete;
}

float jpog::FlightControl::FlyToWaypoint(AHelicopterSteer& steer)
{
	const TVector3 way = steer.m_oWaypoint - steer.m_oPosition;
	TVector2 direction(way.x, way.z);
	const float distance = direction.Magnitude();
	TVector3 control = TVector3::VEC_ZERO;
	if (distance > TMath::FLOATEPSILON)
	{
		direction.Divide(distance);
		const TVector2 velocity(steer.m_oVelocity.x, steer.m_oVelocity.z);
		if (velocity.Magnitude() > TMath::FLOATEPSILON)
		{
			// Against what moves it off the way.
			TVector2 side = direction;
			side.Rotate(-TMath::HALF_PI);
			control.Add((side * -(TVector2::DotProduct(side, velocity) / 2.0f)).GetVector3XZ());
		}
		control.Add(direction.GetVector3XZ());
		control.Normalise();
	}
	control.y = way.y;
	if (distance > MAX_DIRECT_CLIMB_DIST)
	{
		TVector3 next = steer.GetPosition();
		next.Add(steer.GetVelocity() * LOOK_AHEAD);
		steer.ClipCoordsToMap(next.x, next.z);
		control.y = -(steer.GetFlyingHeight(next) + next.y) / 5.0f;
	}
	ClipControl(control.x);
	ClipControl(control.y);
	ClipControl(control.z);
	steer.Command_Elevate(-control.y);
	steer.Command_TranslateWorld(TVector2(control.x, control.z));
	return distance;
}

bool AHelicopterSteer::DoState_Flying(float)
{
	const float distance = jpog::FlightControl::FlyToWaypoint(*this);
	const TVector2 toTarget(-m_oPosition.x + m_oTargetPos.x, -m_oPosition.z + m_oTargetPos.z);
	const bool isFar = toTarget.MagnitudeSq() > m_cfNoLoopDist * m_cfNoLoopDist;
	if (m_oVelocity.Magnitude() > MIN_TURN_SPEED && distance > m_cfNoLoopDist && isFar)
		Command_RotateTo(m_oVelocity);
	else
		Command_RotateTo(m_oFacing);
	m_fSwayModifier = 1.0f;
	return m_bArrivalComplete;
}

bool AHelicopterSteer::DoState_FlyingToTarget_Strafe(float)
{
	constexpr float BRAKE_FACTOR = 0.8f;
	constexpr float SLOW_DIST = 2.0f;
	constexpr float MAX_SIDE_SPEED = 5.0f;
	constexpr float STOP_DIST = 4.0f;
	// From the place where it could stop.
	const float brakeTime =
	    std::max(m_oVelocity.Magnitude() / (m_fMaxForceForwards / GetTraits().m_fMass) * BRAKE_FACTOR, 0.0f);
	const TVector3 stop = m_oPosition + m_oVelocity * brakeTime;
	const TVector3 way = m_oWaypoint - stop;
	const float remaining = TVector3(-m_oWaypoint.x + stop.x, 0.0f, -m_oWaypoint.z + stop.z).Magnitude();
	TVector2 direction(way.x, way.z);
	const float distance = direction.Magnitude();
	direction.Divide(distance);
	const float directWeight = remaining < SLOW_DIST ? std::sqrt(remaining / SLOW_DIST) : 1.0f;

	TVector2 correction = TVector2::VEC_ZERO;
	float correctionWeight = 0.0f;
	float total = 1.0f;
	const TVector2 velocity(m_oVelocity.x, m_oVelocity.z);
	if (velocity.Magnitude() > TMath::FLOATEPSILON)
	{
		TVector2 side = direction;
		side.Rotate(-TMath::HALF_PI);
		const float sideSpeed = TVector2::DotProduct(side, velocity);
		correction = side * -sideSpeed;
		correction.Normalise();
		correctionWeight = std::min(std::fabs(sideSpeed) / MAX_SIDE_SPEED, 1.0f);
		total = total + 1.0f;
	}
	TVector2 translate = TVector2::VEC_ZERO;
	translate.Add(direction * (directWeight / total));
	if (total > 1.0f)
		translate.Add(correction * (correctionWeight / total));
	if (remaining < STOP_DIST)
		translate.Multiply(std::min(remaining / STOP_DIST, 1.0f));

	float rise = way.y;
	if (distance > MAX_DIRECT_CLIMB_DIST)
	{
		TVector3 next = GetPosition();
		next.Add(GetVelocity() * LOOK_AHEAD);
		ClipCoordsToMap(next.x, next.z);
		rise = -(GetFlyingHeight(next) + next.y) / 5.0f;
	}
	ClipControl(translate.x);
	ClipControl(rise);
	ClipControl(translate.y);
	Command_Elevate(-rise);
	Command_TranslateWorld(translate);

	if (m_bWaypointDirValid)
		Command_RotateTo(m_oWaypointDir);
	else if (m_oVelocity.Magnitude() > MIN_TURN_SPEED && distance > m_cfNoLoopDist)
		Command_RotateTo(m_oVelocity);
	else
		Command_RotateTo(m_oFacing);
	m_fSwayModifier = 1.0f;
	return m_bArrivalComplete;
}

bool AHelicopterSteer::DoState_Landing(float)
{
	bool isTurning = false;
	if (m_bWaypointDirValid)
	{
		// It waits above the pad while the turn takes longer than the way down.
		constexpr float MAX_ANGLE = 0.01f;
		const float brakeDistance = m_oWaypoint.y > m_oPosition.y ? m_fElevateArrivalDown : m_fElevateArrivalUp;
		const float angle =
		    AngleBetween(TVector2(m_oFacing.x, m_oFacing.z), TVector2(m_oWaypointDir.x, m_oWaypointDir.z));
		const float turnTime = std::fabs(angle) / m_fMaxAccelPosRot;
		const float height = -(-m_oWaypoint.y + GetPosition().y);
		const float time = (height + -brakeDistance) / (std::fabs(m_oVelocity.y) + 1.0f);
		// Only for turns to one side, as in the original.
		isTurning = !m_bArrivalComplete && angle > MAX_ANGLE && (time < 0.0f || time + -turnTime < 0.0f);
		Command_RotateTo(m_oWaypointDir);
	}
	bool isFinished = false;
	if (!isTurning)
	{
		float elevate = -m_oPosition.y + m_oWaypoint.y;
		ClipControl(elevate);
		Command_Elevate(-elevate);
		isFinished = m_bArrivalComplete;
		if (isFinished)
			DetachRotationArrival(DETACH_TURN_SPEED);
	}
	if (m_oWaypoint.y < m_oPosition.y)
	{
		m_oPosition = m_oWaypoint;
		Command_Elevate(0.0f);
		isFinished = true;
	}
	m_fSwayModifier = std::fabs(-m_oPosition.y + m_oWaypoint.y) / m_fElevateArrivalDown;
	TMath::Clip(m_fSwayModifier, 0.0f, 1.0f);
	return isFinished;
}

bool AHelicopterSteer::DoState_Landed(float time)
{
	if (m_fAestheticRotorSpeed > 0.0f)
	{
		const float part = time / AConstants::GetFloatConstant(AConstantTypes::HelicopterTimeLandToIdle);
		m_fAestheticRotorSpeed = std::max(m_fAestheticRotorSpeed + -part, 0.0f);
	}
	return false;
}

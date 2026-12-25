#include "game/ABalloonSteer.h"

#include "game/ASaveData.h"
#include "game/AVisibleUnit.h"
#include "game/FlightControl.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <cmath>

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(ABalloonSteer, AHelicopterSteer)

ABalloonSteer::ABalloonSteer()
    : m_bHasArrived(false), m_oPoint1(TVector3::VEC_ZERO), m_oPoint2(TVector3::VEC_ZERO), m_fBalloonSwayModifier(0.0f),
      m_fBalloonArrivalDist(0.0f)
{
	m_eState = STATE_NO_TARGET;
	m_fFlightHeight = 24.0f;
}

ABalloonSteer::~ABalloonSteer() = default;

bool ABalloonSteer::Serialise(ASaveData& data, AUnit& unit, int lod)
{
	AHelicopterSteer::Serialise(data, unit, lod);
	data.StartSubSection("ABalloonSteer");
	data.PutValue("HasArrived", m_bHasArrived);
	data.PutValue("Point1", m_oPoint1);
	data.PutValue("Point2", m_oPoint2);
	data.PutValue("SwayModifier", m_fBalloonSwayModifier);
	data.PutValue("ArrivalDist", m_fBalloonArrivalDist);
	data.EndSubSection("ABalloonSteer");
	return true;
}

bool ABalloonSteer::Deserialise(ASaveData& data, AUnit& unit, int lod)
{
	AHelicopterSteer::Deserialise(data, unit, lod);
	data.StartSubSection("ABalloonSteer");
	data.GetValue("HasArrived", m_bHasArrived);
	data.GetValue("Point1", m_oPoint1);
	data.GetValue("Point2", m_oPoint2);
	data.GetValue("SwayModifier", m_fBalloonSwayModifier);
	data.GetValue("ArrivalDist", m_fBalloonArrivalDist);
	data.EndSubSection("ABalloonSteer");
	return true;
}

float ABalloonSteer::GetMinHeight() const
{
	return 0.0f;
}

float ABalloonSteer::GetMaxHeight() const
{
	return -20.0f;
}

float ABalloonSteer::GetRadius() const
{
	return 10.0f;
}

float ABalloonSteer::GetSwayModifier() const
{
	return m_fBalloonSwayModifier;
}

bool ABalloonSteer::Imp_HasArrived() const
{
	return m_bHasArrived;
}

bool ABalloonSteer::Imp_Command_StandStill()
{
	Command_Hover();
	return true;
}

bool ABalloonSteer::Imp_SetPosition(const TVector3& position)
{
	m_oPosition = position;
	m_oPoint2 = position;
	m_oPoint1 = position;
	return true;
}

// Commands

void ABalloonSteer::Command_FlyTo(const TVector3& target, float distance)
{
	constexpr float MIN_ARRIVAL_DIST = 0.05f;
	m_bHasArrived = false;
	m_oPoint1 = GetPosition();
	m_oPoint2 = target;
	m_fBalloonArrivalDist = std::max(distance, MIN_ARRIVAL_DIST);
	InitTargetData(m_oPoint2, 0.0f);
	SetState_FlyToWaypoint();
}

void ABalloonSteer::Command_Takeoff(const TVector3& target)
{
	m_bHasArrived = false;
	InitTargetData(target, 0.0f);
	SetState_Takeoff();
}

void ABalloonSteer::Command_Land(const TVector3& target)
{
	m_bHasArrived = false;
	InitTargetData(target, 0.0f);
	SetState_Landing();
}

// Movement

bool ABalloonSteer::Imp_Update(float time)
{
	TMath::Clip(time, 0.0f, 0.1f);
	static_cast<AVisibleUnit&>(GetParentUnit()).SetHashing(m_eState != STATE_LANDED);
	bool hasArrived = false;
	if (m_eState == STATE_TAKEOFF)
		hasArrived = DoState_Takeoff(time);
	else if (m_eState == STATE_LANDING)
		hasArrived = DoState_Landing(time);
	else if (m_eState == STATE_FLY_TO_WAYPOINT)
		hasArrived = DoState_Flying(time);
	else if (m_eState == STATE_LANDED)
		hasArrived = true;
	if (hasArrived)
		m_bHasArrived = true;
	UpdateForces(time);
	return AAirSteer::Imp_Update(time);
}

bool ABalloonSteer::DoState_Flying(float)
{
	constexpr float MAX_STOP_DIST = 0.5f;
	m_fBalloonSwayModifier = 1.0f;
	const float distance = jpog::FlightControl::FlyToWaypoint(*this);
	const float height = std::fabs(-m_oWaypoint.y + m_oPosition.y);
	if (distance < m_fBalloonArrivalDist && height < m_fBalloonArrivalDist)
	{
		if (m_fBalloonArrivalDist < MAX_STOP_DIST)
			StopMovement();
		m_bHasArrived = true;
	}
	return false;
}

bool ABalloonSteer::DoState_Landing(float)
{
	float elevate = -m_oPosition.y + m_oWaypoint.y;
	TMath::Clip(elevate, -1.0f, 1.0f);
	Command_Elevate(-elevate);
	m_fBalloonSwayModifier = std::fabs(-m_oPosition.y + m_oWaypoint.y) / m_fElevateArrivalDown;
	TMath::Clip(m_fBalloonSwayModifier, 0.0f, 1.0f);
	if (m_bArrivalComplete)
		m_eState = STATE_LANDED;
	return m_bArrivalComplete;
}

bool ABalloonSteer::DoState_Takeoff(float)
{
	float elevate = (-m_oPosition.y + m_oWaypoint.y) / 7.0f;
	TMath::Clip(elevate, -1.0f, 1.0f);
	Command_Elevate(-elevate);
	m_fBalloonSwayModifier = std::fabs(-m_oPosition.y + m_oWaypoint.y) / m_fElevateArrivalUp;
	TMath::Clip(m_fBalloonSwayModifier, 0.0f, 1.0f);
	m_fBalloonSwayModifier = -m_fBalloonSwayModifier + 1.0f;
	return m_bArrivalComplete;
}

#include "game/ALiftAnimation.h"

#include "game/AParkManager.h"
#include "game/AParkTime.h"
#include "game/ASaveData.h"
#include "game/AUnitFactoryUnitType.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TSystem;

JPOG_DEFINE_CLASS(ALiftAnimation, ABuildingAnimation)

const float ALiftAnimation::m_cfArrivalDelay = 2.0f;
const int ALiftAnimation::scm_MaxAllowedUsersInLift = 255;

namespace
{

float GetTime()
{
	return AParkManager::GetParkTime()->GetTotalParkTime();
}

} // namespace

ALiftAnimation::ALiftAnimation() : m_uiState(STATE_LOWER), m_bHasJustStarted(false)
{
}

ALiftAnimation::~ALiftAnimation() = default;

ALiftAnimation::State ALiftAnimation::GetState() const
{
	return static_cast<State>(m_uiState);
}

void ALiftAnimation::SetState(State state)
{
	m_uiState = state;
}

void ALiftAnimation::Create(AUnitBuilding& building, int index, const PProperties* properties)
{
	ABuildingAnimation::Create(building, index, properties);
	TCString up;
	TCString down;
	int number = 0;
	if (AUnitFactoryUnitType::GetUnitAttribute(number, "Num", properties))
	{
		up.Format("Lift%i_up", number);
		down.Format("Lift%i_dn", number);
	}
	else
	{
		up = "Lift_up";
		down = "Lift_dn";
	}
	m_sUpName = TSystem::GetCStringPool()->Get(up);
	m_sDownName = TSystem::GetCStringPool()->Get(down);
	AUnitFactoryUnitType::GetUnitAttribute(m_fCloseTime, "LiftCloseTime", properties);
	AUnitFactoryUnitType::GetUnitAttribute(m_fMoveTime, "LiftMoveTime", properties);
	AUnitFactoryUnitType::GetUnitAttribute(m_fArrivalDelay, "LiftArrivalDelay", properties);
	int maxUsers = 0;
	AUnitFactoryUnitType::GetUnitAttribute(maxUsers, "MaxLiftUsers", properties);
	if (maxUsers > 0 && maxUsers < scm_MaxAllowedUsersInLift)
		m_uiMaxUsers = static_cast<unsigned char>(maxUsers);
}

bool ALiftAnimation::DoesSerialise()
{
	return true;
}

bool ALiftAnimation::Serialise(ASaveData& data)
{
	data.PutValue("State", static_cast<int>(m_uiState));
	data.PutValue("AnimJustStarted", static_cast<int>(m_bHasJustStarted));
	data.PutValue("ArrivalLockTime", m_fStateTime);
	data.PutValue("LockedUserCount", m_uiNumUsers);
	return true;
}

bool ALiftAnimation::Deserialise(ASaveData& data)
{
	int value = 0;
	data.GetValue("State", value);
	m_uiState = value & 7;
	data.GetValue("AnimJustStarted", value);
	m_bHasJustStarted = value & 1;
	data.GetValue("ArrivalLockTime", m_fStateTime);
	data.GetValue("LockedUserCount", m_uiNumUsers);
	return true;
}

void ALiftAnimation::Update(float)
{
	if (m_bHasJustStarted)
	{
		m_bHasJustStarted = false;
		return;
	}
	switch (GetState())
	{
	case STATE_RISING:
	case STATE_SINKING:
	{
		const bool isRising = GetState() == STATE_RISING;
		if (isRising ? IsFinishedRaising() : IsFinishedLowering())
		{
			SetState(isRising ? STATE_ARRIVED_UPPER : STATE_ARRIVED_LOWER);
			m_fStateTime = GetTime() + m_fArrivalDelay;
		}
		break;
	}
	case STATE_ARRIVED_UPPER:
		if (m_fStateTime < GetTime())
			SetState(STATE_UPPER);
		break;
	case STATE_ARRIVED_LOWER:
		if (m_fStateTime < GetTime())
			SetState(STATE_LOWER);
		break;
	default:
		break;
	}
}

bool ALiftAnimation::DoesMatchAnimationName(const TCString& name)
{
	return m_sUpName.GetCString().CompareNoCase(name.GetString(0), -1) == 0 ||
	       m_sDownName.GetCString().CompareNoCase(name.GetString(0), -1) == 0;
}

int ALiftAnimation::GetPathCodeForName(TPCString& name)
{
	const TCString& path = name.GetCString();
	if (path.CompareNoCase("AtLower", -1) == 0)
		return PATH_AT_LOWER;
	if (path.CompareNoCase("ToUpper", -1) == 0)
		return PATH_TO_UPPER;
	if (path.CompareNoCase("AtUpper", -1) == 0)
		return PATH_AT_UPPER;
	if (path.CompareNoCase("ToLower", -1) == 0)
		return PATH_TO_LOWER;
	return -1;
}

bool ALiftAnimation::CanBoard() const
{
	return m_uiNumUsers < m_uiMaxUsers && m_fStateTime + m_fCloseTime > GetTime();
}

bool ALiftAnimation::CanPathUserEnter(AUnit&, int code)
{
	if (code == PATH_AT_LOWER)
	{
		if (GetState() == STATE_BOARDING_LOWER)
			return CanBoard();
		if (GetState() == STATE_UPPER)
			LowerLift();
		return GetState() == STATE_LOWER || GetState() == STATE_ARRIVED_LOWER;
	}
	if (code == PATH_AT_UPPER)
	{
		if (GetState() == STATE_BOARDING_UPPER)
			return CanBoard();
		if (GetState() == STATE_LOWER)
			RaiseLift();
		return GetState() == STATE_UPPER || GetState() == STATE_ARRIVED_UPPER;
	}
	return m_fStateTime + m_fMoveTime < GetTime();
}

bool ALiftAnimation::CanPathUserExit(AUnit&, int code)
{
	const State state = GetState();
	if (code == PATH_TO_UPPER)
		return state == STATE_UPPER || state == STATE_ARRIVED_UPPER || state == STATE_BOARDING_UPPER;
	if (code == PATH_TO_LOWER)
		return state == STATE_LOWER || state == STATE_ARRIVED_LOWER || state == STATE_BOARDING_LOWER;
	return true;
}

void ALiftAnimation::PathUserEnter(AUnit&, int code)
{
	const State state = GetState();
	switch (code)
	{
	case PATH_AT_LOWER:
	case PATH_AT_UPPER:
		SetState(code == PATH_AT_LOWER ? STATE_BOARDING_LOWER : STATE_BOARDING_UPPER);
		m_fStateTime = GetTime();
		++m_uiNumUsers;
		break;
	case PATH_TO_UPPER:
		if (state == STATE_LOWER || state == STATE_BOARDING_LOWER || state == STATE_ARRIVED_LOWER)
			RaiseLift();
		break;
	case PATH_TO_LOWER:
		if (state == STATE_UPPER || state == STATE_BOARDING_UPPER || state == STATE_ARRIVED_UPPER)
			LowerLift();
		break;
	default:
		break;
	}
}

void ALiftAnimation::PathUserExit(AUnit&, int)
{
}

void ALiftAnimation::RaiseLift()
{
	SetState(STATE_RISING);
	m_bHasJustStarted = true;
	PlayAnimation(m_sUpName, false, true);
	m_uiNumUsers = 0;
}

void ALiftAnimation::LowerLift()
{
	SetState(STATE_SINKING);
	m_bHasJustStarted = true;
	PlayAnimation(m_sDownName, false, true);
	m_uiNumUsers = 0;
}

bool ALiftAnimation::IsFinishedRaising() const
{
	return !IsAnimationPlaying(m_sUpName);
}

bool ALiftAnimation::IsFinishedLowering() const
{
	return !IsAnimationPlaying(m_sDownName);
}

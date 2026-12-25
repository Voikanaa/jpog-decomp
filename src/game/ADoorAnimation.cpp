#include "game/ADoorAnimation.h"

#include "game/ASaveData.h"
#include "game/ASoundManager.h"
#include "game/ASteer.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitFactoryUnitType.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TSystem;

JPOG_DEFINE_CLASS(ADoorAnimation, ABuildingAnimation)

ADoorAnimation::ADoorAnimation() : m_uiState(STATE_CLOSED), m_bIsWaitedFor(false), m_bIsHeldOpen(false)
{
}

ADoorAnimation::~ADoorAnimation() = default;

ADoorAnimation::State ADoorAnimation::GetState() const
{
	return static_cast<State>(m_uiState);
}

void ADoorAnimation::SetState(State state)
{
	m_uiState = state;
}

void ADoorAnimation::Create(AUnitBuilding& building, int index, const PProperties* properties)
{
	ABuildingAnimation::Create(building, index, properties);
	TCString open;
	TCString close;
	int number = 0;
	if (AUnitFactoryUnitType::GetUnitAttribute(number, "Num", properties))
	{
		open.Format("door%i_up", number);
		close.Format("door%i_dn", number);
	}
	else
	{
		open = "door_up";
		close = "door_dn";
	}
	m_sOpenName = TSystem::GetCStringPool()->Get(open);
	m_sCloseName = TSystem::GetCStringPool()->Get(close);
	int isWaitedFor = 0;
	if (AUnitFactoryUnitType::GetUnitAttribute(isWaitedFor, "MakeWait", properties))
		m_bIsWaitedFor = isWaitedFor & 1;
	TPCString sound;
	if (AUnitFactoryUnitType::GetUnitAttribute(sound, "SoundOpen", properties))
		m_iOpenSound = ASoundManager::FindSampleByEnumName(sound);
	if (AUnitFactoryUnitType::GetUnitAttribute(sound, "SoundClose", properties))
		m_iCloseSound = ASoundManager::FindSampleByEnumName(sound);
}

bool ADoorAnimation::DoesSerialise()
{
	return true;
}

bool ADoorAnimation::Serialise(ASaveData& data)
{
	data.PutValue("State", static_cast<int>(m_uiState));
	data.PutValue("Requests", static_cast<int>(m_uiNumRequests));
	return true;
}

bool ADoorAnimation::Deserialise(ASaveData& data)
{
	int value = 0;
	data.GetValue("State", value);
	m_uiState = value & 3;
	data.GetValue("Requests", value);
	m_uiNumRequests = static_cast<unsigned char>(value);
	PlayAnimationInstant(value > 0 ? m_sOpenName : m_sCloseName);
	return true;
}

void ADoorAnimation::Update(float)
{
	if (GetState() == STATE_OPENING)
	{
		if (!IsFinishedRaising())
			return;
		SetState(STATE_OPEN);
		if (m_bIsHeldOpen)
			m_bIsHeldOpen = false;
		else if (m_uiNumRequests == 0)
			LowerDoor();
	}
	else if (GetState() == STATE_CLOSING && IsFinishedLowering())
	{
		SetState(STATE_CLOSED);
		if (m_uiNumRequests != 0)
			RaiseDoor();
	}
}

bool ADoorAnimation::DoesMatchAnimationName(const TCString& name)
{
	return m_sOpenName.GetCString().CompareNoCase(name.GetString(0), -1) == 0 ||
	       m_sCloseName.GetCString().CompareNoCase(name.GetString(0), -1) == 0;
}

bool ADoorAnimation::CanPathUserEnter(AUnit&, int)
{
	if (!m_bIsWaitedFor)
		return true;
	if (GetState() == STATE_CLOSED)
	{
		m_bIsHeldOpen = true;
		RaiseDoor();
	}
	return GetState() == STATE_OPEN;
}

bool ADoorAnimation::CanPathUserExit(AUnit&, int)
{
	return true;
}

void ADoorAnimation::PathUserEnter(AUnit&, int)
{
	RequestDoorOpen();
}

void ADoorAnimation::PathUserExit(AUnit&, int)
{
	StopRequestingDoorOpen();
}

void ADoorAnimation::RequestDoorOpen()
{
	++m_uiNumRequests;
	if (m_uiNumRequests == 1 && GetState() == STATE_CLOSED)
		RaiseDoor();
}

void ADoorAnimation::StopRequestingDoorOpen()
{
	--m_uiNumRequests;
	if (m_uiNumRequests == 0 && GetState() == STATE_OPEN)
		LowerDoor();
}

void ADoorAnimation::ForceDoorOpen()
{
	if (m_uiNumRequests == 0)
		RequestDoorOpen();
}

void ADoorAnimation::ForceDoorClosed()
{
	if (m_uiNumRequests == 0)
		return;
	m_uiNumRequests = 1;
	StopRequestingDoorOpen();
}

void ADoorAnimation::ForceDoorOpenRepeat()
{
	m_uiNumRequests = 0;
	SetState(STATE_CLOSED);
	RequestDoorOpen();
}

void ADoorAnimation::ForceDoorClosedRepeat()
{
	m_uiNumRequests = 1;
	SetState(STATE_OPEN);
	StopRequestingDoorOpen();
}

bool ADoorAnimation::IsFinishedRaising() const
{
	return !IsAnimationPlaying(m_sOpenName);
}

bool ADoorAnimation::IsFinishedLowering() const
{
	return !IsAnimationPlaying(m_sCloseName);
}

void ADoorAnimation::RaiseDoor()
{
	SetState(STATE_OPENING);
	PlayAnimation(m_sOpenName, false, true);
	if (m_iOpenSound != -1)
		ASoundManager::GetInstance()->PlaySound3D(m_iOpenSound, GetOwnerBuilding().GetSteer().GetPosition(), 0, 1.0f);
}

void ADoorAnimation::LowerDoor()
{
	SetState(STATE_CLOSING);
	PlayAnimation(m_sCloseName, false, true);
	if (m_iCloseSound != -1)
		ASoundManager::GetInstance()->PlaySound3D(m_iCloseSound, GetOwnerBuilding().GetSteer().GetPosition(), 0, 1.0f);
}

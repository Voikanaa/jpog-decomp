#include "game/AParkEvent.h"

#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/ALocale.h"
#include "game/AModalDialogState.h"
#include "game/AParkEventSystem.h"
#include "game/AParkManager.h"
#include "game/ARootStateController.h"
#include "game/ASaveData.h"
#include "game/AUnit.h"
#include "game/AUnitManager.h"
#include "game/ParkState.h"
#include "toshi/render/DefineClass.h"

#include <array>
#include <new>

using Toshi::TClass;
using Toshi::TLString;
using Toshi::TManagedPtr;
using Toshi::TObject;
using Toshi::TVector3;

JPOG_DEFINE_CLASS_WITH_VERSION(AParkEvent, TObject, 0x10001)
JPOG_DEFINE_CLASS_WITH_VERSION(AParkEventUnit, AParkEvent, 0x10001)
JPOG_DEFINE_CLASS_WITH_VERSION(AParkEventLocation, AParkEvent, 0x10001)

namespace
{

// The messages of the park's owners are in one folder.
bool IsOwner(int sender)
{
	return sender == AParkEventInfo::SENDER_LUDLOW || sender == AParkEventInfo::SENDER_HAMMOND ||
	       sender == AParkEventInfo::SENDER_8 || sender == AParkEventInfo::SENDER_9;
}

} // namespace

AParkEvent::AParkEvent()
    : m_pInfo(nullptr), m_fTime(0.0f), m_pValues(nullptr), m_iNumValues(0), m_bIsRead(false), m_eAction(ACTION_NONE),
      m_eMovie(AGameController::MOVIE_NONE)
{
}

AParkEvent::AParkEvent(AParkEventInfo* info, const TLString& message, float time, const PPropertyValue* values,
                       int numValues)
    : m_pInfo(info), m_sMessage(message), m_fTime(time), m_pValues(nullptr), m_iNumValues(numValues), m_bIsRead(false),
      m_eAction(ACTION_NONE), m_eMovie(AGameController::MOVIE_NONE)
{
	if (numValues > 0)
	{
		m_pValues = new PPropertyValue[numValues];
		for (int i = 0; i < numValues; ++i)
			m_pValues[i] = values[i];
	}
	if (m_pInfo->m_pDialog != nullptr)
		m_eAction = ACTION_GO_TO;
}

AParkEvent::~AParkEvent()
{
	delete[] m_pValues;
}

bool AParkEvent::Serialise(ASaveData& data)
{
	data.PutValue("EventID", m_pInfo->m_iId);
	data.PutValue("Message", m_sMessage);
	data.PutValue("TriggerTime", m_fTime);
	data.PutValue("ParamCount", m_iNumValues);
	data.PutValue("Read", m_bIsRead);
	for (int i = 0; i < m_iNumValues; ++i)
		data.PutValue("Param", m_pValues[i]);
	data.PutValue("ActionType", static_cast<int>(m_eAction));
	data.PutValue("MovieEnum", static_cast<unsigned int>(m_eMovie));
	return true;
}

bool AParkEvent::Deserialise(ASaveData& data)
{
	int event = 0;
	data.GetValue("EventID", event);
	data.GetValue("Message", m_sMessage);
	data.GetValue("TriggerTime", m_fTime);
	data.GetValue("ParamCount", m_iNumValues);
	data.GetValue("Read", m_bIsRead);
	delete[] m_pValues;
	m_pValues = new PPropertyValue[m_iNumValues];
	for (int i = 0; i < m_iNumValues; ++i)
		data.GetValue("Param", m_pValues[i]);
	m_pInfo = AParkEventSystem::GetParkEventSystem()->GetParkEventInfo(event);
	if (data.GetClassVersionMinor(m_sClass) == 0)
	{
		m_eMovie = AGameController::MOVIE_NONE;
		if (m_pInfo->m_pDialog != nullptr)
			m_eAction = ACTION_GO_TO;
		return true;
	}
	int action = 0;
	data.GetValue("ActionType", action);
	m_eAction = static_cast<ActionType>(action);
	unsigned int movie = 0;
	data.GetValue("MovieEnum", movie);
	m_eMovie = static_cast<AGameController::MOVIE>(movie);
	return true;
}

bool AParkEvent::CanDoAction(ActionType& type)
{
	type = m_eAction;
	return m_eAction == ACTION_MOVIE || (m_eAction == ACTION_GO_TO && m_pInfo->m_pDialog != nullptr);
}

void AParkEvent::DoAction()
{
	if (m_eAction == ACTION_GO_TO && m_pInfo->m_pDialog != nullptr)
		jpog::GetRootStateController().GetCurrentGameState().TransferControl(new AModalDialogState(m_pInfo->m_pDialog));
	else if (m_eAction == ACTION_MOVIE)
		jpog::QueueMovie(static_cast<jpog::GameMovie>(m_eMovie), 0.0f);
}

bool AParkEvent::Unknown1C()
{
	return false;
}

void AParkEvent::Unknown20()
{
}

bool AParkEvent::IsInSameFolder(const AParkEvent* other) const
{
	const int sender = m_pInfo->m_iSender;
	const int otherSender = other->m_pInfo->m_iSender;
	return sender == otherSender || (IsOwner(sender) && IsOwner(otherSender));
}

AParkEventUnit::AParkEventUnit()
{
	m_eAction = ACTION_GO_TO;
}

AParkEventUnit::AParkEventUnit(AParkEventInfo* info, const TLString& message, float time, const PPropertyValue* values,
                               int numValues, TManagedPtr<AUnitProxy> unit)
    : AParkEvent(info, message, time, values, numValues), m_pUnit(unit)
{
	m_eAction = ACTION_GO_TO;
}

AParkEventUnit::~AParkEventUnit() = default;

bool AParkEventUnit::Serialise(ASaveData& data)
{
	if (!AParkEvent::Serialise(data))
		return false;
	const AUnit* unit = m_pUnit->GetUnit();
	data.PutValue("Unit", unit != nullptr ? static_cast<int>(unit->GetUID()) : 0);
	return true;
}

bool AParkEventUnit::Deserialise(ASaveData& data)
{
	if (!AParkEvent::Deserialise(data))
		return false;
	int unit = 0;
	data.GetValue("Unit", unit);
	AUnitManager::GetUnitManager()->UnitRetrieveByUID(static_cast<unsigned int>(unit), m_pUnit);
	m_eAction = ACTION_GO_TO;
	return true;
}

TLString AParkEvent::GetText() const
{
	constexpr int MAX_VALUES = 10;
	if (m_iNumValues == 0)
		return m_sMessage;
	std::array<PPropertyValue, MAX_VALUES> values;
	for (int i = 0; i < m_iNumValues; ++i)
	{
		// A list in Events.ini has the text for each number.
		PPropertyValue& text = m_pInfo->m_aValues[i];
		const bool isList = text.IsType(PPropertyValue::TYPE_ARRAY);
		values[i] = isList ? text.GetArray()->GetValues()[m_pValues[i].GetInteger()] : m_pValues[i];
	}
	return ALocale::FormatTags(m_sMessage, m_iNumValues, values.data());
}

bool AParkEventUnit::CanDoAction(ActionType& type)
{
	type = m_eAction;
	return m_pUnit->GetUnit() != nullptr;
}

void AParkEventUnit::DoAction()
{
	AUnit* unit = m_pUnit ? m_pUnit->GetUnit() : nullptr;
	if (unit != nullptr)
		unit->TransferControlJumpToUnit();
}

const TManagedPtr<AUnitProxy>& AParkEventUnit::GetUnit() const
{
	return m_pUnit;
}

AParkEventLocation::AParkEventLocation()
{
	m_eAction = ACTION_GO_TO;
}

AParkEventLocation::AParkEventLocation(AParkEventInfo* info, const TLString& message, float time,
                                       const PPropertyValue* values, int numValues, TVector3 position)
    : AParkEvent(info, message, time, values, numValues), m_oPosition(position)
{
	m_eAction = ACTION_GO_TO;
}

AParkEventLocation::~AParkEventLocation() = default;

bool AParkEventLocation::Serialise(ASaveData& data)
{
	if (!AParkEvent::Serialise(data))
		return false;
	data.PutValue("Location", m_oPosition);
	return true;
}

bool AParkEventLocation::Deserialise(ASaveData& data)
{
	if (!AParkEvent::Deserialise(data))
		return false;
	data.GetValue("Location", m_oPosition);
	m_eAction = ACTION_GO_TO;
	return true;
}

bool AParkEventLocation::CanDoAction(ActionType& type)
{
	type = m_eAction;
	return true;
}

void AParkEventLocation::DoAction()
{
	jpog::GetCameraManager()->GetActiveCamera()->SetFocalPoint(m_oPosition, false);
}

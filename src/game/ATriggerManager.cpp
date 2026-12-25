#include "game/ATriggerManager.h"

#include "game/SaveLists.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TEmitter;
using Toshi::TObject;

JPOG_DEFINE_CLASS(ATriggerManager, TObject)

ATriggerManager::ATriggerManager() = default;

ATriggerManager::~ATriggerManager()
{
	m_oTriggers.DeleteAll();
}

bool ATriggerManager::OnUpdate(float)
{
	for (ATrigger* trigger = m_oTriggers.Begin(); trigger != m_oTriggers.End(); trigger = trigger->Next())
	{
		if (trigger->IsTriggered())
		{
			ATriggerEvent event;
			trigger->m_oEmitter.Throw(&event);
		}
	}
	return true;
}

bool ATriggerManager::Serialise(ASaveData& data)
{
	jpog::SaveList(data, m_oTriggers);
	return true;
}

bool ATriggerManager::Deserialise(ASaveData& data)
{
	m_oTriggers.DeleteAll();
	jpog::LoadList(data, m_oTriggers);
	return true;
}

int ATriggerManager::AddTrigger(ATrigger* trigger)
{
	trigger->m_iId = m_oTriggers.Count();
	m_oTriggers.InsertTail(trigger);
	return trigger->m_iId;
}

void ATriggerManager::DeleteTrigger(const int& index)
{
	if (ATrigger* trigger = GetTriggerNodeFromIndex(index)) // the original crashes if there is none
	{
		m_oTriggers.Remove(trigger);
		delete trigger;
	}
}

void ATriggerManager::DeleteTrigger(const TCString& name)
{
	if (ATrigger* trigger = GetTriggerFromName(name))
	{
		m_oTriggers.Remove(trigger);
		delete trigger;
	}
}

int ATriggerManager::GetTriggerCount()
{
	return m_oTriggers.Count();
}

ATrigger* ATriggerManager::GetTriggerFromIndex(const int& index)
{
	return GetTriggerNodeFromIndex(index);
}

// Quirk of the original: finds the first trigger with any other name, as it takes "not equal" for "equal". Nothing in
// the game uses names.
ATrigger* ATriggerManager::GetTriggerFromName(const TCString& name)
{
	for (ATrigger* trigger = m_oTriggers.Begin(); trigger != m_oTriggers.End(); trigger = trigger->Next())
		if (trigger->m_sName.CompareNoCase(name.GetString(0), -1) != 0)
			return trigger;
	return nullptr;
}

TEmitter<ATrigger, ATriggerEvent>& ATriggerManager::GetTriggerEventEmitter(const int& index)
{
	return GetTriggerNodeFromIndex(index)->m_oEmitter;
}

TEmitter<ATrigger, ATriggerEvent>& ATriggerManager::GetTriggerEventEmitter(const TCString& name)
{
	return GetTriggerFromName(name)->m_oEmitter;
}

ATrigger* ATriggerManager::GetTriggerNodeFromIndex(const int& index)
{
	if (index >= m_oTriggers.Count())
		return nullptr;
	ATrigger* trigger = m_oTriggers.Begin();
	for (int i = 0; i < index; ++i)
		trigger = trigger->Next();
	return trigger;
}

#include "game/AParkEventSystem.h"

#include "game/AConstants.h"
#include "game/AFeatureInfo.h"
#include "game/AParkManager.h"
#include "game/AParkTime.h"
#include "game/ASaveData.h"
#include "game/ASoundManager.h"
#include "game/ParkState.h"
#include "ppropertyparser/PProperties.h"
#include "ppropertyparser/PPropertyReader.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/strings/TWStringPool.h"
#include "toshi/render/DefineClass.h"

#include <cstddef>
#include <cstdlib>
#include <new>

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TLString;
using Toshi::TManagedPtr;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TQList;
using Toshi::TSystem;
using Toshi::TTask;
using Toshi::TVector3;

JPOG_DEFINE_CLASS_WITH_VERSION(AParkEventSystem, TTask, 0x20000)

float AParkEventSystem::ms_fMessageLifeTime[AParkEventInfo::PRIORITY_COUNT] = {120.0f, 240.0f, 240.0f};

namespace
{

constexpr float SILENT_TIME = 0.1f; // of a new park

// The sounds of a message for each sender; the next one is for those of high priority.
constexpr int MESSAGE_SOUNDS[] = {0x21F, 0x221, 0x223, 0x227, 0x22B, 0x225, 0x227, 0x229};

TPCString Pooled(const char* text)
{
	return TSystem::GetCStringPool()->Get(text);
}

float GetTime()
{
	return AParkManager::GetParkTime()->GetTotalParkTime();
}

template <class Condition> void RemoveEventsIf(AParkEventSystem& events, const Condition& condition)
{
	const auto& folders = events.GetFolders();
	AParkEventSystem::Folder* folder = folders.Begin();
	while (folder != folders.End())
	{
		// The folder goes with its last message.
		AParkEventSystem::Folder* nextFolder = folder->Next();
		const AParkEvent* end = folder->m_oEvents.End();
		AParkEvent* event = folder->m_oEvents.Begin();
		while (event != end)
		{
			AParkEvent* next = event->Next();
			if (condition(*event))
				events.RemoveEvent(event);
			event = next;
		}
		folder = nextFolder;
	}
}

// Whether the filter is for this event.
bool Matches(const AParkEventFilter& filter, const AParkEvent& event, const PPropertyValue* values)
{
	if (event.GetInfo().m_iId != filter.m_iEvent)
		return false;
	for (int i = 0; i < filter.m_aMatchingValues.GetNumElements(); ++i)
	{
		const int index = filter.m_aMatchingValues[i];
		if (event.GetValue(index) != values[index])
			return false;
	}
	return true;
}

int CountProperties(const PProperties& properties, const TPCString& name)
{
	int count = 0;
	TQList<PProperties::PProperty>::Iterator position = properties.Begin();
	while (properties.FindProperty(name, position) != nullptr)
		++count;
	return count;
}

void LoadMessages(const PProperties& properties, AParkEventInfo& info)
{
	const TPCString name = Pooled("message");
	info.m_aMessages.Resize(CountProperties(properties, name));
	TQList<PProperties::PProperty>::Iterator position = properties.Begin();
	while (const PProperties::PProperty* property = properties.FindProperty(name, position))
	{
		const TPCString& count = property->GetName().GetSubName();
		AParkEventInfo::Message message{count->IsEmpty() ? 1 : std::atoi(count->GetString(0)), TLString()};
		const PPropertyValue& value = *property->GetValue();
		if (value.IsType(PPropertyValue::TYPE_TPCSTRING))
			message.text = TSystem::GetLocale()->Get(value.GetTPCString());
		else if (value.IsType(PPropertyValue::TYPE_TLSTRING))
			message.text = value.GetTLString();
		else
			continue;
		info.m_aMessages.Push(message);
	}
}

void LoadValues(const PProperties& properties, AParkEventInfo& info)
{
	const TPCString name = Pooled("param");
	const int count = CountProperties(properties, name);
	info.m_aValues.Resize(count);
	for (int i = 0; i < count; ++i)
		info.m_aValues.Push(PPropertyValue());
	TQList<PProperties::PProperty>::Iterator position = properties.Begin();
	while (const PProperties::PProperty* property = properties.FindProperty(name, position))
	{
		const TPCString& number = property->GetName().GetSubName();
		if (number->IsEmpty())
			continue;
		const int index = std::atoi(number->GetString(0)) - 1;
		if (index < 0 || index >= count) // not checked in the original
			continue;
		const PPropertyValue& value = *property->GetValue();
		if (value.IsType(PPropertyValue::TYPE_TPCSTRING))
		{
			const Toshi::TWString text(value.GetTPCString()->GetString(0));
			info.m_aValues[index] = TSystem::GetWStringPool()->Get(text.GetString(0));
		}
		else if (value.IsType(PPropertyValue::TYPE_ARRAY) &&
		         value.GetArray()->CanBeTypeArray(PPropertyValue::TYPE_TLSTRING, -1))
			info.m_aValues[index].SetArray(value.GetArray());
	}
}

// An unknown name gives the first event, as in the original.
void AddFilter(AParkEventSystem& events, AParkEventInfo& info, const TPCString& name,
               const PPropertyValueArray* matchingValues)
{
	auto* filter = new AParkEventFilter(events.EventNameToId(name));
	for (int i = 0; matchingValues != nullptr && i < matchingValues->GetValues().GetNumElements(); ++i)
		filter->m_aMatchingValues.Push(matchingValues->GetValues()[i].GetInteger() - 1);
	info.m_oFilters.InsertTail(filter);
}

void LoadFilters(AParkEventSystem& events, const PProperties& properties, AParkEventInfo& info)
{
	const TPCString name = Pooled("delete");
	TQList<PProperties::PProperty>::Iterator position = properties.Begin();
	while (const PProperties::PProperty* property = properties.FindProperty(name, position))
	{
		const PPropertyValue& value = *property->GetValue();
		if (value.IsType(PPropertyValue::TYPE_PROPS))
		{
			const PProperties& filter = *value.GetProperties();
			const PPropertyValue* event = filter.GetRequiredProperty(Pooled("event"), PPropertyValue::TYPE_TPCSTRING);
			if (event == nullptr)
				continue;
			const PPropertyValue* matching =
			    filter.GetOptionalProperty(Pooled("matchparams"), PPropertyValue::TYPE_ARRAY);
			const PPropertyValueArray* numbers = matching != nullptr ? matching->GetArray() : nullptr;
			if (numbers == nullptr || numbers->CanBeTypeArray(PPropertyValue::TYPE_INT, -1))
				AddFilter(events, info, event->GetTPCString(), numbers);
		}
		else if (value.IsType(PPropertyValue::TYPE_ARRAY) &&
		         value.GetArray()->CanBeTypeArray(PPropertyValue::TYPE_TPCSTRING, -1))
		{
			const Toshi::TArray<PPropertyValue>& names = value.GetArray()->GetValues();
			for (int i = 0; i < names.GetNumElements(); ++i)
				AddFilter(events, info, names[i].GetTPCString(), nullptr);
		}
	}
}

} // namespace

AParkEventSystem::AParkEventSystem()
    : m_oEventAdded(this), m_oEventRemoved(this), m_oFolderAdded(this), m_oFolderRemoved(this), m_fExpiryCheckTime(0.0f)
{
}

AParkEventSystem::~AParkEventSystem()
{
	m_oFolders.DeleteAll();
	m_oFolderRemoved.Throw(nullptr);
}

bool AParkEventSystem::OnCreate()
{
	LoadEventInfo();
	return TTask::OnCreate();
}

bool AParkEventSystem::OnUpdate(float deltaTime)
{
	TTask::OnUpdate(deltaTime);
	m_fExpiryCheckTime -= deltaTime;
	if (m_fExpiryCheckTime < 0.0f)
	{
		m_fExpiryCheckTime = AConstants::GetFloatConstant(AConstantTypes::ParkEventCheckForExpiredMailPeriod);
		RemoveExpiredEvents();
	}
	for (DelayedEvent* event = m_oDelayedEvents.Begin(); event != m_oDelayedEvents.End(); event = event->Next())
	{
		event->m_fTime += deltaTime;
		if (event->m_fTime < event->m_fDelay)
			continue;
		AddEvent(event->m_pEvent);
		m_oDelayedEvents.Remove(event);
		delete event;
		break;
	}
	return true;
}

void AParkEventSystem::OnDestroy()
{
	TTask::OnDestroy();
}

void AParkEventSystem::OnActivate()
{
	TTask::OnActivate();
}

void AParkEventSystem::OnDeactivate()
{
	TTask::OnDeactivate();
}

bool AParkEventSystem::Serialise(ASaveData& data)
{
	data.StartSubSection("ParkEvents");
	SerialiseFolders(data);
	data.EndSubSection("ParkEvents");
	return true;
}

bool AParkEventSystem::SerialiseFolders(ASaveData& data)
{
	data.PutValue("NumFolders", m_oFolders.Count());
	for (Folder* folder = m_oFolders.Begin(); folder != m_oFolders.End(); folder = folder->Next())
	{
		data.StartSubSection("Folder");
		data.PutValue("Priority", folder->m_iPriority);
		data.PutValue("Type", folder->m_iSender);
		SerialiseMessages(data, folder);
		data.EndSubSection("Folder");
	}
	return true;
}

bool AParkEventSystem::SerialiseMessages(ASaveData& data, Folder* folder)
{
	data.PutValue("NumEvents", folder->m_oEvents.Count());
	for (AParkEvent* event = folder->m_oEvents.Begin(); event != folder->m_oEvents.End(); event = event->Next())
	{
		data.StartSubSection("Message");
		data.PutValue("Type", Pooled(event->GetClass().GetName()));
		event->Serialise(data);
		data.EndSubSection("Message");
	}
	return true;
}

bool AParkEventSystem::Deserialise(ASaveData& data)
{
	data.StartSubSection("ParkEvents");
	DeserialiseFolders(data);
	data.EndSubSection("ParkEvents");
	return true;
}

bool AParkEventSystem::DeserialiseFolders(ASaveData& data)
{
	m_oFolders.DeleteAll();
	m_oFolderRemoved.Throw(nullptr);
	const bool hasCount = data.GetClassVersionMajor(m_sClass) >= 2;
	int count = 0;
	if (hasCount)
		data.GetValue("NumFolders", count);
	for (int i = 0; hasCount ? i < count : !data.IsEndOfSubSection(); ++i)
	{
		data.StartSubSection("Folder");
		int priority = 0;
		data.GetValue("Priority", priority);
		int sender = 0;
		data.GetValue("Type", sender);
		auto* folder = new Folder(priority, sender);
		AddFolder(folder);
		DeserialiseMessages(data, folder);
		data.EndSubSection("Folder");
	}
	return true;
}

bool AParkEventSystem::DeserialiseMessages(ASaveData& data, Folder* folder)
{
	const bool hasCount = data.GetClassVersionMajor(m_sClass) >= 2;
	int count = 0;
	if (hasCount)
		data.GetValue("NumEvents", count);
	for (int i = 0; hasCount ? i < count : !data.IsEndOfSubSection(); ++i)
	{
		data.StartSubSection("Message");
		TPCString type;
		data.GetValue("Type", type);
		auto* event = static_cast<AParkEvent*>(TClass::Find(type->GetString(0), &AParkEvent::m_sClass)->CreateObject());
		event->Deserialise(data);
		AddEventToFolder(event, folder);
		data.EndSubSection("Message");
	}
	return true;
}

void AParkEventSystem::AddEvent(int event, bool unused1, unsigned int unused2, float unused3)
{
	AddEvent(event, nullptr, 0, unused1, unused2, unused3);
}

void AParkEventSystem::AddEvent(int event, const PPropertyValue& value, bool unused1, unsigned int unused2,
                                float unused3)
{
	AddEvent(event, &value, 1, unused1, unused2, unused3);
}

void AParkEventSystem::AddEvent(int event, const PPropertyValue& value, const PPropertyValue& value2, bool unused1,
                                unsigned int unused2, float unused3)
{
	const PPropertyValue values[] = {value, value2};
	AddEvent(event, values, 2, unused1, unused2, unused3);
}

void AParkEventSystem::AddEvent(int event, const PPropertyValue& value, const PPropertyValue& value2,
                                const PPropertyValue& value3, bool unused1, unsigned int unused2, float unused3)
{
	const PPropertyValue values[] = {value, value2, value3};
	AddEvent(event, values, 3, unused1, unused2, unused3);
}

void AParkEventSystem::AddEvent(int event, const PPropertyValue* values, int numValues, bool, unsigned int, float)
{
	AParkEventInfo& info = (*m_pEventInfo)[event];
	if (info.m_iSender == AParkEventInfo::SENDER_VIRTUAL)
	{
		ApplyFilter(&info, values);
		return;
	}
	if (!jpog::GetFeatureInfo().IsFeatureAllowed(info.m_sName))
		return;
	++info.m_iCount;
	info.m_fResetTime = GetTime() + info.m_fResetPeriod;
	const TLString message = ComputeEventMessage(info);
	if (!message.GetLocalisedString().IsEmpty())
		AddEvent(new AParkEvent(&info, message, GetTime(), values, numValues));
}

void AParkEventSystem::AddUnitEvent(int event, TManagedPtr<AUnitProxy> unit)
{
	AddUnitEvent(event, unit, nullptr, 0);
}

void AParkEventSystem::AddUnitEvent(int event, TManagedPtr<AUnitProxy> unit, const PPropertyValue& value)
{
	AddUnitEvent(event, unit, &value, 1);
}

void AParkEventSystem::AddUnitEvent(int event, TManagedPtr<AUnitProxy> unit, const PPropertyValue& value,
                                    const PPropertyValue& value2)
{
	const PPropertyValue values[] = {value, value2};
	AddUnitEvent(event, unit, values, 2);
}

void AParkEventSystem::AddUnitEvent(int event, TManagedPtr<AUnitProxy> unit, const PPropertyValue& value,
                                    const PPropertyValue& value2, const PPropertyValue& value3)
{
	const PPropertyValue values[] = {value, value2, value3};
	AddUnitEvent(event, unit, values, 3);
}

void AParkEventSystem::AddUnitEvent(int event, TManagedPtr<AUnitProxy> unit, const PPropertyValue* values,
                                    int numValues)
{
	if (jpog::AreParkEventsDisabled())
		return;
	AParkEventInfo& info = (*m_pEventInfo)[event];
	if (info.m_iSender == AParkEventInfo::SENDER_VIRTUAL)
	{
		ApplyFilter(&info, values, unit);
		return;
	}
	++info.m_iCount;
	info.m_fResetTime = GetTime() + info.m_fResetPeriod;
	const TLString message = ComputeEventMessage(info);
	if (!message.GetLocalisedString().IsEmpty())
		AddEvent(new AParkEventUnit(&info, message, GetTime(), values, numValues, unit));
}

void AParkEventSystem::AddLocationEvent(int event, const TVector3& position)
{
	AddLocationEvent(event, position, nullptr, 0);
}

void AParkEventSystem::AddLocationEvent(int event, const TVector3& position, const PPropertyValue& value)
{
	AddLocationEvent(event, position, &value, 1);
}

void AParkEventSystem::AddLocationEvent(int event, const TVector3& position, const PPropertyValue& value,
                                        const PPropertyValue& value2)
{
	const PPropertyValue values[] = {value, value2};
	AddLocationEvent(event, position, values, 2);
}

void AParkEventSystem::AddLocationEvent(int event, const TVector3& position, const PPropertyValue& value,
                                        const PPropertyValue& value2, const PPropertyValue& value3)
{
	const PPropertyValue values[] = {value, value2, value3};
	AddLocationEvent(event, position, values, 3);
}

void AParkEventSystem::AddLocationEvent(int event, const TVector3& position, const PPropertyValue* values,
                                        int numValues)
{
	if (jpog::AreParkEventsDisabled())
		return;
	AParkEventInfo& info = (*m_pEventInfo)[event];
	++info.m_iCount;
	info.m_fResetTime = GetTime() + info.m_fResetPeriod;
	const TLString message = ComputeEventMessage(info);
	if (!message.GetLocalisedString().IsEmpty())
		AddEvent(new AParkEventLocation(&info, message, GetTime(), values, numValues, position));
}

void AParkEventSystem::RemoveEvent(AParkEvent* event)
{
	Folder* folder = FindParentFolder(event);
	folder->m_oEvents.Remove(event);
	if (folder->m_oEvents.IsEmpty())
		RemoveFolder(folder);
	else if (event->GetInfo().m_iPriority == folder->m_iPriority)
	{
		folder->m_iPriority = 0;
		for (const AParkEvent* other = folder->m_oEvents.Begin(); other != folder->m_oEvents.End();
		     other = other->Next())
			if (other->GetInfo().m_iPriority > folder->m_iPriority)
				folder->m_iPriority = other->GetInfo().m_iPriority;
	}
	m_oEventRemoved.Throw(event);
	delete event;
}

void AParkEventSystem::RemoveAllEvents()
{
	while (!m_oFolders.IsEmpty())
		RemoveFolder(m_oFolders.Begin());
	m_oEventRemoved.Throw(nullptr);
}

int AParkEventSystem::EventNameToId(const TPCString& name)
{
	for (const AParkEventInfo& info : *m_pEventInfo)
		if (info.m_sName == name)
			return info.m_iId;
	return 0;
}

void AParkEventSystem::FindEventIndex(AParkEvent* event, int& index, int& count)
{
	const Folder* folder = FindParentFolder(event);
	count = folder->m_oEvents.Count();
	index = 1;
	for (const AParkEvent* other = folder->m_oEvents.Begin(); other != folder->m_oEvents.End(); other = other->Next())
	{
		if (other == event)
			return;
		++index;
	}
	index = -1;
}

int AParkEventSystem::CountUnreadMessages()
{
	int count = 0;
	for (const Folder* folder = m_oFolders.Begin(); folder != m_oFolders.End(); folder = folder->Next())
		for (const AParkEvent* event = folder->m_oEvents.Begin(); event != folder->m_oEvents.End();
		     event = event->Next())
			if (!event->IsRead())
				++count;
	return count;
}

int AParkEventSystem::CountTotalMessages()
{
	int count = 0;
	for (const Folder* folder = m_oFolders.Begin(); folder != m_oFolders.End(); folder = folder->Next())
		count += folder->m_oEvents.Count();
	return count;
}

TLString AParkEventSystem::ComputeEventMessage(AParkEventInfo& info)
{
	const int count = info.m_aMessages.GetNumElements();
	for (int i = 0; i < count; ++i)
		if (info.m_aMessages[i].count == info.m_iCount)
			return info.m_aMessages[i].text;
	// The last one again and again. The original crashes if there is none at all.
	if (count > 0 && info.m_iCount % info.m_aMessages[count - 1].count == 0)
		return info.m_aMessages[count - 1].text;
	return TLString();
}

void AParkEventSystem::AddEvent(AParkEvent* event)
{
	if (jpog::AreParkEventsDisabled())
	{
		delete event;
		return;
	}
	ApplyFilter(&event->GetInfo(), event->GetValues());
	if (event->GetInfo().m_iSender == AParkEventInfo::SENDER_VIRTUAL)
	{
		delete event;
		return;
	}
	Folder* folder = FindMatchingFolder(event);
	if (folder != nullptr)
		AddEventToFolder(event, folder);
	else
	{
		folder = new Folder(event->GetInfo().m_iPriority, event->GetInfo().m_iSender);
		AddEventToFolder(event, folder);
		AddFolder(folder);
	}
	if (GetTime() > SILENT_TIME)
		PlayEventSound(event);
	m_oEventAdded.Throw(event);
}

void AParkEventSystem::AddEventToFolder(AParkEvent* event, Folder* folder)
{
	const int priority = event->GetInfo().m_iPriority;
	if (priority > folder->m_iPriority)
		folder->m_iPriority = priority;
	AParkEvent* next = folder->m_oEvents.Begin();
	while (next != folder->m_oEvents.End() &&
	       (priority < next->GetInfo().m_iPriority || event->GetTime() < next->GetTime()))
		next = next->Next();
	folder->m_oEvents.InsertBefore(event, next);
}

AParkEventSystem::Folder* AParkEventSystem::FindMatchingFolder(AParkEvent* event)
{
	for (Folder* folder = m_oFolders.Begin(); folder != m_oFolders.End(); folder = folder->Next())
		if (event->IsInSameFolder(folder->m_oEvents.Begin()))
			return folder;
	return nullptr;
}

AParkEventSystem::Folder* AParkEventSystem::FindParentFolder(AParkEvent* event)
{
	for (Folder* folder = m_oFolders.Begin(); folder != m_oFolders.End(); folder = folder->Next())
		if (&folder->m_oEvents == event->List())
			return folder;
	return nullptr;
}

void AParkEventSystem::RemoveExpiredEvents()
{
	RemoveEventsIf(*this,
	               [](const AParkEvent& event)
	               {
		               const float lifeTime = event.GetInfo().m_fLifeTime;
		               return lifeTime > 0.0f && GetTime() >= lifeTime + event.GetTime();
	               });
}

bool AParkEventSystem::LoadEventInfo()
{
	TPCString priorities[AParkEventInfo::PRIORITY_COUNT] = {Pooled("Low"), Pooled("Medium"), Pooled("High")};
	TPCString senders[AParkEventInfo::SENDER_COUNT] = {
	    Pooled("Grant"),  Pooled("Sattler"), Pooled("Wu"), Pooled("Arnold"), Pooled("Ludlow"), Pooled("Muldoon"),
	    Pooled("Powers"), Pooled("Hammond"), TPCString(),  TPCString(),      Pooled("Virtual")};
	const TPCString dataName = Pooled("Data");
	const TPCString lifeTimeName = Pooled("lifetime");
	PPropertyReader reader;
	PProperties properties;
	if (!reader.Load("Data/GUI/Events.ini", properties))
		return false;

	// The names first, as an event can name later ones.
	m_pEventInfo = std::make_unique<std::vector<AParkEventInfo>>(properties.GetPropertyCount());
	int event = 0;
	for (auto it = properties.Begin(); it != properties.End(); ++it)
		if (!(it->GetName().GetName() == dataName))
		{
			AParkEventInfo& info = (*m_pEventInfo)[event];
			info.m_sName = it->GetName().GetName();
			info.m_iId = event++;
		}

	event = 0;
	for (auto it = properties.Begin(); it != properties.End(); ++it)
	{
		const PPropertyValue& value = *it->GetValue();
		if (it->GetName().GetName() == dataName)
		{
			const PPropertyValue* lifeTimes =
			    value.IsType(PPropertyValue::TYPE_PROPS)
			        ? value.GetProperties()->GetRequiredProperty(lifeTimeName, PPropertyValue::TYPE_PROPS)
			        : nullptr;
			for (int i = 0; lifeTimes != nullptr && i < AParkEventInfo::PRIORITY_COUNT; ++i)
			{
				const PPropertyValue* lifeTime =
				    lifeTimes->GetProperties()->GetRequiredProperty(priorities[i], PPropertyValue::TYPE_INT);
				if (lifeTime != nullptr)
					ms_fMessageLifeTime[i] = static_cast<float>(lifeTime->GetInteger());
			}
			continue;
		}
		AParkEventInfo& info = (*m_pEventInfo)[event++];
		if (value.IsType(PPropertyValue::TYPE_ARRAY)) // type, priority and message; the game's file has none of these
		{
			const PPropertyValueArray& array = *value.GetArray();
			info.m_iSender =
			    FindStringIndex(array.GetValues()[0].GetTPCString(), senders, AParkEventInfo::SENDER_COUNT);
			info.m_iPriority =
			    FindStringIndex(array.GetValues()[1].GetTPCString(), priorities, AParkEventInfo::PRIORITY_COUNT);
			info.m_aMessages.Resize(1);
			info.m_aMessages.Push({1, TSystem::GetLocale()->Get(array.GetValues()[2].GetTPCString())});
			continue;
		}
		if (!value.IsType(PPropertyValue::TYPE_PROPS))
			continue;
		const PProperties& data = *value.GetProperties();
		const PPropertyValue* sender = data.GetRequiredProperty(Pooled("type"), PPropertyValue::TYPE_TPCSTRING);
		info.m_iSender =
		    sender != nullptr ? FindStringIndex(sender->GetTPCString(), senders, AParkEventInfo::SENDER_COUNT) : 0;
		const PPropertyValue* priority = data.GetRequiredProperty(Pooled("priority"), PPropertyValue::TYPE_TPCSTRING);
		info.m_iPriority = priority != nullptr
		                       ? FindStringIndex(priority->GetTPCString(), priorities, AParkEventInfo::PRIORITY_COUNT)
		                       : 0;
		LoadMessages(data, info);
		const PPropertyValue* reset = data.GetOptionalProperty(Pooled("reset_period"), PPropertyValue::TYPE_FLOAT);
		if (reset != nullptr)
			info.m_fResetPeriod = reset->GetFloat();
		const PPropertyValue* lifeTime = data.GetOptionalProperty(lifeTimeName, PPropertyValue::TYPE_INT);
		info.m_fLifeTime = lifeTime != nullptr ? lifeTime->GetFloat() : ms_fMessageLifeTime[info.m_iPriority];
		const PPropertyValue* dialog = data.GetOptionalProperty(Pooled("dialog"), PPropertyValue::TYPE_TPCSTRING);
		if (dialog != nullptr)
			info.m_pDialog = TClass::Find(dialog->GetTPCString()->GetString(0), nullptr);
		LoadValues(data, info);
		LoadFilters(*this, data, info);
	}
	return true;
}

int AParkEventSystem::FindStringIndex(const TPCString& string, TPCString* strings, int count)
{
	for (int i = 0; i < count; ++i)
		if (string == strings[i])
			return i;
	return 0;
}

void AParkEventSystem::PlayEventSound(AParkEvent* event)
{
	const AParkEventInfo& info = event->GetInfo();
	if (info.m_iSender > AParkEventInfo::SENDER_HAMMOND)
		return;
	const bool isImportant = info.m_iPriority == AParkEventInfo::PRIORITY_HIGH;
	ASoundManager::GetInstance()->PlaySound(MESSAGE_SOUNDS[info.m_iSender] + (isImportant ? 1 : 0));
}

void AParkEventSystem::ApplyFilter(AParkEventInfo* info, const PPropertyValue* values)
{
	for (AParkEventFilter* filter = info->m_oFilters.Begin(); filter != info->m_oFilters.End(); filter = filter->Next())
		ApplyFilter(info, values, filter);
}

void AParkEventSystem::ApplyFilter(AParkEventInfo*, const PPropertyValue* values, AParkEventFilter* filter)
{
	RemoveEventsIf(*this, [&](const AParkEvent& event) { return Matches(*filter, event, values); });
}

void AParkEventSystem::ApplyFilter(AParkEventInfo* info, const PPropertyValue* values, TManagedPtr<AUnitProxy> unit)
{
	for (AParkEventFilter* filter = info->m_oFilters.Begin(); filter != info->m_oFilters.End(); filter = filter->Next())
		ApplyFilter(info, values, unit, filter);
}

void AParkEventSystem::ApplyFilter(AParkEventInfo*, const PPropertyValue* values, TManagedPtr<AUnitProxy> unit,
                                   AParkEventFilter* filter)
{
	RemoveEventsIf(*this,
	               [&](const AParkEvent& event)
	               {
		               return event.IsA(AParkEventUnit::m_sClass) &&
		                      static_cast<const AParkEventUnit&>(event).GetUnit().Get() == unit.Get() &&
		                      Matches(*filter, event, values);
	               });
}

AParkEventSystem* AParkEventSystem::GetParkEventSystem()
{
	return AParkManager::GetParkEventSystem();
}

AParkEventInfo* AParkEventSystem::GetParkEventInfo(int event)
{
	return &(*m_pEventInfo)[event];
}

bool AParkEventSystem::IsFolderSetEmpty() const
{
	return m_oFolders.IsEmpty();
}

int AParkEventSystem::GetFolderCount() const
{
	return m_oFolders.Count();
}

Toshi::TNodeList<AParkEventSystem::Folder>& AParkEventSystem::GetFolders()
{
	return m_oFolders;
}

void AParkEventSystem::AddFolder(Folder* folder)
{
	m_oFolders.InsertTail(folder);
	m_oFolderAdded.Throw(folder);
}

void AParkEventSystem::RemoveFolder(Folder* folder)
{
	m_oFolderRemoved.Throw(folder);
	m_oFolders.Remove(folder);
	delete folder;
}

// An AParkEventSystem that only writes down the numbers of the events. The real one is tested by park_event_tests.

#include "game/AParkEventSystem.h"
#include "game/AParkManager.h"
#include "game/TestParkManagers.h"

#include <doctest/doctest.h>

using jpog::test::g_aEvents;

Toshi::TClass AParkEventSystem::m_sClass("AParkEventSystem", &Toshi::TTask::m_sClass, nullptr, nullptr, nullptr,
                                         nullptr, 0);

AParkEventSystem::AParkEventSystem()
    : m_oEventAdded(this), m_oEventRemoved(this), m_oFolderAdded(this), m_oFolderRemoved(this), m_fExpiryCheckTime(0.0f)
{
}

AParkEventSystem::~AParkEventSystem() = default;

Toshi::TClass& AParkEventSystem::GetClass() const
{
	return m_sClass;
}

bool AParkEventSystem::OnCreate()
{
	return TTask::OnCreate();
}

bool AParkEventSystem::OnUpdate(float deltaTime)
{
	return TTask::OnUpdate(deltaTime);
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

AParkEventSystem* AParkEventSystem::GetParkEventSystem()
{
	return AParkManager::GetParkEventSystem();
}

AParkEventInfo* AParkEventSystem::GetParkEventInfo(int)
{
	static AParkEventInfo s_oInfo;
	return &s_oInfo;
}

void AParkEventSystem::AddEvent(int event, bool, unsigned int, float)
{
	g_aEvents.push_back(event);
}

void AParkEventSystem::AddEvent(int event, const PPropertyValue&, bool, unsigned int, float)
{
	g_aEvents.push_back(event);
}

void AParkEventSystem::AddEvent(int event, const PPropertyValue&, const PPropertyValue&, bool, unsigned int, float)
{
	g_aEvents.push_back(event);
}

void AParkEventSystem::AddEvent(int event, const PPropertyValue&, const PPropertyValue&, const PPropertyValue&, bool,
                                unsigned int, float)
{
	g_aEvents.push_back(event);
}

void AParkEventSystem::AddUnitEvent(int event, Toshi::TManagedPtr<AUnitProxy>)
{
	g_aEvents.push_back(event);
}

void AParkEventSystem::AddUnitEvent(int event, Toshi::TManagedPtr<AUnitProxy>, const PPropertyValue&)
{
	g_aEvents.push_back(event);
}

void AParkEventSystem::AddUnitEvent(int event, Toshi::TManagedPtr<AUnitProxy>, const PPropertyValue&,
                                    const PPropertyValue&)
{
	g_aEvents.push_back(event);
}

void AParkEventSystem::AddUnitEvent(int event, Toshi::TManagedPtr<AUnitProxy>, const PPropertyValue&,
                                    const PPropertyValue&, const PPropertyValue&)
{
	g_aEvents.push_back(event);
}

void AParkEventSystem::AddLocationEvent(int event, const Toshi::TVector3&)
{
	g_aEvents.push_back(event);
}

void AParkEventSystem::AddLocationEvent(int event, const Toshi::TVector3&, const PPropertyValue&)
{
	g_aEvents.push_back(event);
}

void AParkEventSystem::AddLocationEvent(int event, const Toshi::TVector3&, const PPropertyValue&, const PPropertyValue&)
{
	g_aEvents.push_back(event);
}

bool AParkEventSystem::IsFolderSetEmpty() const
{
	return true;
}

// There are no messages, so nothing is there to read or to delete.

Toshi::TNodeList<AParkEventSystem::Folder>& AParkEventSystem::GetFolders()
{
	return m_oFolders;
}

int AParkEventSystem::CountUnreadMessages()
{
	return 0;
}

int AParkEventSystem::CountTotalMessages()
{
	return 0;
}

void AParkEventSystem::FindEventIndex(AParkEvent*, int& index, int& count)
{
	index = 0;
	count = 0;
}

void AParkEventSystem::RemoveEvent(AParkEvent*)
{
}

void AParkEventSystem::RemoveAllEvents()
{
}

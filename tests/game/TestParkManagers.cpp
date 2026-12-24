#include "game/TestParkManagers.h"

using jpog::test::g_aEvents;

AParkEventSystem* AParkEventSystem::GetParkEventSystem()
{
	return AParkManager::GetParkEventSystem();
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

void AParkInfo::UpdateThroughput()
{
}

void AParkInfo::UpdateFinancialQuarter()
{
	++jpog::test::g_iFinancialQuarters;
}

int AParkInfo::GetCurrent10Rating() const
{
	return jpog::test::g_iParkRating;
}

bool AMissionController::IsWorldBuilderGame()
{
	return true;
}

bool AMissionController::IsMissionSiteB(int) const
{
	return jpog::test::g_bMissionSiteB;
}

bool AMissionController::IsFossilGroundUnlocked(const Toshi::TPCString& ground)
{
	return ground.GetCString() == jpog::test::g_sUnlockedGround.c_str();
}

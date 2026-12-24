#include "game/TestParkManagers.h"

using jpog::test::g_aEvents;
using jpog::test::g_iMoney;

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

void AParkStatistics::SetStatistic(StatisticType type, float value)
{
	jpog::test::g_oStatistics[type] = value;
}

bool APlayerInfo::HaveCost(int amount, MoneyType)
{
	if (g_iMoney < amount)
		return false;
	g_iMoney -= amount;
	return true;
}

void APlayerInfo::EarnProfit(int amount, MoneyType)
{
	g_iMoney += amount;
}

int AParkInfo::GetCurrent10Rating() const
{
	return jpog::test::g_iParkRating;
}

bool AMissionController::IsMissionSiteB(int) const
{
	return jpog::test::g_bMissionSiteB;
}

bool AMissionController::IsFossilGroundUnlocked(const Toshi::TPCString& ground)
{
	return ground.GetCString() == jpog::test::g_sUnlockedGround.c_str();
}

AResearchItem* AResearchManager::FindItemByName(const Toshi::TPCString&) const
{
	return nullptr;
}

void AResearchManager::UpdateItems()
{
	++jpog::test::g_iResearchUpdates;
}

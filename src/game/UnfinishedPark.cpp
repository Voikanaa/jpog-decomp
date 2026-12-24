// The same as Unfinished.cpp, for functions of the park that the tests have doubles of (TestParkManagers.cpp).

#include "game/AMissionController.h"
#include "game/AParkEventSystem.h"
#include "game/AParkInfo.h"
#include "game/AParkStatistics.h"
#include "game/APlayerInfo.h"
#include "game/AResearchItem.h"
#include "game/AResearchManager.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/strings/TCStringPool.h"

#include <cstdio>
#include <cstdlib>

#if defined(_MSC_VER)
#pragma warning(disable : 4722) // destructors that never return
#endif

namespace
{

[[noreturn]] void NotWritten(const char* name)
{
	std::fprintf(stderr, "%s is not written yet\n", name);
	std::abort();
}

} // namespace

// ?IsFossilGroundUnlocked@AMissionController@@QAE_NABVTPCString@Toshi@@@Z
bool AMissionController::IsFossilGroundUnlocked(const Toshi::TPCString&)
{
	NotWritten("AMissionController::IsFossilGroundUnlocked");
}

// ?IsMissionSiteB@AMissionController@@QBE_NH@Z
bool AMissionController::IsMissionSiteB(int) const
{
	NotWritten("AMissionController::IsMissionSiteB");
}

// ?GetParkEventSystem@AParkEventSystem@@SGPAV1@XZ
AParkEventSystem* AParkEventSystem::GetParkEventSystem()
{
	NotWritten("AParkEventSystem::GetParkEventSystem");
}

// ?AddEvent@AParkEventSystem@@QAEXH_NIM@Z
void AParkEventSystem::AddEvent(int, bool, unsigned int, float)
{
	NotWritten("AParkEventSystem::AddEvent");
}

// ?AddEvent@AParkEventSystem@@QAEXHABVPPropertyValue@@_NIM@Z
void AParkEventSystem::AddEvent(int, const PPropertyValue&, bool, unsigned int, float)
{
	NotWritten("AParkEventSystem::AddEvent");
}

// ?AddEvent@AParkEventSystem@@QAEXHABVPPropertyValue@@0_NIM@Z
void AParkEventSystem::AddEvent(int, const PPropertyValue&, const PPropertyValue&, bool, unsigned int, float)
{
	NotWritten("AParkEventSystem::AddEvent");
}

// ?AddEvent@AParkEventSystem@@QAEXHABVPPropertyValue@@00_NIM@Z
void AParkEventSystem::AddEvent(int, const PPropertyValue&, const PPropertyValue&, const PPropertyValue&, bool,
                                unsigned int, float)
{
	NotWritten("AParkEventSystem::AddEvent");
}

// ?GetCurrent10Rating@AParkInfo@@QBEHXZ
int AParkInfo::GetCurrent10Rating() const
{
	NotWritten("AParkInfo::GetCurrent10Rating");
}

// ?SetStatistic@AParkStatistics@@QAEXW4StatisticType@1@M@Z
void AParkStatistics::SetStatistic(AParkStatistics::StatisticType, float)
{
	NotWritten("AParkStatistics::SetStatistic");
}

// ?HaveCost@APlayerInfo@@QAE_NHW4MoneyType@1@@Z
bool APlayerInfo::HaveCost(int, APlayerInfo::MoneyType)
{
	NotWritten("APlayerInfo::HaveCost");
}

// ?EarnProfit@APlayerInfo@@QAEXHW4MoneyType@1@@Z
void APlayerInfo::EarnProfit(int, APlayerInfo::MoneyType)
{
	NotWritten("APlayerInfo::EarnProfit");
}

// ?FindItemByName@AResearchManager@@QBEPAVAResearchItem@@ABVTPCString@Toshi@@@Z
AResearchItem* AResearchManager::FindItemByName(const Toshi::TPCString&) const
{
	NotWritten("AResearchManager::FindItemByName");
}

// ?UpdateItems@AResearchManager@@QAEXXZ
void AResearchManager::UpdateItems()
{
	NotWritten("AResearchManager::UpdateItems");
}

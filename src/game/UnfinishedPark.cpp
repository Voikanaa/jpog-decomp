// The same as Unfinished.cpp, for functions of the park that the tests have doubles of (TestParkManagers.cpp).

#include "game/AActualStaffControllerList.h"
#include "game/ACommonBuildingComponent.h"
#include "game/AHeadOfficeGameEventDialog.h"
#include "game/AMissionController.h"
#include "game/AParkEntranceComponent.h"
#include "game/AParkEventSystem.h"
#include "game/AParkManager.h"
#include "game/ARoadNetwork.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AVisitorCommentData.h"
#include "game/AVisitorInterface.h"
#include "game/AVisitorTypeInfo.h"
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

// ?NumUnclaimedTargets@AActualStaffControllerList@@QBEHXZ
int AActualStaffControllerList::NumUnclaimedTargets() const
{
	NotWritten("AActualStaffControllerList::NumUnclaimedTargets");
}

// ?FadeInEvent@AHeadOfficeGameEventDialog@@SGXW4EventType@1@@Z
void AHeadOfficeGameEventDialog::FadeInEvent(AHeadOfficeGameEventDialog::EventType)
{
	NotWritten("AHeadOfficeGameEventDialog::FadeInEvent");
}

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

// ?IsWorldBuilderGame@AMissionController@@QAE_NXZ
bool AMissionController::IsWorldBuilderGame()
{
	NotWritten("AMissionController::IsWorldBuilderGame");
}

// ?FreeForArrival@AParkEntranceComponent@@QBE_NXZ
bool AParkEntranceComponent::FreeForArrival() const
{
	NotWritten("AParkEntranceComponent::FreeForArrival");
}

// ?IsArrivalInProgress@AParkEntranceComponent@@QBE_NXZ
bool AParkEntranceComponent::IsArrivalInProgress() const
{
	NotWritten("AParkEntranceComponent::IsArrivalInProgress");
}

// ?InitiateArrival@AParkEntranceComponent@@QAEXII@Z
void AParkEntranceComponent::InitiateArrival(unsigned int, unsigned int)
{
	NotWritten("AParkEntranceComponent::InitiateArrival");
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

// ?GetCleanerControllerList@AParkManager@@QAEPAVACleanerControllerList@@XZ
ACleanerControllerList* AParkManager::GetCleanerControllerList()
{
	NotWritten("AParkManager::GetCleanerControllerList");
}

// ?GetRangerControllerList@AParkManager@@QAEPAVARangerControllerList@@XZ
ARangerControllerList* AParkManager::GetRangerControllerList()
{
	NotWritten("AParkManager::GetRangerControllerList");
}

// ?ToggleParkOpenClosed@AParkManager@@QAE_NXZ
bool AParkManager::ToggleParkOpenClosed()
{
	NotWritten("AParkManager::ToggleParkOpenClosed");
}

// ?GetUnitFactoryType@ARoadAddonType@@QAEPAVAUnitFactoryUnitType@@XZ
AUnitFactoryUnitType* ARoadAddonType::GetUnitFactoryType()
{
	NotWritten("ARoadAddonType::GetUnitFactoryType");
}

// ?GetRoadAddonType@ARoadNetwork@@QAEPAVARoadAddonType@@H@Z
ARoadAddonType* ARoadNetwork::GetRoadAddonType(int)
{
	NotWritten("ARoadNetwork::GetRoadAddonType");
}

// ?GetRoadDensityScore@ARoadNetwork@@QAEMXZ
float ARoadNetwork::GetRoadDensityScore()
{
	NotWritten("ARoadNetwork::GetRoadDensityScore");
}

// ?GetBinRoadAddonIndex@ARoadNetwork@@QAEHXZ
int ARoadNetwork::GetBinRoadAddonIndex()
{
	NotWritten("ARoadNetwork::GetBinRoadAddonIndex");
}

// ?GetCommonBuildingComponent@AUnitBuilding@@QAEPAVACommonBuildingComponent@@XZ
ACommonBuildingComponent* AUnitBuilding::GetCommonBuildingComponent()
{
	NotWritten("AUnitBuilding::GetCommonBuildingComponent");
}

// ?IsPerfectHealth@AUnitBuilding@@QAE_NXZ
bool AUnitBuilding::IsPerfectHealth()
{
	NotWritten("AUnitBuilding::IsPerfectHealth");
}

// ?GetHealthRatio@AUnitBuilding@@QAEMXZ
float AUnitBuilding::GetHealthRatio()
{
	NotWritten("AUnitBuilding::GetHealthRatio");
}

// ?SendDamageReminderEvent@AUnitBuilding@@QAEXXZ
void AUnitBuilding::SendDamageReminderEvent()
{
	NotWritten("AUnitBuilding::SendDamageReminderEvent");
}

// ?GetVisitorTypeInfo@AVisitorInterface@@QAEAAVAVisitorTypeInfo@@XZ
AVisitorTypeInfo& AVisitorInterface::GetVisitorTypeInfo()
{
	NotWritten("AVisitorInterface::GetVisitorTypeInfo");
}

// ?IsInPanicState@AVisitorInterface@@QAE_NXZ
bool AVisitorInterface::IsInPanicState()
{
	NotWritten("AVisitorInterface::IsInPanicState");
}

// ?GetCommentDataForIndex@AVisitorInterface@@SGABUAVisitorCommentData@@H@Z
const AVisitorCommentData& AVisitorInterface::GetCommentDataForIndex(int)
{
	NotWritten("AVisitorInterface::GetCommentDataForIndex");
}

// ?GetGuestbookWeightForIndex@AVisitorInterface@@SGMH@Z
float AVisitorInterface::GetGuestbookWeightForIndex(int)
{
	NotWritten("AVisitorInterface::GetGuestbookWeightForIndex");
}

// ?GetShortTimeInParkModifier@AVisitorInterface@@QAEMXZ
float AVisitorInterface::GetShortTimeInParkModifier()
{
	NotWritten("AVisitorInterface::GetShortTimeInParkModifier");
}

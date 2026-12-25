// The same as Unfinished.cpp, for functions of the park that the tests have doubles of (TestParkManagers.cpp).

#include "game/AActualStaffControllerList.h"
#include "game/AHeadOfficeGameEventDialog.h"
#include "game/AMissionController.h"
#include "game/AParkEntranceComponent.h"
#include "game/AParkEventSystem.h"
#include "game/AParkManager.h"
#include "game/ARoadNetwork.h"
#include "game/AServiceTarget.h"
#include "game/ATreeManager.h"
#include "game/AUnit.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitProxy.h"
#include "game/AWeatherManager.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/containers/TManagedPtr.h"
#include "toshi/kernel/containers/TQList.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/strings/TCString.h"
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

// ?UpdateServiceTarget@AActualStaffControllerList@@QAEPAVAServiceTarget@@PAVAUnit@@W4TargetType@2@@Z
AServiceTarget* AActualStaffControllerList::UpdateServiceTarget(AUnit*, AServiceTarget::TargetType)
{
	NotWritten("AActualStaffControllerList::UpdateServiceTarget");
}

// ?NumUnclaimedTargets@AActualStaffControllerList@@QBEHXZ
int AActualStaffControllerList::NumUnclaimedTargets() const
{
	NotWritten("AActualStaffControllerList::NumUnclaimedTargets");
}

// ?RemoveServiceTarget@AActualStaffControllerList@@QAEXPAVAUnit@@@Z
void AActualStaffControllerList::RemoveServiceTarget(AUnit*)
{
	NotWritten("AActualStaffControllerList::RemoveServiceTarget");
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

// ?GetParkEventInfo@AParkEventSystem@@QAEPAVAParkEventInfo@@H@Z
AParkEventInfo* AParkEventSystem::GetParkEventInfo(int)
{
	NotWritten("AParkEventSystem::GetParkEventInfo");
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

// ?AddUnitEvent@AParkEventSystem@@QAEXHV?$TManagedPtr@VAUnitProxy@@@Toshi@@@Z
void AParkEventSystem::AddUnitEvent(int, Toshi::TManagedPtr<AUnitProxy>)
{
	NotWritten("AParkEventSystem::AddUnitEvent");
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

// ?CreateTreeNodeByTreeName@ATreeManager@@QAEPAVATreeNode@1@ABVTCString@Toshi@@ABVTVector3@4@@Z
ATreeManager::ATreeNode* ATreeManager::CreateTreeNodeByTreeName(const Toshi::TCString&, const Toshi::TVector3&)
{
	NotWritten("ATreeManager::CreateTreeNodeByTreeName");
}

// ?CreateTreeNodeFromGroup@ATreeManager@@QAEPAVATreeNode@1@W4TREEGROUP@1@IABVTVector3@Toshi@@@Z
ATreeManager::ATreeNode* ATreeManager::CreateTreeNodeFromGroup(ATreeManager::TREEGROUP, unsigned int,
                                                               const Toshi::TVector3&)
{
	NotWritten("ATreeManager::CreateTreeNodeFromGroup");
}

// ?GetTreeGroupEnum@ATreeManager@@QAE?AW4TREEGROUP@1@ABVTCString@Toshi@@@Z
ATreeManager::TREEGROUP ATreeManager::GetTreeGroupEnum(const Toshi::TCString&)
{
	NotWritten("ATreeManager::GetTreeGroupEnum");
}

// ?AddBuildingTrees@ATreeManager@@QAEXAAV?$TQList@VATreeNode@ATreeManager@@@Toshi@@@Z
void ATreeManager::AddBuildingTrees(Toshi::TQList<ATreeManager::ATreeNode>&)
{
	NotWritten("ATreeManager::AddBuildingTrees");
}

// ?RemoveBuildingTrees@ATreeManager@@QAEXAAV?$TQList@VATreeNode@ATreeManager@@@Toshi@@@Z
void ATreeManager::RemoveBuildingTrees(Toshi::TQList<ATreeManager::ATreeNode>&)
{
	NotWritten("ATreeManager::RemoveBuildingTrees");
}

// ?GetCurrentWeather@AWeatherManager@@QAE?AW4WEATHERTYPE@1@XZ
AWeatherManager::WEATHERTYPE AWeatherManager::GetCurrentWeather()
{
	NotWritten("AWeatherManager::GetCurrentWeather");
}

// ?GetWindObjectFacing@AWeatherManager@@QAEABVTQuaternion@Toshi@@XZ
const Toshi::TQuaternion& AWeatherManager::GetWindObjectFacing()
{
	NotWritten("AWeatherManager::GetWindObjectFacing");
}

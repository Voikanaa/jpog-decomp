// The same as Unfinished.cpp, for functions of the park that the tests have doubles of (TestParkManagers.cpp).

#include "game/AActualStaffControllerList.h"
#include "game/ACleanerControllerList.h"
#include "game/AGeom.h"
#include "game/AHeadOfficeGameEventDialog.h"
#include "game/ALensFlareGroupParticles.h"
#include "game/AMissionController.h"
#include "game/AParkEventSystem.h"
#include "game/AParkManager.h"
#include "game/ARangerControllerList.h"
#include "game/ATerrainSelection.h"
#include "game/ATreeManager.h"
#include "game/AUnit.h"
#include "game/AUnitProxy.h"
#include "game/AUnitSelection.h"
#include "game/AVibrationManager.h"
#include "game/AVisSafariComponent.h"
#include "game/AWeatherManager.h"
#include "game/UnitLink.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/containers/TManagedPtr.h"
#include "toshi/kernel/containers/TQList.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/math/TVector4.h"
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

// ?GetStaffControllerList@AParkManager@@QAEPAVAActualStaffControllerList@@H@Z
AActualStaffControllerList* AParkManager::GetStaffControllerList(int)
{
	NotWritten("AParkManager::GetStaffControllerList");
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

// ?AddUIFootPrint@ATerrainSelection@@QAEXIIW4eUIRot@1@MABVTVector3@Toshi@@PAVTMaterial@4@@Z
void ATerrainSelection::AddUIFootPrint(unsigned int, unsigned int, ATerrainSelection::eUIRot, float,
                                       const Toshi::TVector3&, Toshi::TMaterial*)
{
	NotWritten("ATerrainSelection::AddUIFootPrint");
}

// ?RefreshTerrainObjects@ATerrainSelection@@QAEXXZ
void ATerrainSelection::RefreshTerrainObjects()
{
	NotWritten("ATerrainSelection::RefreshTerrainObjects");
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

// ?GetNextType1PointInRegion@ATreeManager@@QAE_NAAVTVector3@Toshi@@@Z
bool ATreeManager::GetNextType1PointInRegion(Toshi::TVector3&)
{
	NotWritten("ATreeManager::GetNextType1PointInRegion");
}

// ?GetType1PointInRegion@ATreeManager@@QAE_NHHHHAAVTVector3@Toshi@@@Z
bool ATreeManager::GetType1PointInRegion(int, int, int, int, Toshi::TVector3&)
{
	NotWritten("ATreeManager::GetType1PointInRegion");
}

// ?AddBuildingTrees@ATreeManager@@QAEXAAV?$TQList@VATreeNode@ATreeManager@@@Toshi@@@Z
void ATreeManager::AddBuildingTrees(Toshi::TQList<ATreeManager::ATreeNode>&)
{
	NotWritten("ATreeManager::AddBuildingTrees");
}

// ?ApplyAnimation@ATreeManager@@QAEXIIW4TREEANIMATIONTYPE@1@MABVTVector3@Toshi@@1M@Z
void ATreeManager::ApplyAnimation(unsigned int, unsigned int, ATreeManager::TREEANIMATIONTYPE, float,
                                  const Toshi::TVector3&, const Toshi::TVector3&, float)
{
	NotWritten("ATreeManager::ApplyAnimation");
}

// ?RemoveBuildingTrees@ATreeManager@@QAEXAAV?$TQList@VATreeNode@ATreeManager@@@Toshi@@@Z
void ATreeManager::RemoveBuildingTrees(Toshi::TQList<ATreeManager::ATreeNode>&)
{
	NotWritten("ATreeManager::RemoveBuildingTrees");
}

// ?ResetCacheRegion@ATreeManager@@QAEXIIII_N@Z
void ATreeManager::ResetCacheRegion(unsigned int, unsigned int, unsigned int, unsigned int, bool)
{
	NotWritten("ATreeManager::ResetCacheRegion");
}

// ?GetSelectedUnit@AUnitSelection@@QAEPAVAUnit@@XZ
AUnit* AUnitSelection::GetSelectedUnit()
{
	NotWritten("AUnitSelection::GetSelectedUnit");
}

// ?GetExactUnitPosition@AUnitSelection@@SGXPAVAUnit@@AAVTVector3@Toshi@@@Z
void AUnitSelection::GetExactUnitPosition(AUnit*, Toshi::TVector3&)
{
	NotWritten("AUnitSelection::GetExactUnitPosition");
}

// ?GetVibrationManager@AVibrationManager@@SGPAV1@XZ
AVibrationManager* AVibrationManager::GetVibrationManager()
{
	NotWritten("AVibrationManager::GetVibrationManager");
}

// ?SetFeelerPosition@AVibrationManager@@QAEXABVTVector4@Toshi@@@Z
void AVibrationManager::SetFeelerPosition(const Toshi::TVector4&)
{
	NotWritten("AVibrationManager::SetFeelerPosition");
}

// ?SwitchOffUserControlledState@AVisSafariComponent@@QAEXXZ
void AVisSafariComponent::SwitchOffUserControlledState()
{
	NotWritten("AVisSafariComponent::SwitchOffUserControlledState");
}

// ?GetSafariJeep@AVisSafariComponent@@UAE?AV?$TManagedPtr@VAUnitProxy@@@Toshi@@XZ
Toshi::TManagedPtr<AUnitProxy> AVisSafariComponent::GetSafariJeep()
{
	NotWritten("AVisSafariComponent::GetSafariJeep");
}

// ?GetCurrentWeather@AWeatherManager@@QAE?AW4WEATHERTYPE@1@XZ
AWeatherManager::WEATHERTYPE AWeatherManager::GetCurrentWeather()
{
	NotWritten("AWeatherManager::GetCurrentWeather");
}

// ?GetWeatherChangeEmitter@AWeatherManager@@QAEAAV?$TEmitter@VAWeatherManager@@VAWeatherChangedEvent@1@@Toshi@@XZ
Toshi::TEmitter<AWeatherManager, AWeatherManager::AWeatherChangedEvent>& AWeatherManager::GetWeatherChangeEmitter()
{
	NotWritten("AWeatherManager::GetWeatherChangeEmitter");
}

// ?GetWindObjectFacing@AWeatherManager@@QAEABVTQuaternion@Toshi@@XZ
const Toshi::TQuaternion& AWeatherManager::GetWindObjectFacing()
{
	NotWritten("AWeatherManager::GetWindObjectFacing");
}

// ?GetCurrentTemperature@AWeatherManager@@QAEMXZ
float AWeatherManager::GetCurrentTemperature()
{
	NotWritten("AWeatherManager::GetCurrentTemperature");
}

// ?GetWindMagAtPos@AWeatherManager@@QAEMMM@Z
float AWeatherManager::GetWindMagAtPos(float, float)
{
	NotWritten("AWeatherManager::GetWindMagAtPos");
}

AElectricFenceParticles* jpog::CreateElectricFence(const Toshi::TVector3&, int, bool)
{
	return nullptr;
}

void jpog::StopElectricFence(AElectricFenceParticles*)
{
	NotWritten("AParticleSystem::StopParticles");
}

signed char ALensFlareGroupParticles::Add(int, const Toshi::TVector3&, float)
{
	NotWritten("ALensFlareGroupParticles::Add");
}

void ALensFlareGroupParticles::Remove(int, signed char)
{
	NotWritten("ALensFlareGroupParticles::Remove");
}

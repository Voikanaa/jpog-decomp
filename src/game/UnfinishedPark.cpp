// The same as Unfinished.cpp, for functions of the park that the tests have doubles of (TestParkManagers.cpp).

#include "game/AActualStaffControllerList.h"
#include "game/ACleanerControllerList.h"
#include "game/AGeom.h"
#include "game/AHeadOfficeGameEventDialog.h"
#include "game/ALensFlareGroupParticles.h"
#include "game/AMinimap.h"
#include "game/AMissionController.h"
#include "game/AParkEventSystem.h"
#include "game/AParkManager.h"
#include "game/ARangerControllerList.h"
#include "game/ATreeManager.h"
#include "game/AUnit.h"
#include "game/AUnitProxy.h"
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

// ?Refresh@AMinimap@@QAEXIIII@Z
void AMinimap::Refresh(unsigned int, unsigned int, unsigned int, unsigned int)
{
	NotWritten("AMinimap::Refresh");
}

// ?CalcSteepness@ATreeManager@@QAEXII@Z
void ATreeManager::CalcSteepness(unsigned int, unsigned int)
{
	NotWritten("ATreeManager::CalcSteepness");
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

// ?FillAccessorCollection@AParkManager@@QAEXAAVAAccessorCollection@@@Z
void AParkManager::FillAccessorCollection(AAccessorCollection&)
{
	NotWritten("AParkManager::FillAccessorCollection");
}

// ?Pause@AParkManager@@QAEX_N@Z
void AParkManager::Pause(bool)
{
	NotWritten("AParkManager::Pause");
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
void ATreeManager::PlaceTrees(unsigned int, unsigned int, ATreeManager::TREETYPE)
{
	NotWritten("ATreeManager::PlaceTrees");
}

void ATreeManager::RemoveTrees(unsigned int, unsigned int)
{
	NotWritten("ATreeManager::RemoveTrees");
}

void ATreeManager::SetInvalidColour(unsigned int, unsigned int)
{
	NotWritten("ATreeManager::SetInvalidColour");
}

void ATreeManager::ResetInvalidColour()
{
	NotWritten("ATreeManager::ResetInvalidColour");
}

void ATreeManager::RemoveBuildingTrees(Toshi::TQList<ATreeManager::ATreeNode>&)
{
	NotWritten("ATreeManager::RemoveBuildingTrees");
}

// ?ResetCacheRegion@ATreeManager@@QAEXIIII_N@Z
void ATreeManager::ResetCacheRegion(unsigned int, unsigned int, unsigned int, unsigned int, bool)
{
	NotWritten("ATreeManager::ResetCacheRegion");
}

// ?GetVibrationManager@AVibrationManager@@SGPAV1@XZ
AVibrationManager* AVibrationManager::GetVibrationManager()
{
	NotWritten("AVibrationManager::GetVibrationManager");
}

// ?AddVibration@AVibrationManager@@QAEXABVTVector4@Toshi@@MMMMH@Z
void AVibrationManager::AddVibration(const Toshi::TVector4&, float, float, float, float, int)
{
	NotWritten("AVibrationManager::AddVibration");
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

// ?SetAestheticsPaused@AWeatherManager@@QAEX_N@Z
void AWeatherManager::SetAestheticsPaused(bool)
{
	NotWritten("AWeatherManager::SetAestheticsPaused");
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

// ?GetLightAmbientStructures@AWeatherManager@@QAEXW4WEATHERTYPE@1@AAVTVector3@Toshi@@@Z
void AWeatherManager::GetLightAmbientStructures(WEATHERTYPE, Toshi::TVector3&)
{
	NotWritten("AWeatherManager::GetLightAmbientStructures");
}

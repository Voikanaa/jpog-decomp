// The same as Unfinished.cpp, for functions of the park that the tests have doubles of (TestParkManagers.cpp).

#include "game/AAccessor.h"
#include "game/AActualStaffControllerList.h"
#include "game/AAmbientSoundManager.h"
#include "game/ACleanerControllerList.h"
#include "game/AEnvironmentManager.h"
#include "game/AGeom.h"
#include "game/AParkManager.h"
#include "game/APhotoAlbum.h"
#include "game/ARangerControllerList.h"
#include "game/ATreeManager.h"
#include "game/AUnit.h"
#include "game/AUnitProxy.h"
#include "game/AVisRideComponent.h"
#include "game/AVisSafariComponent.h"
#include "game/AVisibleUnit.h"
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

AElectricFenceParticles* jpog::CreateElectricFence(const Toshi::TVector3&, int, bool)
{
	return nullptr;
}

void jpog::StopElectricFence(AElectricFenceParticles*)
{
	NotWritten("AParticleSystem::StopParticles");
}

// ?SetGlobalButterflyMag@AEnvironmentManager@@QAEXMM@Z
void AEnvironmentManager::SetGlobalButterflyMag(float, float)
{
	NotWritten("AEnvironmentManager::SetGlobalButterflyMag");
}

// ?SetNewWeather@AAmbientSoundManager@@QAEXW4ESOUNDWEATHER@1@M@Z
void AAmbientSoundManager::SetNewWeather(ESOUNDWEATHER, float)
{
	NotWritten("AAmbientSoundManager::SetNewWeather");
}

// ?TriggerTornadoPopup@AParkManager@@QAEXXZ
void AParkManager::TriggerTornadoPopup()
{
	NotWritten("AParkManager::TriggerTornadoPopup");
}

// Functions of SimJP.exe that finished classes call but that are not written yet. jpog.exe and the tests compile this
// file, the library jpog_game does not, so nothing here counts as done. Remove a function when the real one exists.

#include "game/AAnimBreakpoint.h"
#include "game/AAreaTrigger.h"
#include "game/AAvoidBeaconComponent.h"
#include "game/ABuildingCamState.h"
#include "game/ACollider2D.h"
#include "game/ADefaultState.h"
#include "game/ADinoLureComponent.h"
#include "game/ADissolveState.h"
#include "game/AEnvironmentManager.h"
#include "game/AGameState.h"
#include "game/AHatcheryComponent.h"
#include "game/ALoadSaveState.h"
#include "game/AMiniGameState.h"
#include "game/AMusterTrigger.h"
#include "game/AParkManager.h"
#include "game/AParticleSystem.h"
#include "game/APhotoAlbum.h"
#include "game/APhotoAlbumDialog.h"
#include "game/APhotoAnalyserDialog.h"
#include "game/ARootState.h"
#include "game/AScriptMoveState.h"
#include "game/AShootingUnitComponent.h"
#include "game/ATacMapState.h"
#include "game/ATreeManager.h"
#include "game/AUnit.h"
#include "game/AUnitArtifact.h"
#include "game/AUnitDinosaurDebugDialog.h"
#include "game/AUnitFood.h"
#include "game/AUnitMaintenanceState.h"
#include "game/AUnitProxy.h"
#include "game/AUnitVaccinationOrderPopup.h"
#include "game/AVisRideComponent.h"
#include "game/AVisSafariComponent.h"
#include "game/AVisibleUnit.h"
#include "game/AWeatherManager.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TManagedPtr.h"
#include "toshi/kernel/math/TVector2.h"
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

// ?m_sClass@AAvoidBeaconComponent@@2VTClass@Toshi@@A
Toshi::TClass AAvoidBeaconComponent::m_sClass("AAvoidBeaconComponent", nullptr, nullptr, nullptr, nullptr, nullptr,
                                              0x10000);

// ?m_sClass@ADefaultState@@2VTClass@Toshi@@A
Toshi::TClass ADefaultState::m_sClass("ADefaultState", &AGameState::m_sClass, nullptr, nullptr, nullptr, nullptr,
                                      0x10000);

// ?sm_bChangeCameraOnActivate@ADefaultState@@0_NA
bool ADefaultState::sm_bChangeCameraOnActivate = true;

// ?m_sClass@ADinoLureComponent@@2VTClass@Toshi@@A
Toshi::TClass ADinoLureComponent::m_sClass("ADinoLureComponent", nullptr, nullptr, nullptr, nullptr, nullptr, 0x10000);

// ?m_sClass@AHatcheryComponent@@2VTClass@Toshi@@A
Toshi::TClass AHatcheryComponent::m_sClass("AHatcheryComponent", nullptr, nullptr, nullptr, nullptr, nullptr, 0x10000);

// ?m_sClass@AMiniGameState@@2VTClass@Toshi@@A
Toshi::TClass AMiniGameState::m_sClass("AMiniGameState", nullptr, nullptr, nullptr, nullptr, nullptr, 0x10000);

// ?m_sClass@AShootingUnitComponent@@2VTClass@Toshi@@A
Toshi::TClass AShootingUnitComponent::m_sClass("AShootingUnitComponent", nullptr, nullptr, nullptr, nullptr, nullptr,
                                               0x10000);

// ?m_sClass@AUnitDinosaurDebugDialog@@2VTClass@Toshi@@A
Toshi::TClass AUnitDinosaurDebugDialog::m_sClass("AUnitDinosaurDebugDialog", nullptr, nullptr, nullptr, nullptr,
                                                 nullptr, 0x10000);

// ?m_sClass@AUnitFood@@2VTClass@Toshi@@A
Toshi::TClass AUnitFood::m_sClass("AUnitFood", nullptr, nullptr, nullptr, nullptr, nullptr, 0x10000);

// ?m_sClass@AUnitVaccinationOrderPopup@@2VTClass@Toshi@@A
Toshi::TClass AUnitVaccinationOrderPopup::m_sClass("AUnitVaccinationOrderPopup", nullptr, nullptr, nullptr, nullptr,
                                                   nullptr, 0x10000);

// ?m_sClass@AVisRideComponent@@2VTClass@Toshi@@A
Toshi::TClass AVisRideComponent::m_sClass("AVisRideComponent", nullptr, nullptr, nullptr, nullptr, nullptr, 0x10000);

// ?m_sClass@AVisSafariComponent@@2VTClass@Toshi@@A
Toshi::TClass AVisSafariComponent::m_sClass("AVisSafariComponent", nullptr, nullptr, nullptr, nullptr, nullptr,
                                            0x10000);

// ?GetAreaTrigger@AAreaTrigger@@AAEAAVACollider2D@@XZ
ACollider2D& AAreaTrigger::GetAreaTrigger()
{
	NotWritten("AAreaTrigger::GetAreaTrigger");
}

// ?GetTargetPos@AAreaTrigger@@QBEABVTVector2@Toshi@@XZ
const Toshi::TVector2& AAreaTrigger::GetTargetPos() const
{
	NotWritten("AAreaTrigger::GetTargetPos");
}

// ?IsDamaged@AAvoidBeaconComponent@@QBE_NXZ
bool AAvoidBeaconComponent::IsDamaged() const
{
	NotWritten("AAvoidBeaconComponent::IsDamaged");
}

// ?SetInstantRecharge@AAvoidBeaconComponent@@QAEX_N@Z
void AAvoidBeaconComponent::SetInstantRecharge(bool)
{
	NotWritten("AAvoidBeaconComponent::SetInstantRecharge");
}

// ??0ABuildingCamState@@QAE@PAVAUnit@@@Z
ABuildingCamState::ABuildingCamState(AUnit*)
{
	NotWritten("ABuildingCamState::ABuildingCamState");
}

// ?AddToTerrainScore@AEnvironmentManager@@QAEXIIIIM@Z
void AEnvironmentManager::AddToTerrainScore(unsigned int, unsigned int, unsigned int, unsigned int, float)
{
	NotWritten("AEnvironmentManager::AddToTerrainScore");
}

// ?RecomputeTerrainScore@AEnvironmentManager@@QAEXII@Z
void AEnvironmentManager::RecomputeTerrainScore(unsigned int, unsigned int)
{
	NotWritten("AEnvironmentManager::RecomputeTerrainScore");
}

// ?IsDinoProductionEnabled@AHatcheryComponent@@QBE_NXZ
bool AHatcheryComponent::IsDinoProductionEnabled() const
{
	NotWritten("AHatcheryComponent::IsDinoProductionEnabled");
}

// ?CreateState@ALoadSaveState@@SGPAV1@I@Z
ALoadSaveState* ALoadSaveState::CreateState(unsigned int)
{
	NotWritten("ALoadSaveState::CreateState");
}

// ?GetOwner@AMiniGameState@@QBEPAVAUnit@@XZ
AUnit* AMiniGameState::GetOwner() const
{
	NotWritten("AMiniGameState::GetOwner");
}

// ?IsShooting@AMiniGameState@@QAE_NXZ
bool AMiniGameState::IsShooting()
{
	NotWritten("AMiniGameState::IsShooting");
}

// ?IsTakingPhoto@AMiniGameState@@QAE_NXZ
bool AMiniGameState::IsTakingPhoto()
{
	NotWritten("AMiniGameState::IsTakingPhoto");
}

// ?EnableFadeIn@AMiniGameState@@QAEXXZ
void AMiniGameState::EnableFadeIn()
{
	NotWritten("AMiniGameState::EnableFadeIn");
}

// ?SetGenericDestinationTarget@AMiniGameState@@QAEXABV?$TManagedPtr@VAUnitProxy@@@Toshi@@@Z
void AMiniGameState::SetGenericDestinationTarget(const Toshi::TManagedPtr<AUnitProxy>&)
{
	NotWritten("AMiniGameState::SetGenericDestinationTarget");
}

// ?GetDinoCount@AMusterTrigger@@QAEHABVTPCString@Toshi@@@Z
int AMusterTrigger::GetDinoCount(const Toshi::TPCString&)
{
	NotWritten("AMusterTrigger::GetDinoCount");
}

// ?GetClass@AParkManager@@UBEAAVTClass@Toshi@@XZ
Toshi::TClass& AParkManager::GetClass() const
{
	NotWritten("AParkManager::GetClass");
}

// ?OnCreate@AParkManager@@UAE_NXZ
bool AParkManager::OnCreate()
{
	NotWritten("AParkManager::OnCreate");
}

// ?OnUpdate@AParkManager@@UAE_NM@Z
bool AParkManager::OnUpdate(float)
{
	NotWritten("AParkManager::OnUpdate");
}

// ?OnActivate@AParkManager@@UAEXXZ
void AParkManager::OnActivate()
{
	NotWritten("AParkManager::OnActivate");
}

// ?OnDeactivate@AParkManager@@UAEXXZ
void AParkManager::OnDeactivate()
{
	NotWritten("AParkManager::OnDeactivate");
}

// ?OnDestroy@AParkManager@@MAEXXZ
void AParkManager::OnDestroy()
{
	NotWritten("AParkManager::OnDestroy");
}

// ?TriggerDinoRampagePopup@AParkManager@@QAEXXZ
void AParkManager::TriggerDinoRampagePopup()
{
	NotWritten("AParkManager::TriggerDinoRampagePopup");
}

// ?TriggerFenceBreakPopup@AParkManager@@QAEXXZ
void AParkManager::TriggerFenceBreakPopup()
{
	NotWritten("AParkManager::TriggerFenceBreakPopup");
}

// ?GetNextDissolveState@AScriptMoveState@@QAEPAVADissolveState@@XZ
ADissolveState* AScriptMoveState::GetNextDissolveState()
{
	NotWritten("AScriptMoveState::GetNextDissolveState");
}

// ??0AScriptMoveState@@QAE@PAVTransition@ACameraMove@@_NPAVARootState@@MMM@Z
AScriptMoveState::AScriptMoveState(ACameraMove::Transition*, bool, ARootState*, float, float, float)
{
	NotWritten("AScriptMoveState::AScriptMoveState");
}

// ?GetClass@AScriptMoveState@@UBEAAVTClass@Toshi@@XZ
Toshi::TClass& AScriptMoveState::GetClass() const
{
	NotWritten("AScriptMoveState::GetClass");
}

// ??0ATacMapState@@QAE@XZ
ATacMapState::ATacMapState()
{
	NotWritten("ATacMapState::ATacMapState");
}

// ?ReduceDensity@ATreeManager@@QAEXIII@Z
void ATreeManager::ReduceDensity(unsigned int, unsigned int, unsigned int)
{
	NotWritten("ATreeManager::ReduceDensity");
}

// ?RefreshObject@AUnitArtifact@@QAEXXZ
void AUnitArtifact::RefreshObject()
{
	NotWritten("AUnitArtifact::RefreshObject");
}

// ?RefreshObject@AUnitFood@@QAEXXZ
void AUnitFood::RefreshObject()
{
	NotWritten("AUnitFood::RefreshObject");
}

// ??0AUnitMaintenanceState@@QAE@V?$TManagedPtr@VAUnitProxy@@@Toshi@@@Z
AUnitMaintenanceState::AUnitMaintenanceState(Toshi::TManagedPtr<AUnitProxy>)
{
	NotWritten("AUnitMaintenanceState::AUnitMaintenanceState");
}

// ?GetState@AVisSafariComponent@@QBE?AW4SafariState@1@XZ
AVisSafariComponent::SafariState AVisSafariComponent::GetState() const
{
	NotWritten("AVisSafariComponent::GetState");
}

// ?SpawnDeadJeepInFrontOfDepot@AVisSafariComponent@@QAEXM@Z
void AVisSafariComponent::SpawnDeadJeepInFrontOfDepot(float)
{
	NotWritten("AVisSafariComponent::SpawnDeadJeepInFrontOfDepot");
}

// ?BloodCallback@AVisibleUnit@@UAEXPBVAAnimBreakpoint@@@Z
void AVisibleUnit::BloodCallback(const AAnimBreakpoint*)
{
	NotWritten("AVisibleUnit::BloodCallback");
}

// ?FootstepCallback@AVisibleUnit@@UAEXPBVAAnimBreakpoint@@@Z
void AVisibleUnit::FootstepCallback(const AAnimBreakpoint*)
{
	NotWritten("AVisibleUnit::FootstepCallback");
}

// ?LoadParticlesFromINX@AVisibleUnit@@IAEXXZ
void AVisibleUnit::LoadParticlesFromINX()
{
	NotWritten("AVisibleUnit::LoadParticlesFromINX");
}

// ?SparkCallback@AVisibleUnit@@UAEXPBVAAnimBreakpoint@@@Z
void AVisibleUnit::SparkCallback(const AAnimBreakpoint*)
{
	NotWritten("AVisibleUnit::SparkCallback");
}

// ?SplashCallback@AVisibleUnit@@UAEXPBVAAnimBreakpoint@@@Z
void AVisibleUnit::SplashCallback(const AAnimBreakpoint*)
{
	NotWritten("AVisibleUnit::SplashCallback");
}

// ?LockCurrentWeatherType@AWeatherManager@@QAEX_N@Z
void AWeatherManager::LockCurrentWeatherType(bool)
{
	NotWritten("AWeatherManager::LockCurrentWeatherType");
}

// ?SetWeather@AWeatherManager@@QAEXW4WEATHERTYPE@1@@Z
void AWeatherManager::SetWeather(AWeatherManager::WEATHERTYPE)
{
	NotWritten("AWeatherManager::SetWeather");
}

// ?SetWeatherProbability@AWeatherManager@@QAEXW4WEATHERTYPE@1@W4WEATHERSEASON@1@C@Z
void AWeatherManager::SetWeatherProbability(AWeatherManager::WEATHERTYPE, AWeatherManager::WEATHERSEASON, signed char)
{
	NotWritten("AWeatherManager::SetWeatherProbability");
}

// ?CreateParticles@AParticleSystem@@QAEPAVAParticles@@ABVTVector3@Toshi@@@Z
AParticles* AParticleSystem::CreateParticles(const Toshi::TVector3&)
{
	NotWritten("AParticleSystem::CreateParticles");
}

// ?CreateSmokeParticles@AParticleSystem@@QAEPAVASmokeParticles@@ABVTVector3@Toshi@@@Z
ASmokeParticles* AParticleSystem::CreateSmokeParticles(const Toshi::TVector3&)
{
	NotWritten("AParticleSystem::CreateSmokeParticles");
}

// ?CreateFireParticles@AParticleSystem@@QAEPAVAFireParticles@@ABVTVector3@Toshi@@@Z
AFireParticles* AParticleSystem::CreateFireParticles(const Toshi::TVector3&)
{
	NotWritten("AParticleSystem::CreateFireParticles");
}

// ?CreateFireDisaster@AParticleSystem@@QAEPAVAFireDisasterParticles@@ABVTVector3@Toshi@@@Z
AFireDisasterParticles* AParticleSystem::CreateFireDisaster(const Toshi::TVector3&)
{
	NotWritten("AParticleSystem::CreateFireDisaster");
}

// ?CreateTornadoParticles@AParticleSystem@@QAEPAVATornadoParticles@@PAVAUnit@@@Z
ATornadoParticles* AParticleSystem::CreateTornadoParticles(AUnit*)
{
	NotWritten("AParticleSystem::CreateTornadoParticles");
}

// ?CreateBloodParticles@AParticleSystem@@QAEPAVABloodParticles@@ABVTVector3@Toshi@@0MMMMMM@Z
ABloodParticles* AParticleSystem::CreateBloodParticles(const Toshi::TVector3&, const Toshi::TVector3&, float, float,
                                                       float, float, float, float)
{
	NotWritten("AParticleSystem::CreateBloodParticles");
}

// ?CreateSplashParticles@AParticleSystem@@QAEPAVASplashParticles@@ABVTVector3@Toshi@@0MMMMMM@Z
ASplashParticles* AParticleSystem::CreateSplashParticles(const Toshi::TVector3&, const Toshi::TVector3&, float, float,
                                                         float, float, float, float)
{
	NotWritten("AParticleSystem::CreateSplashParticles");
}

// ?CreateSparkParticles@AParticleSystem@@QAEPAVASparkParticles@@ABVTVector3@Toshi@@0MMMM@Z
ASparkParticles* AParticleSystem::CreateSparkParticles(const Toshi::TVector3&, const Toshi::TVector3&, float, float,
                                                       float, float)
{
	NotWritten("AParticleSystem::CreateSparkParticles");
}

// ?CreateElectricFenceParticles@AParticleSystem@@QAEPAVAElectricFenceParticles@@ABVTVector3@Toshi@@W4ELECTRICFENCE@1@_N@Z
AElectricFenceParticles* AParticleSystem::CreateElectricFenceParticles(const Toshi::TVector3&, ELECTRICFENCE, bool)
{
	NotWritten("AParticleSystem::CreateElectricFenceParticles");
}

// ?CreateDebris@AParticleSystem@@QAEPAVADebrisParticles@@ABVTVector3@Toshi@@00W4DEBRIS@1@0M@Z
ADebrisParticles* AParticleSystem::CreateDebris(const Toshi::TVector3&, const Toshi::TVector3&, const Toshi::TVector3&,
                                                DEBRIS, const Toshi::TVector3&, float)
{
	NotWritten("AParticleSystem::CreateDebris");
}

// ?CreateBirds@AParticleSystem@@QAEPAVAFlyingModelParticles@@ABVTVector3@Toshi@@0MW4MESH@1@_N@Z
AFlyingModelParticles* AParticleSystem::CreateBirds(const Toshi::TVector3&, const Toshi::TVector3&, float, MESH, bool)
{
	NotWritten("AParticleSystem::CreateBirds");
}

// ?CreateFish@AParticleSystem@@QAEPAVAFishParticles@@ABVTVector3@Toshi@@MW4MESH@1@@Z
AFishParticles* AParticleSystem::CreateFish(const Toshi::TVector3&, float, MESH)
{
	NotWritten("AParticleSystem::CreateFish");
}

// ?CreateRatParticles@AParticleSystem@@QAEPAVALandModelParticles@@PAVARoadPoint@@I@Z
ALandModelParticles* AParticleSystem::CreateRatParticles(ARoadPoint*, unsigned int)
{
	NotWritten("AParticleSystem::CreateRatParticles");
}

// ?CreateButterflyParticles@AParticleSystem@@QAEPAVAButterflyParticles@@ABVTVector3@Toshi@@@Z
AButterflyParticles* AParticleSystem::CreateButterflyParticles(const Toshi::TVector3&)
{
	NotWritten("AParticleSystem::CreateButterflyParticles");
}

// ?CreateSwarmParticles@AParticleSystem@@QAEPAVASwarmParticles@@ABVTVector3@Toshi@@M@Z
ASwarmParticles* AParticleSystem::CreateSwarmParticles(const Toshi::TVector3&, float)
{
	NotWritten("AParticleSystem::CreateSwarmParticles");
}

// ?CreateMistParticles@AParticleSystem@@QAEPAVAMistParticles@@ABVTVector3@Toshi@@MMM@Z
AMistParticles* AParticleSystem::CreateMistParticles(const Toshi::TVector3&, float, float, float)
{
	NotWritten("AParticleSystem::CreateMistParticles");
}

// ?CreateClouds@AParticleSystem@@QAEPAVACloudParticles@@ABVTVector3@Toshi@@MM@Z
ACloudParticles* AParticleSystem::CreateClouds(const Toshi::TVector3&, float, float)
{
	NotWritten("AParticleSystem::CreateClouds");
}

// ?CreatePuffCloudParticles@AParticleSystem@@QAEPAVAPuffCloudParticles@@ABVTVector3@Toshi@@M_N@Z
APuffCloudParticles* AParticleSystem::CreatePuffCloudParticles(const Toshi::TVector3&, float, bool)
{
	NotWritten("AParticleSystem::CreatePuffCloudParticles");
}

// ?CreateAvoidanceBeconParticles@AParticleSystem@@QAEPAVAAvoidanceBeconParticles@@ABVTVector3@Toshi@@@Z
AAvoidanceBeconParticles* AParticleSystem::CreateAvoidanceBeconParticles(const Toshi::TVector3&)
{
	NotWritten("AParticleSystem::CreateAvoidanceBeconParticles");
}

// ?CreateWaterSplashParticles@AParticleSystem@@QAEPAVAAvoidanceBeconParticles@@ABVTVector3@Toshi@@@Z
AAvoidanceBeconParticles* AParticleSystem::CreateWaterSplashParticles(const Toshi::TVector3&)
{
	NotWritten("AParticleSystem::CreateWaterSplashParticles");
}

// ?CreateMusterPulseParticles@AParticleSystem@@QAEPAVAMusterPulseParticles@@XZ
AMusterPulseParticles* AParticleSystem::CreateMusterPulseParticles()
{
	NotWritten("AParticleSystem::CreateMusterPulseParticles");
}

// ?CreateLensFlareParticles@AParticleSystem@@QAEPAVALensFlareParticles@@XZ
ALensFlareParticles* AParticleSystem::CreateLensFlareParticles()
{
	NotWritten("AParticleSystem::CreateLensFlareParticles");
}

// ?CreateLensFlareGroupParticles@AParticleSystem@@QAEPAVALensFlareGroupParticles@@XZ
ALensFlareGroupParticles* AParticleSystem::CreateLensFlareGroupParticles()
{
	NotWritten("AParticleSystem::CreateLensFlareGroupParticles");
}

// ?CreateLensFlareLocatorParticles@AParticleSystem@@QAEPAVALensFlareLocatorParticles@@XZ
ALensFlareLocatorParticles* AParticleSystem::CreateLensFlareLocatorParticles()
{
	NotWritten("AParticleSystem::CreateLensFlareLocatorParticles");
}

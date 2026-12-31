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

// ?m_sClass@APhotoAlbumDialog@@2VTClass@Toshi@@A
Toshi::TClass APhotoAlbumDialog::m_sClass("APhotoAlbumDialog", nullptr, nullptr, nullptr, nullptr, nullptr, 0x10000);

// ?m_sClass@APhotoAnalyserDialog@@2VTClass@Toshi@@A
Toshi::TClass APhotoAnalyserDialog::m_sClass("APhotoAnalyserDialog", nullptr, nullptr, nullptr, nullptr, nullptr,
                                             0x10000);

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

// ?GetCurrentPhoto@APhotoAlbum@@QAEPAVAPhoto@1@XZ
APhotoAlbum::APhoto* APhotoAlbum::GetCurrentPhoto()
{
	NotWritten("APhotoAlbum::GetCurrentPhoto");
}

// ?GetPhotoAnalyser@APhotoAlbum@@QAEPAVAPhotoAnalyser@@XZ
APhotoAnalyser* APhotoAlbum::GetPhotoAnalyser()
{
	NotWritten("APhotoAlbum::GetPhotoAnalyser");
}

// ?AddPhotoObjective@APhotoAlbum@@QAE_NABVTCString@Toshi@@0ABH@Z
bool APhotoAlbum::AddPhotoObjective(const Toshi::TCString&, const Toshi::TCString&, const int&)
{
	NotWritten("APhotoAlbum::AddPhotoObjective");
}

// ?AddPhotoObjective@APhotoAlbum@@QAE_NABVTCString@Toshi@@ABH@Z
bool APhotoAlbum::AddPhotoObjective(const Toshi::TCString&, const int&)
{
	NotWritten("APhotoAlbum::AddPhotoObjective");
}

// ?HasMetRequirements@APhotoAlbum@@QAE_NXZ
bool APhotoAlbum::HasMetRequirements()
{
	NotWritten("APhotoAlbum::HasMetRequirements");
}

// ?HasTakenPhotoOfDinosaur@APhotoAlbum@@QAE_NW4DinoImageState@1@AAH@Z
bool APhotoAlbum::HasTakenPhotoOfDinosaur(APhotoAlbum::DinoImageState, int&)
{
	NotWritten("APhotoAlbum::HasTakenPhotoOfDinosaur");
}

// ?HasTakenPhotoOfDinosaurType@APhotoAlbum@@QAE_NABVTCString@Toshi@@0AAH@Z
bool APhotoAlbum::HasTakenPhotoOfDinosaurType(const Toshi::TCString&, const Toshi::TCString&, int&)
{
	NotWritten("APhotoAlbum::HasTakenPhotoOfDinosaurType");
}

// ?HasTakenPhotoOfDinosaurType@APhotoAlbum@@QAE_NABVTCString@Toshi@@AAHHH@Z
bool APhotoAlbum::HasTakenPhotoOfDinosaurType(const Toshi::TCString&, int&, int, int)
{
	NotWritten("APhotoAlbum::HasTakenPhotoOfDinosaurType");
}

// ?RemovePhotoObjective@APhotoAlbum@@QAE_NABVTCString@Toshi@@@Z
bool APhotoAlbum::RemovePhotoObjective(const Toshi::TCString&)
{
	NotWritten("APhotoAlbum::RemovePhotoObjective");
}

// ?RemovePhotoObjective@APhotoAlbum@@QAE_NABVTCString@Toshi@@0@Z
bool APhotoAlbum::RemovePhotoObjective(const Toshi::TCString&, const Toshi::TCString&)
{
	NotWritten("APhotoAlbum::RemovePhotoObjective");
}

// ?GetAccumulatedPhotoScores@APhotoAlbum@@QAEHXZ
int APhotoAlbum::GetAccumulatedPhotoScores()
{
	NotWritten("APhotoAlbum::GetAccumulatedPhotoScores");
}

// ?PhotoCount@APhotoAlbum@@QAEHXZ
int APhotoAlbum::PhotoCount()
{
	NotWritten("APhotoAlbum::PhotoCount");
}

// ?CacheAllPhotosTextures@APhotoAlbum@@QAEXXZ
void APhotoAlbum::CacheAllPhotosTextures()
{
	NotWritten("APhotoAlbum::CacheAllPhotosTextures");
}

// ?SetMaxPhotoCount@APhotoAlbum@@QAEXABH@Z
void APhotoAlbum::SetMaxPhotoCount(const int&)
{
	NotWritten("APhotoAlbum::SetMaxPhotoCount");
}

// ?SetObjectiveScore@APhotoAlbum@@QAEXABH@Z
void APhotoAlbum::SetObjectiveScore(const int&)
{
	NotWritten("APhotoAlbum::SetObjectiveScore");
}

// ?AttachPhotoAlbum@APhotoAlbumDialog@@QAEXPAVAPhotoAlbum@@@Z
void APhotoAlbumDialog::AttachPhotoAlbum(APhotoAlbum*)
{
	NotWritten("APhotoAlbumDialog::AttachPhotoAlbum");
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

// ?GetClass@AVisSafariComponent@@UBEAAVTClass@Toshi@@XZ
Toshi::TClass& AVisSafariComponent::GetClass() const
{
	NotWritten("AVisSafariComponent::GetClass");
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

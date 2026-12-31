// Functions of SimJP.exe that finished classes call but that are not written yet. jpog.exe and the tests compile this
// file, the library jpog_game does not, so nothing here counts as done. Remove a function when the real one exists.

#include "game/AAnimBreakpoint.h"
#include "game/ABuildingCamState.h"
#include "game/ADefaultState.h"
#include "game/ADinoMoveState.h"
#include "game/AEnclosureAnalyser.h"
#include "game/AEnvironmentManager.h"
#include "game/AGameState.h"
#include "game/ALoadSaveState.h"
#include "game/AMissionController.h"
#include "game/AParkManager.h"
#include "game/ASafariSteer.h"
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
#include "game/AVisibleUnit.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TManagedPtr.h"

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

// ?m_sClass@ADefaultState@@2VTClass@Toshi@@A
Toshi::TClass ADefaultState::m_sClass("ADefaultState", &AGameState::m_sClass, nullptr, nullptr, nullptr, nullptr,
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

// ?s_pInstance@AMissionController@@2PAV1@A
AMissionController* AMissionController::s_pInstance = nullptr;

// ??0ABuildingCamState@@QAE@PAVAUnit@@@Z
ABuildingCamState::ABuildingCamState(AUnit*)
{
	NotWritten("ABuildingCamState::ABuildingCamState");
}

// ?CreateState@ALoadSaveState@@SGPAV1@I@Z
ALoadSaveState* ALoadSaveState::CreateState(unsigned int)
{
	NotWritten("ALoadSaveState::CreateState");
}

// ?GetClassIndividualCount@AEnclosureAnalyser@@QAEXQAH@Z
void AEnclosureAnalyser::GetClassIndividualCount(int* const)
{
	NotWritten("AEnclosureAnalyser::GetClassIndividualCount");
}

// ?GetClassSpeciesCount@AEnclosureAnalyser@@QAEXQAH@Z
void AEnclosureAnalyser::GetClassSpeciesCount(int* const)
{
	NotWritten("AEnclosureAnalyser::GetClassSpeciesCount");
}

// ?GetExperienceScore@AEnclosureAnalyser@@QAEMXZ
float AEnclosureAnalyser::GetExperienceScore()
{
	NotWritten("AEnclosureAnalyser::GetExperienceScore");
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

// ?IsSteerState@ASafariSteer@@QAE_NABH@Z
bool ASafariSteer::IsSteerState(const int&)
{
	NotWritten("ASafariSteer::IsSteerState");
}

// ?StartSteer@ASafariSteer@@QAEXXZ
void ASafariSteer::StartSteer()
{
	NotWritten("ASafariSteer::StartSteer");
}

// ?StopSteer@ASafariSteer@@QAEXXZ
void ASafariSteer::StopSteer()
{
	NotWritten("ASafariSteer::StopSteer");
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

// ??0AUnitMaintenanceState@@QAE@V?$TManagedPtr@VAUnitProxy@@@Toshi@@@Z
AUnitMaintenanceState::AUnitMaintenanceState(Toshi::TManagedPtr<AUnitProxy>)
{
	NotWritten("AUnitMaintenanceState::AUnitMaintenanceState");
}

// ??0ATacMapState@@QAE@XZ
ATacMapState::ATacMapState()
{
	NotWritten("ATacMapState::ATacMapState");
}

// ??0ADinoMoveState@@QAE@PAVAUnitDinosaur@@@Z
ADinoMoveState::ADinoMoveState(AUnitDinosaur*)
{
	NotWritten("ADinoMoveState::ADinoMoveState");
}

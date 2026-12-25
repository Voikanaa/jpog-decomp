// Functions of SimJP.exe that finished classes call but that are not written yet. jpog.exe and the tests compile this
// file, the library jpog_game does not, so nothing here counts as done. Remove a function when the real one exists.

#include "game/AActiveUnit.h"
#include "game/AAnimBreakpoint.h"
#include "game/ABuildingCamState.h"
#include "game/ADNAInventoryDialog.h"
#include "game/ADefaultState.h"
#include "game/ADinoBehaviourLOD.h"
#include "game/ADrivesEnumeration.h"
#include "game/AEnclosureAnalyser.h"
#include "game/AEnvironmentManager.h"
#include "game/AFollowState.h"
#include "game/AFossilHuntDialog.h"
#include "game/AFossilMarketDialog.h"
#include "game/AGUICommands.h"
#include "game/AGUISystem.h"
#include "game/AGameDialog.h"
#include "game/AGameMenuState.h"
#include "game/AHeadOfficeGameEventDialog.h"
#include "game/AHeadOfficeObjectivesDialog.h"
#include "game/AHeadOfficePerformanceDialog.h"
#include "game/AMailReadingState.h"
#include "game/AMessagePopup.h"
#include "game/AMessagePopupState.h"
#include "game/AMissionController.h"
#include "game/AModalDialogState.h"
#include "game/AParkEventSystem.h"
#include "game/AParkGuestbookDialog.h"
#include "game/AParkManager.h"
#include "game/APathLayingState.h"
#include "game/AResearchDialog.h"
#include "game/ASafariSteer.h"
#include "game/ASaveData.h"
#include "game/ASelectState.h"
#include "game/AShootingUnitComponent.h"
#include "game/AStartMenuState.h"
#include "game/AStructureSummaryDialog.h"
#include "game/ATerritoryDecalUpdate.h"
#include "game/ATreeManager.h"
#include "game/AUnit.h"
#include "game/AUnitArtifact.h"
#include "game/AUnitBuildingDialog.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitFood.h"
#include "game/AUnitInfoState.h"
#include "game/AUnitOrders.h"
#include "game/AUnitOrdersState.h"
#include "game/AUnitProxy.h"
#include "game/AUnitTerritory.h"
#include "game/AVisibleUnit.h"
#include "pguicore/PGUIMenuTreeItemStyle.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TManagedPtr.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/strings/TCString.h"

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

// ?m_sClass@AFollowState@@2VTClass@Toshi@@A
Toshi::TClass AFollowState::m_sClass("AFollowState", nullptr, nullptr, nullptr, nullptr, nullptr, 0x10000);

// ?m_sClass@AHeadOfficeGameEventDialog@@2VTClass@Toshi@@A
Toshi::TClass AHeadOfficeGameEventDialog::m_sClass("AHeadOfficeGameEventDialog", &AGameDialog::m_sClass, nullptr,
                                                   nullptr, nullptr, nullptr, 0x10000);

// ?m_sClass@AHeadOfficePerformanceDialog@@2VTClass@Toshi@@A
Toshi::TClass AHeadOfficePerformanceDialog::m_sClass("AHeadOfficePerformanceDialog", &AGameDialog::m_sClass, nullptr,
                                                     nullptr, nullptr, nullptr, 0x10000);

// ?m_sClass@AMessagePopup@@2VTClass@Toshi@@A
Toshi::TClass AMessagePopup::m_sClass("AMessagePopup", &AGameDialog::m_sClass, nullptr, nullptr, nullptr, nullptr,
                                      0x10000);

// ?m_sClass@AParkGuestbookDialog@@2VTClass@Toshi@@A
Toshi::TClass AParkGuestbookDialog::m_sClass("AParkGuestbookDialog", nullptr, nullptr, nullptr, nullptr, nullptr,
                                             0x10000);

// ?m_sClass@AShootingUnitComponent@@2VTClass@Toshi@@A
Toshi::TClass AShootingUnitComponent::m_sClass("AShootingUnitComponent", nullptr, nullptr, nullptr, nullptr, nullptr,
                                               0x10000);

// ?m_sClass@AStructureSummaryDialog@@2VTClass@Toshi@@A
Toshi::TClass AStructureSummaryDialog::m_sClass("AStructureSummaryDialog", nullptr, nullptr, nullptr, nullptr, nullptr,
                                                0x10000);

// ?m_sClass@AUnitBuildingDialog@@2VTClass@Toshi@@A
Toshi::TClass AUnitBuildingDialog::m_sClass("AUnitBuildingDialog", nullptr, nullptr, nullptr, nullptr, nullptr,
                                            0x10000);

// ?m_sClass@AUnitDinosaur@@2VTClass@Toshi@@A
Toshi::TClass AUnitDinosaur::m_sClass("AUnitDinosaur", nullptr, nullptr, nullptr, nullptr, nullptr, 0x10000);

// ?m_sClass@AUnitInfoState@@2VTClass@Toshi@@A
Toshi::TClass AUnitInfoState::m_sClass("AUnitInfoState", nullptr, nullptr, nullptr, nullptr, nullptr, 0x10000);

// ?m_sClass@ADNAInventoryDialog@@2VTClass@Toshi@@A
Toshi::TClass ADNAInventoryDialog::m_sClass("ADNAInventoryDialog", nullptr, nullptr, nullptr, nullptr, nullptr,
                                            0x10000);

// ?m_sClass@AFossilHuntDialog@@2VTClass@Toshi@@A
Toshi::TClass AFossilHuntDialog::m_sClass("AFossilHuntDialog", nullptr, nullptr, nullptr, nullptr, nullptr, 0x10000);

// ?m_sClass@AFossilMarketDialog@@2VTClass@Toshi@@A
Toshi::TClass AFossilMarketDialog::m_sClass("AFossilMarketDialog", nullptr, nullptr, nullptr, nullptr, nullptr,
                                            0x10000);

// ?m_sClass@AHeadOfficeObjectivesDialog@@2VTClass@Toshi@@A
Toshi::TClass AHeadOfficeObjectivesDialog::m_sClass("AHeadOfficeObjectivesDialog", nullptr, nullptr, nullptr, nullptr,
                                                    nullptr, 0x10000);

// ?m_sClass@AResearchDialog@@2VTClass@Toshi@@A
Toshi::TClass AResearchDialog::m_sClass("AResearchDialog", nullptr, nullptr, nullptr, nullptr, nullptr, 0x10000);

// ?s_pInstance@AMissionController@@2PAV1@A
AMissionController* AMissionController::s_pInstance = nullptr;

// ??0ABuildingCamState@@QAE@PAVAUnit@@@Z
ABuildingCamState::ABuildingCamState(AUnit*)
{
	NotWritten("ABuildingCamState::ABuildingCamState");
}

// ??0AGameMenuState@@QAE@ABVTPCString@Toshi@@@Z
AGameMenuState::AGameMenuState(const Toshi::TPCString&)
{
	NotWritten("AGameMenuState::AGameMenuState");
}

// ??0AMailReadingState@@QAE@XZ
AMailReadingState::AMailReadingState()
{
	NotWritten("AMailReadingState::AMailReadingState");
}

// ??0APathLayingState@@QAE@PAVARoadPoint@@@Z
APathLayingState::APathLayingState(ARoadPoint*)
{
	NotWritten("APathLayingState::APathLayingState");
}

// ??0AStartMenuState@@QAE@XZ
AStartMenuState::AStartMenuState()
{
	NotWritten("AStartMenuState::AStartMenuState");
}

// ?IsFolderSetEmpty@AParkEventSystem@@QBE_NXZ
bool AParkEventSystem::IsFolderSetEmpty() const
{
	NotWritten("AParkEventSystem::IsFolderSetEmpty");
}

// ?UpdateBehaviour@ADinoBehaviourLOD@@UAEXPAVAActiveUnit@@W4DRIVES_ENUMERATION@ADrivesEnumeration@@M@Z
void ADinoBehaviourLOD::UpdateBehaviour(AActiveUnit*, ADrivesEnumeration::DRIVES_ENUMERATION, float)
{
	NotWritten("ADinoBehaviourLOD::UpdateBehaviour");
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

// ?ActivateDialog@AGUISystem@@QAE_NPAVAGameDialog@@W4DialogLocation@1@@Z
bool AGUISystem::ActivateDialog(AGameDialog*, DialogLocation)
{
	NotWritten("AGUISystem::ActivateDialog");
}

// ?DeactivateDialog@AGUISystem@@QAE_NPAVAGameDialog@@@Z
bool AGUISystem::DeactivateDialog(AGameDialog*)
{
	NotWritten("AGUISystem::DeactivateDialog");
}

// ?GetDialogFieldManager@AGUISystem@@QBEPAVADialogFieldManager@@XZ
ADialogFieldManager* AGUISystem::GetDialogFieldManager() const
{
	NotWritten("AGUISystem::GetDialogFieldManager");
}

// ?GetCachedBuildingDialog@AGUISystem@@QAEPAVAGameDialog@@PAVAUnitFactoryUnitType@@@Z
AGameDialog* AGUISystem::GetCachedBuildingDialog(AUnitFactoryUnitType*)
{
	NotWritten("AGUISystem::GetCachedBuildingDialog");
}

// ?GetCachedGameDialog@AGUISystem@@QAEPAVAGameDialog@@PBVTClass@Toshi@@@Z
AGameDialog* AGUISystem::GetCachedGameDialog(const Toshi::TClass*)
{
	NotWritten("AGUISystem::GetCachedGameDialog");
}

// ?GetCachedUnitDialog@AGUISystem@@QAEPAVAGameDialog@@PAVAUnitFactoryUnitType@@@Z
AGameDialog* AGUISystem::GetCachedUnitDialog(AUnitFactoryUnitType*)
{
	NotWritten("AGUISystem::GetCachedUnitDialog");
}

// ?GetDiscMenuStyle@AGUISystem@@QAEPAVPGUIMenuTreeItemStyle@@XZ
PGUIMenuTreeItemStyle* AGUISystem::GetDiscMenuStyle()
{
	NotWritten("AGUISystem::GetDiscMenuStyle");
}

// ??0AMessagePopupState@@QAE@ABVTLString@Toshi@@0_NW4eSimJPCommandEnum@AGUICommands@@2221M@Z
AMessagePopupState::AMessagePopupState(const Toshi::TLString&, const Toshi::TLString&, bool,
                                       AGUICommands::eSimJPCommandEnum, AGUICommands::eSimJPCommandEnum,
                                       AGUICommands::eSimJPCommandEnum, AGUICommands::eSimJPCommandEnum, bool, float)
{
	NotWritten("AMessagePopupState::AMessagePopupState");
}

// ?AddLocationEvent@AParkEventSystem@@QAEXHABVTVector3@Toshi@@@Z
void AParkEventSystem::AddLocationEvent(int, const Toshi::TVector3&)
{
	NotWritten("AParkEventSystem::AddLocationEvent");
}

// ?AddLocationEvent@AParkEventSystem@@QAEXHABVTVector3@Toshi@@ABVPPropertyValue@@@Z
void AParkEventSystem::AddLocationEvent(int, const Toshi::TVector3&, const PPropertyValue&)
{
	NotWritten("AParkEventSystem::AddLocationEvent");
}

// ?AddLocationEvent@AParkEventSystem@@QAEXHABVTVector3@Toshi@@ABVPPropertyValue@@1@Z
void AParkEventSystem::AddLocationEvent(int, const Toshi::TVector3&, const PPropertyValue&, const PPropertyValue&)
{
	NotWritten("AParkEventSystem::AddLocationEvent");
}

// ?AddUnitEvent@AParkEventSystem@@QAEXHV?$TManagedPtr@VAUnitProxy@@@Toshi@@ABVPPropertyValue@@@Z
void AParkEventSystem::AddUnitEvent(int, Toshi::TManagedPtr<AUnitProxy>, const PPropertyValue&)
{
	NotWritten("AParkEventSystem::AddUnitEvent");
}

// ?AddUnitEvent@AParkEventSystem@@QAEXHV?$TManagedPtr@VAUnitProxy@@@Toshi@@ABVPPropertyValue@@1@Z
void AParkEventSystem::AddUnitEvent(int, Toshi::TManagedPtr<AUnitProxy>, const PPropertyValue&, const PPropertyValue&)
{
	NotWritten("AParkEventSystem::AddUnitEvent");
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

// ??0ASafariPoint@@QAE@XZ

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

// ??0ASelectState@@QAE@V?$TManagedPtr@VAUnitProxy@@@Toshi@@@Z
ASelectState::ASelectState(Toshi::TManagedPtr<AUnitProxy>)
{
	NotWritten("ASelectState::ASelectState");
}

// ?SelectStructure@AStructureSummaryDialog@@QAEXPBVAUnit@@@Z
void AStructureSummaryDialog::SelectStructure(const AUnit*)
{
	NotWritten("AStructureSummaryDialog::SelectStructure");
}

// ??0ATerritoryDecalUpdate@@QAE@XZ
ATerritoryDecalUpdate::ATerritoryDecalUpdate()
{
	NotWritten("ATerritoryDecalUpdate::ATerritoryDecalUpdate");
}

// ??1ATerritoryDecalUpdate@@UAE@XZ
ATerritoryDecalUpdate::~ATerritoryDecalUpdate()
{
	NotWritten("ATerritoryDecalUpdate::~ATerritoryDecalUpdate");
}

// ?IsTerritory@ATerritoryDecalUpdate@@QAE_NABVAUnitTerritory@@@Z
bool ATerritoryDecalUpdate::IsTerritory(const AUnitTerritory&)
{
	NotWritten("ATerritoryDecalUpdate::IsTerritory");
}

// ?Update@ATerritoryDecalUpdate@@QAE_NM@Z
bool ATerritoryDecalUpdate::Update(float)
{
	NotWritten("ATerritoryDecalUpdate::Update");
}

// ?SetUpdateOn@ATerritoryDecalUpdate@@QAEXAAVAUnitTerritory@@M@Z
void ATerritoryDecalUpdate::SetUpdateOn(AUnitTerritory&, float)
{
	NotWritten("ATerritoryDecalUpdate::SetUpdateOn");
}

// ?ReduceDensity@ATreeManager@@QAEXIII@Z
void ATreeManager::ReduceDensity(unsigned int, unsigned int, unsigned int)
{
	NotWritten("ATreeManager::ReduceDensity");
}

// ?ShowMaintenancePopup@AUnitBuildingDialog@@QAEX_N@Z
void AUnitBuildingDialog::ShowMaintenancePopup(bool)
{
	NotWritten("AUnitBuildingDialog::ShowMaintenancePopup");
}

// ?AddKillExpScore@AUnitDinosaur@@QAE_NHM_N@Z
bool AUnitDinosaur::AddKillExpScore(int, float, bool)
{
	NotWritten("AUnitDinosaur::AddKillExpScore");
}

// ?DecreaseRampageTime@AUnitDinosaur@@QAE_NM@Z
bool AUnitDinosaur::DecreaseRampageTime(float)
{
	NotWritten("AUnitDinosaur::DecreaseRampageTime");
}

// ?IsCarnivore@AUnitDinosaur@@QBE_NXZ
bool AUnitDinosaur::IsCarnivore() const
{
	NotWritten("AUnitDinosaur::IsCarnivore");
}

// ?IsComatose@AUnitDinosaur@@QBE_NXZ
bool AUnitDinosaur::IsComatose() const
{
	NotWritten("AUnitDinosaur::IsComatose");
}

// ?IsProperDinosaur@AUnitDinosaur@@QBE_NXZ
bool AUnitDinosaur::IsProperDinosaur() const
{
	NotWritten("AUnitDinosaur::IsProperDinosaur");
}

// ?SetHealthFlash@AUnitDinosaur@@QAE_NXZ
bool AUnitDinosaur::SetHealthFlash()
{
	NotWritten("AUnitDinosaur::SetHealthFlash");
}

// ?SetMaxRampageTime@AUnitDinosaur@@QAE_NM@Z
bool AUnitDinosaur::SetMaxRampageTime(float)
{
	NotWritten("AUnitDinosaur::SetMaxRampageTime");
}

// ?SetRampageTime@AUnitDinosaur@@QAE_NM@Z
bool AUnitDinosaur::SetRampageTime(float)
{
	NotWritten("AUnitDinosaur::SetRampageTime");
}

// ?GetKillCauseString@AUnitDinosaur@@QAEPBDI@Z
const char* AUnitDinosaur::GetKillCauseString(unsigned int)
{
	NotWritten("AUnitDinosaur::GetKillCauseString");
}

// ?GetRampageTime@AUnitDinosaur@@QAEMXZ
float AUnitDinosaur::GetRampageTime()
{
	NotWritten("AUnitDinosaur::GetRampageTime");
}

// ?GetDinoIndex@AUnitDinosaur@@QAEHXZ
int AUnitDinosaur::GetDinoIndex()
{
	NotWritten("AUnitDinosaur::GetDinoIndex");
}

// ?GetKillCause@AUnitDinosaur@@QBEIXZ
unsigned int AUnitDinosaur::GetKillCause() const
{
	NotWritten("AUnitDinosaur::GetKillCause");
}

// ?ClearComatose@AUnitDinosaur@@QAEXXZ
void AUnitDinosaur::ClearComatose()
{
	NotWritten("AUnitDinosaur::ClearComatose");
}

// ?MusterUnit@AUnitDinosaur@@QAEXABVTVector3@Toshi@@ABVAUnit@@W4EMUSTERPRIORITY@1@@Z
void AUnitDinosaur::MusterUnit(const Toshi::TVector3&, const AUnit&, AUnitDinosaur::EMUSTERPRIORITY)
{
	NotWritten("AUnitDinosaur::MusterUnit");
}

// ??0AUnitInfoState@@QAE@V?$TManagedPtr@VAUnitProxy@@@Toshi@@@Z
AUnitInfoState::AUnitInfoState(Toshi::TManagedPtr<AUnitProxy>)
{
	NotWritten("AUnitInfoState::AUnitInfoState");
}

// ??0AUnitOrdersState@@QAE@V?$TManagedPtr@VAUnitProxy@@@Toshi@@W4Type@AUnitOrder@@@Z
AUnitOrdersState::AUnitOrdersState(Toshi::TManagedPtr<AUnitProxy>, AUnitOrder::Type)
{
	NotWritten("AUnitOrdersState::AUnitOrdersState");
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

// ?EnableDecal@AUnitTerritory@@QAEX_N@Z
void AUnitTerritory::EnableDecal(bool)
{
	NotWritten("AUnitTerritory::EnableDecal");
}

// ?AddTerritoryFactor@AUnitTerritory@@QAE_NW4TERRITORY_FACTORS@1@ABVTVector3@Toshi@@MABVAUnit@@@Z
bool AUnitTerritory::AddTerritoryFactor(AUnitTerritory::TERRITORY_FACTORS, const Toshi::TVector3&, float, const AUnit&)
{
	NotWritten("AUnitTerritory::AddTerritoryFactor");
}

// ?AddTerritoryFactor@AUnitTerritory@@QAE_NABVTCString@Toshi@@PBVTVector3@3@PBVAUnit@@ABV5@@Z
bool AUnitTerritory::AddTerritoryFactor(const Toshi::TCString&, const Toshi::TVector3*, const AUnit*, const AUnit&)
{
	NotWritten("AUnitTerritory::AddTerritoryFactor");
}

// ?Deserialise@AUnitTerritory@@QAE_NAAVASaveData@@@Z
bool AUnitTerritory::Deserialise(ASaveData&)
{
	NotWritten("AUnitTerritory::Deserialise");
}

// ?Serialise@AUnitTerritory@@QAE_NAAVASaveData@@@Z
bool AUnitTerritory::Serialise(ASaveData&)
{
	NotWritten("AUnitTerritory::Serialise");
}

// ?GetTerritoryCentre@AUnitTerritory@@QAEABVTVector3@Toshi@@XZ
const Toshi::TVector3& AUnitTerritory::GetTerritoryCentre()
{
	NotWritten("AUnitTerritory::GetTerritoryCentre");
}

// ?GetTerritoryRadius@AUnitTerritory@@QAE?BMXZ
JPOG_CONST_RESULT float AUnitTerritory::GetTerritoryRadius()
{
	NotWritten("AUnitTerritory::GetTerritoryRadius");
}

// ?GetTerritoryRadiusSq@AUnitTerritory@@QAE?BMXZ
JPOG_CONST_RESULT float AUnitTerritory::GetTerritoryRadiusSq()
{
	NotWritten("AUnitTerritory::GetTerritoryRadiusSq");
}

// ?GetNumFactors@AUnitTerritory@@QAEHXZ
int AUnitTerritory::GetNumFactors()
{
	NotWritten("AUnitTerritory::GetNumFactors");
}

// ?UpdateTerritory@AUnitTerritory@@QAEXXZ
void AUnitTerritory::UpdateTerritory()
{
	NotWritten("AUnitTerritory::UpdateTerritory");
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

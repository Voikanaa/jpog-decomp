// Functions of SimJP.exe that finished classes call but that are not written yet. jpog.exe and the tests compile this
// file, the library jpog_game does not, so nothing here counts as done. Remove a function when the real one exists.

#include "game/AAnimBreakpoint.h"
#include "game/ADefaultState.h"
#include "game/ADinoBehaviourLOD.h"
#include "game/ADiseaseManager.h"
#include "game/ADrivesEnumeration.h"
#include "game/AEnvironmentManager.h"
#include "game/AFlockManager.h"
#include "game/AGUICommands.h"
#include "game/AGUISystem.h"
#include "game/AGameDialog.h"
#include "game/AMessagePopupState.h"
#include "game/AMissionController.h"
#include "game/AResearchItem.h"
#include "game/ARoadSegment.h"
#include "game/ASaveData.h"
#include "game/ASelectState.h"
#include "game/ASteerManager.h"
#include "game/ATerritoryDecalUpdate.h"
#include "game/AUnit.h"
#include "game/AUnitBuildingDialog.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitIcons.h"
#include "game/AUnitInfoState.h"
#include "game/AUnitOrders.h"
#include "game/AUnitOrdersState.h"
#include "game/AUnitProxy.h"
#include "game/AUnitSelection.h"
#include "game/AVisibleUnit.h"
#include "game/AVisitorInterface.h"
#include "pguicore/PGUIMenuTreeItemStyle.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TManagedPtr.h"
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

// ?m_sClass@ADefaultState@@2VTClass@Toshi@@A
Toshi::TClass ADefaultState::m_sClass("ADefaultState", nullptr, nullptr, nullptr, nullptr, nullptr, 0x10000);

// ?m_sClass@AGameDialog@@2VTClass@Toshi@@A
Toshi::TClass AGameDialog::m_sClass("AGameDialog", nullptr, nullptr, nullptr, nullptr, nullptr, 0x10000);

// ?m_sClass@AUnitBuildingDialog@@2VTClass@Toshi@@A
Toshi::TClass AUnitBuildingDialog::m_sClass("AUnitBuildingDialog", nullptr, nullptr, nullptr, nullptr, nullptr,
                                            0x10000);

// ?m_sClass@AUnitInfoState@@2VTClass@Toshi@@A
Toshi::TClass AUnitInfoState::m_sClass("AUnitInfoState", nullptr, nullptr, nullptr, nullptr, nullptr, 0x10000);

// ?s_pInstance@AMissionController@@2PAV1@A
AMissionController* AMissionController::s_pInstance = nullptr;

// ?UpdateBehaviour@ADinoBehaviourLOD@@UAEXPAVAActiveUnit@@W4DRIVES_ENUMERATION@ADrivesEnumeration@@M@Z
void ADinoBehaviourLOD::UpdateBehaviour(AActiveUnit*, ADrivesEnumeration::DRIVES_ENUMERATION, float)
{
	NotWritten("ADinoBehaviourLOD::UpdateBehaviour");
}

// ??0ADiseaseManager@@QAE@XZ
ADiseaseManager::ADiseaseManager()
{
	NotWritten("ADiseaseManager::ADiseaseManager");
}

// ??1ADiseaseManager@@UAE@XZ
ADiseaseManager::~ADiseaseManager()
{
	NotWritten("ADiseaseManager::~ADiseaseManager");
}

// ?GetClass@ADiseaseManager@@UBEAAVTClass@Toshi@@XZ
Toshi::TClass& ADiseaseManager::GetClass() const
{
	NotWritten("ADiseaseManager::GetClass");
}

// ?Create@ADiseaseManager@@QAE_NXZ
bool ADiseaseManager::Create()
{
	NotWritten("ADiseaseManager::Create");
}

// ?Deserialise@ADiseaseManager@@QAE_NAAVASaveData@@@Z
bool ADiseaseManager::Deserialise(ASaveData&)
{
	NotWritten("ADiseaseManager::Deserialise");
}

// ?Serialise@ADiseaseManager@@QAE_NAAVASaveData@@@Z
bool ADiseaseManager::Serialise(ASaveData&)
{
	NotWritten("ADiseaseManager::Serialise");
}

// ?Update@ADiseaseManager@@QAEXM@Z
void ADiseaseManager::Update(float)
{
	NotWritten("ADiseaseManager::Update");
}

// ?RecomputeTerrainScore@AEnvironmentManager@@QAEXII@Z
void AEnvironmentManager::RecomputeTerrainScore(unsigned int, unsigned int)
{
	NotWritten("AEnvironmentManager::RecomputeTerrainScore");
}

// ??0AFlockManager@@QAE@XZ
AFlockManager::AFlockManager()
{
	NotWritten("AFlockManager::AFlockManager");
}

// ??1AFlockManager@@UAE@XZ
AFlockManager::~AFlockManager()
{
	NotWritten("AFlockManager::~AFlockManager");
}

// ?GetClass@AFlockManager@@UBEAAVTClass@Toshi@@XZ
Toshi::TClass& AFlockManager::GetClass() const
{
	NotWritten("AFlockManager::GetClass");
}

// ?Create@AFlockManager@@QAE_NXZ
bool AFlockManager::Create()
{
	NotWritten("AFlockManager::Create");
}

// ?Deserialise@AFlockManager@@QAE_NAAVASaveData@@@Z
bool AFlockManager::Deserialise(ASaveData&)
{
	NotWritten("AFlockManager::Deserialise");
}

// ?Serialise@AFlockManager@@QAE_NAAVASaveData@@@Z
bool AFlockManager::Serialise(ASaveData&)
{
	NotWritten("AFlockManager::Serialise");
}

// ?RenderDebugData@AFlockManager@@QAEXXZ
void AFlockManager::RenderDebugData()
{
	NotWritten("AFlockManager::RenderDebugData");
}

// ?Update@AFlockManager@@QAEXM@Z
void AFlockManager::Update(float)
{
	NotWritten("AFlockManager::Update");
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

// ?IsMissionSiteB@AMissionController@@QBE_NH@Z
bool AMissionController::IsMissionSiteB(int) const
{
	NotWritten("AMissionController::IsMissionSiteB");
}

// ?GetName@AResearchItem@@QBE?AVTPCString@Toshi@@XZ
Toshi::TPCString AResearchItem::GetName() const
{
	NotWritten("AResearchItem::GetName");
}

// ?GetUserCount@ARoadSegment@@QBEHXZ
int ARoadSegment::GetUserCount() const
{
	NotWritten("ARoadSegment::GetUserCount");
}

// ??0ASelectState@@QAE@V?$TManagedPtr@VAUnitProxy@@@Toshi@@@Z
ASelectState::ASelectState(Toshi::TManagedPtr<AUnitProxy>)
{
	NotWritten("ASelectState::ASelectState");
}

// ?GetSteerManager@ASteerManager@@SGPAV1@XZ
ASteerManager* ASteerManager::GetSteerManager()
{
	NotWritten("ASteerManager::GetSteerManager");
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

// ?ShowMaintenancePopup@AUnitBuildingDialog@@QAEX_N@Z
void AUnitBuildingDialog::ShowMaintenancePopup(bool)
{
	NotWritten("AUnitBuildingDialog::ShowMaintenancePopup");
}

// ??0AUnitIcons@@QAE@XZ
AUnitIcons::AUnitIcons()
{
	NotWritten("AUnitIcons::AUnitIcons");
}

// ??1AUnitIcons@@UAE@XZ
AUnitIcons::~AUnitIcons()
{
	NotWritten("AUnitIcons::~AUnitIcons");
}

// ?GetClass@AUnitIcons@@UBEAAVTClass@Toshi@@XZ
Toshi::TClass& AUnitIcons::GetClass() const
{
	NotWritten("AUnitIcons::GetClass");
}

// ?Create@AUnitIcons@@QAE_NXZ
bool AUnitIcons::Create()
{
	NotWritten("AUnitIcons::Create");
}

// ?Deserialise@AUnitIcons@@UAE_NAAVASaveData@@@Z
bool AUnitIcons::Deserialise(ASaveData&)
{
	NotWritten("AUnitIcons::Deserialise");
}

// ?Serialise@AUnitIcons@@UAE_NAAVASaveData@@@Z
bool AUnitIcons::Serialise(ASaveData&)
{
	NotWritten("AUnitIcons::Serialise");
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

// ?GetSelectedUnit@AUnitSelection@@QAEPAVAUnit@@XZ
AUnit* AUnitSelection::GetSelectedUnit()
{
	NotWritten("AUnitSelection::GetSelectedUnit");
}

// ?SetSelectedUnit@AUnitSelection@@QAEXPBVAUnit@@@Z
void AUnitSelection::SetSelectedUnit(const AUnit*)
{
	NotWritten("AUnitSelection::SetSelectedUnit");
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

// ?StaticUpdate@AVisitorInterface@@SGXM@Z
void AVisitorInterface::StaticUpdate(float)
{
	NotWritten("AVisitorInterface::StaticUpdate");
}

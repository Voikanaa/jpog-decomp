// Functions of SimJP.exe that finished classes call but that are not written yet. jpog.exe and the tests compile this
// file, the library jpog_game does not, so nothing here counts as done. Remove a function when the real one exists.

#include "game/AActiveUnit.h"
#include "game/AActualStaffControllerList.h"
#include "game/AAnimBreakpoint.h"
#include "game/ABuildingCamState.h"
#include "game/ACreatureSteer.h"
#include "game/ADefaultState.h"
#include "game/ADinoBehaviourLOD.h"
#include "game/ADrivesEnumeration.h"
#include "game/AEnclosureAnalyser.h"
#include "game/AEnvironmentManager.h"
#include "game/AFollowState.h"
#include "game/AGUICommands.h"
#include "game/AGUISystem.h"
#include "game/AGameDialog.h"
#include "game/ALODRoadSteer.h"
#include "game/AMessagePopupState.h"
#include "game/AMissionController.h"
#include "game/AModalDialogState.h"
#include "game/AParkEntranceComponent.h"
#include "game/AParkEventSystem.h"
#include "game/AParkGuestbookDialog.h"
#include "game/AParkManager.h"
#include "game/ARoadIntersection.h"
#include "game/ARoadNetwork.h"
#include "game/ARoadPoint.h"
#include "game/ARoadSegment.h"
#include "game/ASafariPoint.h"
#include "game/ASafariSteer.h"
#include "game/ASaveData.h"
#include "game/ASelectState.h"
#include "game/AServiceTarget.h"
#include "game/ASteerManager.h"
#include "game/AStructureSummaryDialog.h"
#include "game/ATerritoryDecalUpdate.h"
#include "game/ATreeManager.h"
#include "game/AUnit.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitBuildingDialog.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitHelicopter.h"
#include "game/AUnitInfoState.h"
#include "game/AUnitOrders.h"
#include "game/AUnitOrdersState.h"
#include "game/AUnitProxy.h"
#include "game/AUnitSelection.h"
#include "game/AUnitTerritory.h"
#include "game/AVisShelterComponent.h"
#include "game/AVisibleUnit.h"
#include "game/AVisitorTemptation.h"
#include "game/AWallManager.h"
#include "pguicore/PGUIMenuTreeItemStyle.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TManagedPtr.h"
#include "toshi/kernel/containers/TNodeList.h"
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

// ?m_sClass@ACreatureSteer@@2VTClass@Toshi@@A
Toshi::TClass ACreatureSteer::m_sClass("ACreatureSteer", nullptr, nullptr, nullptr, nullptr, nullptr, 0x10000);

// ?m_sClass@ADefaultState@@2VTClass@Toshi@@A
Toshi::TClass ADefaultState::m_sClass("ADefaultState", nullptr, nullptr, nullptr, nullptr, nullptr, 0x10000);

// ?m_sClass@AFollowState@@2VTClass@Toshi@@A
Toshi::TClass AFollowState::m_sClass("AFollowState", nullptr, nullptr, nullptr, nullptr, nullptr, 0x10000);

// ?m_sClass@AGameDialog@@2VTClass@Toshi@@A
Toshi::TClass AGameDialog::m_sClass("AGameDialog", nullptr, nullptr, nullptr, nullptr, nullptr, 0x10000);

// ?m_sClass@ALODRoadSteer@@2VTClass@Toshi@@A
Toshi::TClass ALODRoadSteer::m_sClass("ALODRoadSteer", nullptr, nullptr, nullptr, nullptr, nullptr, 0x10000);

// ?m_sClass@AParkEntranceComponent@@2VTClass@Toshi@@A
Toshi::TClass AParkEntranceComponent::m_sClass("AParkEntranceComponent", nullptr, nullptr, nullptr, nullptr, nullptr,
                                               0x10000);

// ?m_sClass@AParkGuestbookDialog@@2VTClass@Toshi@@A
Toshi::TClass AParkGuestbookDialog::m_sClass("AParkGuestbookDialog", nullptr, nullptr, nullptr, nullptr, nullptr,
                                             0x10000);

// ?m_sClass@AStructureSummaryDialog@@2VTClass@Toshi@@A
Toshi::TClass AStructureSummaryDialog::m_sClass("AStructureSummaryDialog", nullptr, nullptr, nullptr, nullptr, nullptr,
                                                0x10000);

// ?m_sClass@AUnitBuildingDialog@@2VTClass@Toshi@@A
Toshi::TClass AUnitBuildingDialog::m_sClass("AUnitBuildingDialog", nullptr, nullptr, nullptr, nullptr, nullptr,
                                            0x10000);

// ?m_sClass@AUnitDinosaur@@2VTClass@Toshi@@A
Toshi::TClass AUnitDinosaur::m_sClass("AUnitDinosaur", nullptr, nullptr, nullptr, nullptr, nullptr, 0x10000);

// ?m_sClass@AUnitHelicopter@@2VTClass@Toshi@@A
Toshi::TClass AUnitHelicopter::m_sClass("AUnitHelicopter", nullptr, nullptr, nullptr, nullptr, nullptr, 0x10000);

// ?m_sClass@AUnitInfoState@@2VTClass@Toshi@@A
Toshi::TClass AUnitInfoState::m_sClass("AUnitInfoState", nullptr, nullptr, nullptr, nullptr, nullptr, 0x10000);

// ?m_sClass@AVisShelterComponent@@2VTClass@Toshi@@A
Toshi::TClass AVisShelterComponent::m_sClass("AVisShelterComponent", nullptr, nullptr, nullptr, nullptr, nullptr,
                                             0x10000);

// ?s_pInstance@AMissionController@@2PAV1@A
AMissionController* AMissionController::s_pInstance = nullptr;

// ?AddServiceTarget@AActualStaffControllerList@@QAEXPAVAServiceTarget@@@Z
void AActualStaffControllerList::AddServiceTarget(AServiceTarget*)
{
	NotWritten("AActualStaffControllerList::AddServiceTarget");
}

// ??0ABuildingCamState@@QAE@PAVAUnit@@@Z
ABuildingCamState::ABuildingCamState(AUnit*)
{
	NotWritten("ABuildingCamState::ABuildingCamState");
}

// ?GetSteerStuck@ACreatureSteer@@QBE_NXZ
bool ACreatureSteer::GetSteerStuck() const
{
	NotWritten("ACreatureSteer::GetSteerStuck");
}

// ?GetLevel@ACreatureSteer@@QBEIXZ
unsigned int ACreatureSteer::GetLevel() const
{
	NotWritten("ACreatureSteer::GetLevel");
}

// ?ClearSteerStuck@ACreatureSteer@@QAEXXZ
void ACreatureSteer::ClearSteerStuck()
{
	NotWritten("ACreatureSteer::ClearSteerStuck");
}

// ?SetFieldWeight@ACreatureSteer@@QAEXM@Z
void ACreatureSteer::SetFieldWeight(float)
{
	NotWritten("ACreatureSteer::SetFieldWeight");
}

// ?SetLevel@ACreatureSteer@@QAEXI@Z
void ACreatureSteer::SetLevel(unsigned int)
{
	NotWritten("ACreatureSteer::SetLevel");
}

// ?SetNoAvoidanceSteer@ACreatureSteer@@QAEX_N@Z
void ACreatureSteer::SetNoAvoidanceSteer(bool)
{
	NotWritten("ACreatureSteer::SetNoAvoidanceSteer");
}

// ?SetNoAvoidanceWorld@ACreatureSteer@@QAEX_N@Z
void ACreatureSteer::SetNoAvoidanceWorld(bool)
{
	NotWritten("ACreatureSteer::SetNoAvoidanceWorld");
}

// ?SetPathStraightening@ACreatureSteer@@QAEXM@Z
void ACreatureSteer::SetPathStraightening(float)
{
	NotWritten("ACreatureSteer::SetPathStraightening");
}

// ?SetPlanStaightening@ACreatureSteer@@QAEXM@Z
void ACreatureSteer::SetPlanStaightening(float)
{
	NotWritten("ACreatureSteer::SetPlanStaightening");
}

// ?SetSteerProcessing@ACreatureSteer@@QAEX_N@Z
void ACreatureSteer::SetSteerProcessing(bool)
{
	NotWritten("ACreatureSteer::SetSteerProcessing");
}

// ?SetTurnSpeedDampener@ACreatureSteer@@QAEXM@Z
void ACreatureSteer::SetTurnSpeedDampener(float)
{
	NotWritten("ACreatureSteer::SetTurnSpeedDampener");
}

// ?UpdateBehaviour@ADinoBehaviourLOD@@UAEXPAVAActiveUnit@@W4DRIVES_ENUMERATION@ADrivesEnumeration@@M@Z
void ADinoBehaviourLOD::UpdateBehaviour(AActiveUnit*, ADrivesEnumeration::DRIVES_ENUMERATION, float)
{
	NotWritten("ADinoBehaviourLOD::UpdateBehaviour");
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

// ??0AModalDialogState@@QAE@PBVTClass@Toshi@@@Z
AModalDialogState::AModalDialogState(const Toshi::TClass*)
{
	NotWritten("AModalDialogState::AModalDialogState");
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

// ?GetRoadNetwork@ARoadNetwork@@SGPAV1@XZ
ARoadNetwork* ARoadNetwork::GetRoadNetwork()
{
	NotWritten("ARoadNetwork::GetRoadNetwork");
}

// ?CreateRoadPoint@ARoadNetwork@@QAEPAVARoadPoint@@ABVTVector2@Toshi@@_N@Z
ARoadPoint* ARoadNetwork::CreateRoadPoint(const Toshi::TVector2&, bool)
{
	NotWritten("ARoadNetwork::CreateRoadPoint");
}

// ?GetClosestRoadPoint@ARoadNetwork@@QBEPAVARoadPoint@@ABVTVector3@Toshi@@M@Z
ARoadPoint* ARoadNetwork::GetClosestRoadPoint(const Toshi::TVector3&, float) const
{
	NotWritten("ARoadNetwork::GetClosestRoadPoint");
}

// ?ConnectRoadPointToNeighbours@ARoadNetwork@@QAE_NPAVARoadPoint@@@Z
bool ARoadNetwork::ConnectRoadPointToNeighbours(ARoadPoint*)
{
	NotWritten("ARoadNetwork::ConnectRoadPointToNeighbours");
}

// ?DeserialiseRoadPointPtr@ARoadNetwork@@QAEXAAVASaveData@@AAPAVARoadPoint@@@Z
void ARoadNetwork::DeserialiseRoadPointPtr(ASaveData&, ARoadPoint*&)
{
	NotWritten("ARoadNetwork::DeserialiseRoadPointPtr");
}

// ?SerialiseRoadPointPtr@ARoadNetwork@@QAEXAAVASaveData@@PBVARoadPoint@@@Z
void ARoadNetwork::SerialiseRoadPointPtr(ASaveData&, const ARoadPoint*)
{
	NotWritten("ARoadNetwork::SerialiseRoadPointPtr");
}

// ?GetRoadIntersection@ARoadPoint@@QBEPAVARoadIntersection@@XZ
ARoadIntersection* ARoadPoint::GetRoadIntersection() const
{
	NotWritten("ARoadPoint::GetRoadIntersection");
}

// ?GetOtherSegment@ARoadPoint@@QBEPAVARoadSegment@@ABV2@@Z
ARoadSegment* ARoadPoint::GetOtherSegment(const ARoadSegment&) const
{
	NotWritten("ARoadPoint::GetOtherSegment");
}

// ?IsConnected@ARoadPoint@@QBE_NPAV1@@Z
bool ARoadPoint::IsConnected(ARoadPoint*) const
{
	NotWritten("ARoadPoint::IsConnected");
}

// ?IsIntersection@ARoadPoint@@QBE_NXZ
bool ARoadPoint::IsIntersection() const
{
	NotWritten("ARoadPoint::IsIntersection");
}

// ?GetPosition@ARoadPoint@@QBEABURoadPosition@1@XZ
const ARoadPoint::RoadPosition& ARoadPoint::GetPosition() const
{
	NotWritten("ARoadPoint::GetPosition");
}

// ?GetTemptation@ARoadPoint@@QBEPBVAVisitorTemptation@@XZ
const AVisitorTemptation* ARoadPoint::GetTemptation() const
{
	NotWritten("ARoadPoint::GetTemptation");
}

// ?GetSegments@ARoadPoint@@QBEABV?$TNodeList@VARoadSegmentRefNode@@@Toshi@@XZ
const Toshi::TNodeList<ARoadSegmentRefNode>& ARoadPoint::GetSegments() const
{
	NotWritten("ARoadPoint::GetSegments");
}

// ?GetNumSegments@ARoadPoint@@QBEHXZ
int ARoadPoint::GetNumSegments() const
{
	NotWritten("ARoadPoint::GetNumSegments");
}

// ?AddBuilding@ARoadPoint@@QAEXPAVAUnitBuilding@@_N@Z
void ARoadPoint::AddBuilding(AUnitBuilding*, bool)
{
	NotWritten("ARoadPoint::AddBuilding");
}

// ?BuildDecals@ARoadPoint@@QAEXXZ
void ARoadPoint::BuildDecals()
{
	NotWritten("ARoadPoint::BuildDecals");
}

// ?GetDecisionTemptations@ARoadPoint@@QBEXQAVAVisitorTemptationRef@@AAH01@Z
void ARoadPoint::GetDecisionTemptations(AVisitorTemptationRef* const, int&, AVisitorTemptationRef* const, int&) const
{
	NotWritten("ARoadPoint::GetDecisionTemptations");
}

// ?RemoveBuilding@ARoadPoint@@QAEXAAVAUnitBuilding@@@Z
void ARoadPoint::RemoveBuilding(AUnitBuilding&)
{
	NotWritten("ARoadPoint::RemoveBuilding");
}

// ?SafeDirtyTemptation@ARoadPoint@@QAEXXZ
void ARoadPoint::SafeDirtyTemptation()
{
	NotWritten("ARoadPoint::SafeDirtyTemptation");
}

// ??0ASafariPoint@@QAE@XZ
ASafariPoint::ASafariPoint()
{
	NotWritten("ASafariPoint::ASafariPoint");
}

// ?BuildDecals@ASafariPoint@@QAEXXZ
void ASafariPoint::BuildDecals()
{
	NotWritten("ASafariPoint::BuildDecals");
}

// ?Destroy@ASafariPoint@@QAEXXZ
void ASafariPoint::Destroy()
{
	NotWritten("ASafariPoint::Destroy");
}

// ?SetPos@ASafariPoint@@QAEXAAVTVector2@Toshi@@@Z
void ASafariPoint::SetPos(Toshi::TVector2&)
{
	NotWritten("ASafariPoint::SetPos");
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

// ?GetRandomPoint@ASteerManager@@QAE_NAAVTVector2@Toshi@@I_N@Z
bool ASteerManager::GetRandomPoint(Toshi::TVector2&, unsigned int, bool)
{
	NotWritten("ASteerManager::GetRandomPoint");
}

// ?IsPassable@ASteerManager@@QAE_NAAVTVector2@Toshi@@I@Z
bool ASteerManager::IsPassable(Toshi::TVector2&, unsigned int)
{
	NotWritten("ASteerManager::IsPassable");
}

// ?UpdatePathfinding@ASteerManager@@QAEXIIII_N@Z
void ASteerManager::UpdatePathfinding(unsigned int, unsigned int, unsigned int, unsigned int, bool)
{
	NotWritten("ASteerManager::UpdatePathfinding");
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

// ?GetType1PointInRegion@ATreeManager@@QAE_NHHHHAAVTVector3@Toshi@@@Z
bool ATreeManager::GetType1PointInRegion(int, int, int, int, Toshi::TVector3&)
{
	NotWritten("ATreeManager::GetType1PointInRegion");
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

// ?ChangeWallIntoAddon@AWallManager@@QAEPAVAWallUnitNode@@PAV2@W4WALLADDON_TYPE@1@_NPAVAUnit@@@Z
AWallUnitNode* AWallManager::ChangeWallIntoAddon(AWallUnitNode*, AWallManager::WALLADDON_TYPE, bool, AUnit*)
{
	NotWritten("AWallManager::ChangeWallIntoAddon");
}

// ?GetClosestDinoBreakWall@AWallManager@@QAEPAVAWallUnitNode@@ABVTVector3@Toshi@@H@Z
AWallUnitNode* AWallManager::GetClosestDinoBreakWall(const Toshi::TVector3&, int)
{
	NotWritten("AWallManager::GetClosestDinoBreakWall");
}

// ?GetWall@AWallManager@@QAEPAVAWallUnitNode@@PAVAUnit@@@Z
AWallUnitNode* AWallManager::GetWall(AUnit*)
{
	NotWritten("AWallManager::GetWall");
}

// ?GetWall@AWallManager@@QBEPAVAWallUnitNode@@HHW4eWallDirEnum@@_N@Z
AWallUnitNode* AWallManager::GetWall(int, int, eWallDirEnum, bool) const
{
	NotWritten("AWallManager::GetWall");
}

// ?BreakWall@AWallManager@@QAEXAAVAUnit@@PAV2@@Z
void AWallManager::BreakWall(AUnit&, AUnit*)
{
	NotWritten("AWallManager::BreakWall");
}

// ?BreakWallSection@AWallManager@@QAEXABVTVector3@Toshi@@PAVAUnit@@@Z
void AWallManager::BreakWallSection(const Toshi::TVector3&, AUnit*)
{
	NotWritten("AWallManager::BreakWallSection");
}

// ?SetFenceExclusionZone@AWallManager@@QAEXAAVAUnit@@_N@Z
void AWallManager::SetFenceExclusionZone(AUnit&, bool)
{
	NotWritten("AWallManager::SetFenceExclusionZone");
}

// ?SetRenderBufDirty@AWallManager@@QAEXII@Z
void AWallManager::SetRenderBufDirty(unsigned int, unsigned int)
{
	NotWritten("AWallManager::SetRenderBufDirty");
}

// ?GetWallUnit@AWallUnitNode@@QAEPAVAUnit@@XZ
AUnit* AWallUnitNode::GetWallUnit()
{
	NotWritten("AWallUnitNode::GetWallUnit");
}

// ?IsElectric@AWallUnitNode@@QAE_NXZ
bool AWallUnitNode::IsElectric()
{
	NotWritten("AWallUnitNode::IsElectric");
}

// ?GetFacing@AWallUnitNode@@QBEABVTVector3@Toshi@@XZ
const Toshi::TVector3& AWallUnitNode::GetFacing() const
{
	NotWritten("AWallUnitNode::GetFacing");
}

// ?GetPosition@AWallUnitNode@@QBEABVTVector3@Toshi@@XZ
const Toshi::TVector3& AWallUnitNode::GetPosition() const
{
	NotWritten("AWallUnitNode::GetPosition");
}

// ?GetHealth@AWallUnitNode@@QBEMXZ
float AWallUnitNode::GetHealth() const
{
	NotWritten("AWallUnitNode::GetHealth");
}

// ?DecrHealth@AWallUnitNode@@QAEXM@Z
void AWallUnitNode::DecrHealth(float)
{
	NotWritten("AWallUnitNode::DecrHealth");
}

// ?SetElectric@AWallUnitNode@@QAEX_N@Z
void AWallUnitNode::SetElectric(bool)
{
	NotWritten("AWallUnitNode::SetElectric");
}

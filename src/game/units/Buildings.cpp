#include "game/units/Buildings.h"

#include "game/AActualStaffController.h"
#include "game/AConstants.h"
#include "game/AModalDialogState.h"
#include "game/AParkEventSystem.h"
#include "game/AParkManager.h"
#include "game/ARangerControllerList.h"
#include "game/ARootStateController.h"
#include "game/ASaveData.h"
#include "game/ASecurityCameraComponent.h"
#include "game/ATurretComponent.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitHelicopterCommon.h"
#include "game/AUnitManager.h"
#include "game/AUnitOrders.h"
#include "game/AUnitRangerDepotVaccineDialog.h"
#include "game/AUpgradeAccessor.h"
#include "game/AVisComponent.h"
#include "game/ParkState.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

namespace
{

constexpr int VERSION_WITH_FIRST_TIME = 2; // of the depots: the saved game has a flag that nobody uses

// Tells the player about the first building of the type.
void AddEventIfFirst(const AUnit& building, int event)
{
	if (!AUnitManager::GetUnitManager()->BeenCreated(building.GetTypeInfo()->GetTypeName()))
		AParkManager::GetParkEventSystem()->AddEvent(event, false, 0, 0.0f);
}

void SkipFirstTimeFlag(ASaveData& data)
{
	bool isFirstTime;
	data.GetValue("FirstTimePlaced", isFirstTime);
}

} // namespace

namespace jpog
{

JPOG_DEFINE_CLASS(AUnitAvoidBeacon, AUnitBuilding)
JPOG_DEFINE_CLASS(AUnitCarnFoodDisp, AUnitBuilding)
JPOG_DEFINE_CLASS(AUnitDinoLure, AUnitBuilding)
JPOG_DEFINE_CLASS(AUnitHerbFoodDisp, AUnitBuilding)
JPOG_DEFINE_CLASS(AUnitKiosk, AUnitBuilding)
JPOG_DEFINE_CLASS(AUnitMaintenanceDepot, AUnitBuilding)
JPOG_DEFINE_CLASS(AUnitPicnicArea, AUnitBuilding)
JPOG_DEFINE_CLASS(AUnitSecurityCamera, AUnitBuilding)
JPOG_DEFINE_CLASS(AUnitToilet, AUnitBuilding)
JPOG_DEFINE_CLASS(AUnitTurret, AUnitBuilding)
JPOG_DEFINE_CLASS(AUnitViewingPlatform, AUnitBuilding)
JPOG_DEFINE_CLASS(AUnitViewingVent, AUnitBuilding)
JPOG_DEFINE_CLASS(AUnitWelcomeCentre, AUnitBuilding)

float AUnitAvoidBeacon::GetMusterRange()
{
	return AConstants::GetFloatConstant(AConstantTypes::AvoidanceBeaconRadius);
}

void AUnitSecurityCamera::SetLightingNode(Toshi::TLightingNode* node)
{
	AVisibleUnit::SetLightingNode(node);
	if (AUnitComponent* component = GetComponentExactly(ASecurityCameraComponent::m_sClass))
		static_cast<ASecurityCameraComponent*>(component)->GetCameraUnit()->SetLightingNode(node);
}

void AUnitTurret::SetLightingNode(Toshi::TLightingNode* node)
{
	AVisibleUnit::SetLightingNode(node);
	if (AUnitComponent* component = GetComponentExactly(ATurretComponent::m_sClass))
		static_cast<ATurretComponent*>(component)->GetCameraUnit()->SetLightingNode(node);
}

AUnitOrders* AUnitViewingVent::ms_poOrders;

AUnitOrders* AUnitViewingVent::GetOrders()
{
	if (!ms_poOrders)
		ms_poOrders = new AUnitOrders(*StaticGetOrders());
	return ms_poOrders;
}

// The ranger depot

JPOG_DEFINE_CLASS_COMMON_WITH_VERSION(AUnitRangerDepot, AUnitBuilding, 0x30000)
JPOG_DEFINE_CREATE_FUNCTIONS(AUnitRangerDepot)

AAccessorTable AUnitRangerDepot::sm_oAccessorTable;

void TSTDCALL AUnitRangerDepot::InitialiseStatic()
{
	using Get = void (AUnitRangerDepot::*)(PPropertyValue&);
	using Set = void (AUnitRangerDepot::*)(const PPropertyValue&);
	using CanModify = void (AUnitRangerDepot::*)(bool&, bool&);
	const auto add = [](const char* name, Get get, CanModify canModify, Set modify)
	{
		sm_oAccessorTable.AddAccessor(name, static_cast<AAccessor::GetMethod>(get), nullptr,
		                              static_cast<AAccessor::CanModifyMethod>(canModify),
		                              static_cast<AAccessor::SetMethod>(modify));
	};
	const auto addUpgrade = [](const char* name, Set set)
	{ sm_oAccessorTable.AddAccessor(new AUpgradeAccessor(name, static_cast<AAccessor::SetMethod>(set))); };

	sm_oAccessorTable.Initialise(&AUnitBuilding::sm_oAccessorTable);
	addUpgrade("RangerHeavyDutyBattery", &AUnitRangerDepot::SetHeavyDutyBattery);
	addUpgrade("RangerGyroStabiliser", &AUnitRangerDepot::SetGyroStabiliser);
	addUpgrade("RangerRetire", &AUnitRangerDepot::SetRetire);
	addUpgrade("HatcheryLethalGene", &AUnitRangerDepot::SetLethalGene);
	add("Task", &AUnitRangerDepot::GetTask, nullptr, nullptr);
	add("Comment", &AUnitRangerDepot::GetComment, nullptr, nullptr);
	add("ViewVaccinesPopup", nullptr, &AUnitRangerDepot::CanViewVaccines, &AUnitRangerDepot::ViewVaccines);
}

void TSTDCALL AUnitRangerDepot::DeinitialiseStatic()
{
}

AAccessorTable* AUnitRangerDepot::GetAccessorTable()
{
	return &sm_oAccessorTable;
}

AUnitRangerDepot::AUnitRangerDepot()
{
	ARangerControllerList* rangers = AParkManager::GetParkManager()->GetRangerControllerList();
	rangers->SetUpgrade(ARangerControllerList::UPGRADE_HEALING_COMPOUND, true);
	rangers->SetUpgrade(ARangerControllerList::UPGRADE_AUTO_PILOT, true);
	rangers->SetUpgrade(ARangerControllerList::UPGRADE_LURE, true);
}

bool AUnitRangerDepot::Serialise(ASaveData& data)
{
	AUnitBuilding::Serialise(data);
	return true;
}

bool AUnitRangerDepot::Deserialise(ASaveData& data)
{
	AUnitBuilding::Deserialise(data);
	if (data.GetClassVersionMajor(m_sClass) == VERSION_WITH_FIRST_TIME)
		SkipFirstTimeFlag(data);
	return true;
}

bool AUnitRangerDepot::OnCreate()
{
	constexpr int EVENT_FIRST_RANGER_DEPOT = 0x28; // our name
	AUnitBuilding::OnCreate();
	AddEventIfFirst(*this, EVENT_FIRST_RANGER_DEPOT);
	return true;
}

void AUnitRangerDepot::OnDamagedStopWorkingStateChanged(bool isWorking)
{
	GetHelicopter().SetDepotNeedsMaintenance(!isWorking);
}

AUnitHelicopterCommon& AUnitRangerDepot::GetHelicopter()
{
	auto* controller = static_cast<AActualStaffController*>(GetComponent(AActualStaffController::m_sClass));
	return static_cast<AUnitHelicopterCommon&>(*controller->GetStaff(0));
}

void AUnitRangerDepot::SetHeavyDutyBattery(const PPropertyValue& value)
{
	AParkManager::GetParkManager()->GetRangerControllerList()->SetUpgrade(
	    ARangerControllerList::UPGRADE_HEAVY_DUTY_BATTERY, value.GetBoolean());
}

void AUnitRangerDepot::SetGyroStabiliser(const PPropertyValue& value)
{
	AParkManager::GetParkManager()->GetRangerControllerList()->SetUpgrade(
	    ARangerControllerList::UPGRADE_GYRO_STABILISER, value.GetBoolean());
}

void AUnitRangerDepot::SetRetire(const PPropertyValue& value)
{
	AParkManager::GetParkManager()->GetRangerControllerList()->SetUpgrade(ARangerControllerList::UPGRADE_RETIRE,
	                                                                      value.GetBoolean());
}

void AUnitRangerDepot::SetLethalGene(const PPropertyValue&)
{
}

void AUnitRangerDepot::GetTask(PPropertyValue& value)
{
	GetHelicopter().GetHelicopterTask(value);
}

void AUnitRangerDepot::GetComment(PPropertyValue& value)
{
	GetHelicopter().GetHelicopterComment(value);
}

void AUnitRangerDepot::CanViewVaccines(bool& canDecrease, bool& canIncrease)
{
	canDecrease = true;
	canIncrease = true;
}

void AUnitRangerDepot::ViewVaccines(const PPropertyValue&)
{
	GetRootStateController().GetCurrentGameState().TransferControl(
	    new AModalDialogState(&AUnitRangerDepotVaccineDialog::m_sClass));
}

// The safari depot

JPOG_DEFINE_CLASS_WITH_VERSION(AUnitSafariDepot, AUnitBuilding, 0x30000)

AUnitOrders* AUnitSafariDepot::ms_poOrders;

AUnitOrders* AUnitSafariDepot::GetOrders()
{
	if (!ms_poOrders)
		ms_poOrders = new AUnitOrders(*StaticGetOrders());
	return ms_poOrders;
}

bool AUnitSafariDepot::Deserialise(ASaveData& data)
{
	if (data.GetClassVersionMajor(m_sClass) == VERSION_WITH_FIRST_TIME)
		SkipFirstTimeFlag(data);
	return AUnitBuilding::Deserialise(data);
}

bool AUnitSafariDepot::OnCreate()
{
	constexpr int EVENT_FIRST_SAFARI_DEPOT = 0x29; // our name
	AUnitBuilding::OnCreate();
	AddEventIfFirst(*this, EVENT_FIRST_SAFARI_DEPOT);
	return true;
}

bool AUnitSafariDepot::HasPostCreatedGameState()
{
	AUnitComponent* component = GetComponent(AVisComponent::m_sClass);
	return component && component->HasPostCreatedGameState();
}

void AUnitSafariDepot::SwitchToPostCreatedGameState()
{
	GetComponent(AVisComponent::m_sClass)->RunPostCreatedGameState();
}

} // namespace jpog

#include "game/AUnitBuildingDialog.h"

#include "game/ACommonBuildingComponent.h"
#include "game/AConstants.h"
#include "game/ADialogFields.h"
#include "game/ALocale.h"
#include "game/AParkManager.h"
#include "game/APlayerInfo.h"
#include "game/ARootStateController.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/ParkState.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TLString;
using Toshi::TObject;

JPOG_DEFINE_NO_STATICS(AUnitBuildingDialog)
JPOG_DEFINE_CLASS_COMMON(AUnitBuildingDialog, AUnitDialog)

namespace
{

// The numbers of the texts.
constexpr int TEXT_HEADING = 0x1048;
constexpr int TEXT_NOT_DAMAGED = 0x1049;
constexpr int TEXT_DAMAGED = 0x104A; // with the cost
constexpr int TEXT_DAMAGED_NO_MONEY = 0x104B;
constexpr int TEXT_BADLY_DAMAGED = 0x104C;
constexpr int TEXT_BADLY_DAMAGED_NO_MONEY = 0x104D;

} // namespace

// It needs a unit type or the name of a dialog.
TObject* TSTDCALL AUnitBuildingDialog::CreateObject()
{
	return nullptr;
}

TObject* TSTDCALL AUnitBuildingDialog::CreateObjectInPlace(void*)
{
	return nullptr;
}

AUnitBuildingDialog::AUnitBuildingDialog(const char* name) : AUnitDialog(name, AGUISystem::DIALOG_CENTER)
{
}

AUnitBuildingDialog::AUnitBuildingDialog(AUnitFactoryUnitType* type) : AUnitDialog(type, AGUISystem::DIALOG_CENTER)
{
}

AUnitBuildingDialog::~AUnitBuildingDialog() = default;

bool AUnitBuildingDialog::Create()
{
	m_oFields.InsertTail(new ADialogLabelField("Heading"));
	return AUnitDialog::Create();
}

bool AUnitBuildingDialog::OnActivate()
{
	return AUnitDialog::OnActivate();
}

bool AUnitBuildingDialog::OnDeactivate()
{
	m_bWasPopupShown = false;
	m_bIsDamageChecked = false;
	return AUnitDialog::OnDeactivate();
}

bool AUnitBuildingDialog::OnUpdate(float deltaTime)
{
	if (!m_bIsDamageChecked)
	{
		m_bIsDamageChecked = true;
		ShowMaintenancePopup(true);
	}
	return AUnitDialog::OnUpdate(deltaTime);
}

void AUnitBuildingDialog::AttachUnit(Toshi::TManagedPtr<AUnitProxy> unit)
{
	if (unit.Get() != m_pUnit.Get())
	{
		AUnitDialog::AttachUnit(unit);
		m_bIsDamageChecked = m_bWasPopupShown;
	}
	m_bWasPopupShown = false;
}

void AUnitBuildingDialog::GetBuildingHealth(AUnitBuilding* building, int& health, int& maximum)
{
	const ACommonBuildingComponent* component = building->GetCommonBuildingComponent();
	health = component->GetHealth();
	maximum = component->GetMaxHealth();
	if (AUnitBuilding* linked = building->GetLinkedBuilding())
	{
		component = linked->GetCommonBuildingComponent();
		health += component->GetHealth();
		maximum += component->GetMaxHealth();
	}
}

void AUnitBuildingDialog::ShowMaintenancePopup(bool onlyIfDamaged)
{
	AUnit* unit = GetAttachedUnit();
	if (!unit || !unit->IsBuilding())
		return;
	int health;
	int maximum;
	GetBuildingHealth(static_cast<AUnitBuilding*>(unit), health, maximum);
	if (onlyIfDamaged && health >= maximum)
		return;

	int buildCost = 0; // the original leaves it undefined
	unit->GetTypeInfo()->GetUnitAttribute(buildCost, "BuildCost", "Traits");
	const int money = AParkManager::GetPlayerInfo()->GetPlayerMoney();
	const float fullCost =
	    static_cast<float>(buildCost) * AConstants::GetFloatConstant(AConstantTypes::BuildingRepairCostProportion);
	m_iRepairCost =
	    Toshi::TMath::RoundToInt((fullCost * static_cast<float>(maximum - health)) / static_cast<float>(maximum));

	Toshi::TLocale* locale = Toshi::TSystem::GetLocale();
	TLString message;
	bool isRepairOffered = false;
	if (health >= maximum)
	{
		message = locale->Get(TEXT_NOT_DAMAGED);
	}
	else
	{
		const bool isBad = health < maximum / 2;
		isRepairOffered = money >= m_iRepairCost;
		const int text = isRepairOffered ? (isBad ? TEXT_BADLY_DAMAGED : TEXT_DAMAGED)
		                                 : (isBad ? TEXT_BADLY_DAMAGED_NO_MONEY : TEXT_DAMAGED_NO_MONEY);
		message = ALocale::FormatTags(text, PPropertyValue(m_iRepairCost));
	}

	m_bWasPopupShown = true;
	auto* popup = new AMessagePopupState(locale->Get(TEXT_HEADING), message, true,
	                                     isRepairOffered ? AGUICommands::COMMAND_YES : AGUICommands::COMMAND_OK,
	                                     isRepairOffered ? AGUICommands::COMMAND_NO : AGUICommands::COMMAND_NONE,
	                                     AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_NONE, false, 60.0f);
	if (isRepairOffered)
		m_oPopupListener.Connect(&popup->GetResponseEmitter(), this, OnMaintenancePopupResponse, 0);
	jpog::GetRootStateController().GetCurrentGameState().TransferControl(popup);
}

bool TSTDCALL AUnitBuildingDialog::OnMaintenancePopupResponse(AUnitBuildingDialog* dialog, AMessagePopupState*,
                                                              AMessagePopupState::ResponseEvent* event)
{
	if (event->m_eCommand != AGUICommands::COMMAND_YES)
		return false;
	AParkManager::GetPlayerInfo()->HaveCost(dialog->m_iRepairCost, APlayerInfo::MONEY_UPKEEP);
	dialog->m_iRepairCost = 0;
	AUnit* unit = dialog->GetAttachedUnit();
	if (!unit || !unit->IsBuilding())
		return false;
	auto* building = static_cast<AUnitBuilding*>(unit);
	building->GetCommonBuildingComponent()->SetToFullHealth();
	if (AUnitBuilding* linked = building->GetLinkedBuilding())
		linked->GetCommonBuildingComponent()->SetToFullHealth();
	return false;
}

// What the player can order the rangers to do with a dinosaur.

#include "game/AAnimatableObject.h"
#include "game/AConstants.h"
#include "game/ADinoMoveState.h"
#include "game/ADinoSummaryDialog.h"
#include "game/AGUISystem.h"
#include "game/AModalDialogState.h"
#include "game/ANamedAnimation.h"
#include "game/AParkManager.h"
#include "game/ARangerControllerList.h"
#include "game/AResearchDialog.h"
#include "game/ARootStateController.h"
#include "game/AServiceTarget.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitInfoState.h"
#include "game/AUnitManager.h"
#include "game/AUnitOrders.h"
#include "game/AUnitVaccinationOrderPopup.h"
#include "game/ParkState.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"

using Toshi::TSystem;
using Types = AConstantTypes;

namespace
{

constexpr float MESSAGE_TIME = 60.0f; // not used: these messages stay

enum Drive : unsigned char // of ADrivesEnumeration
{
	DRIVE_SEDATED = 4,
	DRIVE_SLEEP = 8
};

enum Text : int
{
	TEXT_MOVE_HEADING = 0x1009,
	TEXT_MOVE_NOT_ASLEEP = 0x2C47,
	TEXT_RETIRE_HEADING = 0x100A,
	TEXT_RETIRE_QUESTION = 0x1439,
	TEXT_NO_VACCINES_HEADING = 0x1015,
	TEXT_NO_VACCINES = 0x1016
};

// Choosing the vaccine: the unit's own commands aren't on the buttons then.
class VaccinationState : public AUnitInfoState
{
public:
	explicit VaccinationState(const Toshi::TManagedPtr<AUnitProxy>& unit)
	    : AUnitInfoState(unit, &AUnitVaccinationOrderPopup::m_sClass)
	{
	}

protected:
	void UpdateSelection() override {}
};

ARangerControllerList& GetRangers()
{
	return *AParkManager::GetParkManager()->GetRangerControllerList();
}

ARootState& GetState()
{
	return jpog::GetRootStateController().GetCurrentGameState();
}

Toshi::TLString GetText(int text)
{
	return TSystem::GetLocale()->Get(text);
}

// With helicopters that find their own way, and what else the order needs.
bool CanRangersFly()
{
	return GetRangers().GetNumControllers() > 0 && GetRangers().HaveUpgrade(ARangerControllerList::UPGRADE_AUTO_PILOT);
}

} // namespace

AUnitOrders* AUnitDinosaur::ms_poUnitOrders = nullptr;

AUnitOrders* AUnitDinosaur::GetOrders()
{
	return StaticGetOrders();
}

AUnitOrders* AUnitDinosaur::StaticGetOrders()
{
	if (!ms_poUnitOrders)
	{
		ms_poUnitOrders = new AUnitOrders(*AUnit::StaticGetOrders());
		InsertOrders();
	}
	return ms_poUnitOrders;
}

void AUnitDinosaur::InsertOrders()
{
	using Function = AUnitOrder::Hack::Function;
	using DinoFunction = bool (AUnitDinosaur::*)();
	const auto add = [](AUnitOrder::Type type, const char* name, int label, Function isAllowed, Function execute)
	{
		AUnitOrder::Hack functions = {isAllowed, execute};
		ms_poUnitOrders->AddOrder(type, TSystem::GetCStringPool()->Get(name), GetText(label), GetText(label + 1),
		                          functions);
	};
	const auto addForDino =
	    [&add](AUnitOrder::Type type, const char* name, int label, DinoFunction isAllowed, DinoFunction execute)
	{ add(type, name, label, static_cast<Function>(isAllowed), static_cast<Function>(execute)); };

	add(AUnitOrder::TYPE_COMMAND_4, "Order_Orders", 0x2C08, &AUnit::IsOrderAllowed_Orders, &AUnit::ExecuteOrder_Orders);
	addForDino(AUnitOrder::TYPE_COMMAND_LAST, "Order_SpeciesInfo", 0x2C0C, &AUnitDinosaur::IsOrderAllowed_SpeciesInfo,
	           &AUnitDinosaur::ExecuteOrder_SpeciesInfo);
	add(AUnitOrder::TYPE_COMMAND, "Order_Info", 0x2C04, &AUnit::IsOrderAllowed_Info, &AUnit::ExecuteOrder_Info);
	add(AUnitOrder::TYPE_DIALOG_4, "Order_Orders", 0x2C08, &AUnit::IsOrderAllowed_Orders, &AUnit::ExecuteOrder_Orders);
	addForDino(AUnitOrder::TYPE_DIALOG_2, "Order_SpeciesInfo", 0x2C0C, &AUnitDinosaur::IsOrderAllowed_SpeciesInfo,
	           &AUnitDinosaur::ExecuteOrder_SpeciesInfo);
	addForDino(AUnitOrder::TYPE_ORDERS, "Order_Move", 0x2C29, &AUnitDinosaur::IsOrderAllowed_Move,
	           &AUnitDinosaur::ExecuteOrder_Move);
	addForDino(AUnitOrder::TYPE_ORDERS, "Order_Subdue", 0x2C32, &AUnitDinosaur::IsOrderAllowed_Subdue,
	           &AUnitDinosaur::ExecuteOrder_Subdue);
	addForDino(AUnitOrder::TYPE_ORDERS, "Order_Retire", 0x2C2E, &AUnitDinosaur::IsOrderAllowed_Retire,
	           &AUnitDinosaur::ExecuteOrder_Retire);
	addForDino(AUnitOrder::TYPE_ORDERS, "Order_Vaccinate", 0x2C34, &AUnitDinosaur::IsOrderAllowed_Vaccinate,
	           &AUnitDinosaur::ExecuteOrder_Vaccinate);
	addForDino(AUnitOrder::TYPE_ORDERS, "Order_Heal", 0x2C36, &AUnitDinosaur::IsOrderAllowed_Heal,
	           &AUnitDinosaur::ExecuteOrder_Heal);
	addForDino(AUnitOrder::TYPE_ORDERS, "Order_LethalGene", 0x2C38, &AUnitDinosaur::IsOrderAllowed_LethalGene,
	           &AUnitDinosaur::ExecuteOrder_LethalGene);
}

// Another place

bool AUnitDinosaur::IsOrderAllowed_Move()
{
	return GetRangers().GetNumControllers() != 0;
}

bool AUnitDinosaur::ExecuteOrder_Move()
{
	const ANamedAnimation sleep("sleep_lp");
	const unsigned char drive = GetCurrentDrive();
	const bool isAsleep =
	    (drive == DRIVE_SLEEP || drive == DRIVE_SEDATED) && GetAnimatableObject()->IsAnimPlaying(sleep);
	if (IsUnitDead() || isAsleep || IsComatose())
	{
		GetState().TransferControl(new ADinoMoveState(this));
		return true;
	}
	GetState().TransferControl(new AMessagePopupState(
	    GetText(TEXT_MOVE_HEADING), GetText(TEXT_MOVE_NOT_ASLEEP), true, AGUICommands::COMMAND_OK,
	    AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_NONE, false, MESSAGE_TIME));
	return true;
}

// Shots from the helicopter

bool AUnitDinosaur::IsOrderAllowed_Subdue()
{
	return !IsUnitDead() && CanRangersFly();
}

bool AUnitDinosaur::ExecuteOrder_Subdue()
{
	GetRangers().AddServiceTargetWithDialog(new AServiceTarget(
	    this, AServiceTarget::TARGET_SUBDUE, AConstants::GetIntConstant(Types::RangerUserSubduePriority), 0));
	return true;
}

bool AUnitDinosaur::IsOrderAllowed_Heal()
{
	return !IsUnitDead() && CanRangersFly() && GetRangers().HaveUpgrade(ARangerControllerList::UPGRADE_HEAL);
}

bool AUnitDinosaur::ExecuteOrder_Heal()
{
	GetRangers().AddServiceTargetWithDialog(new AServiceTarget(
	    this, AServiceTarget::TARGET_HEAL, AConstants::GetIntConstant(Types::RangerUserHealPriority), 0));
	return true;
}

bool AUnitDinosaur::IsOrderAllowed_Retire()
{
	return !IsUnitDead() && CanRangersFly() && GetRangers().HaveUpgrade(ARangerControllerList::UPGRADE_RETIRE);
}

bool AUnitDinosaur::ExecuteOrder_Retire()
{
	if (GetRangers().IsBadWeather())
	{
		Toshi::TEmitter<AMessagePopupState, AMessagePopupState::ResponseEvent>* emitter;
		GetRangers().ShowBadWeatherDialog(&emitter);
		m_oBadWeatherRetireListener.Connect(emitter, this, OnBadWeatherMsgBoxHandler_Retire, 0);
	}
	else
	{
		ShowRetireDialog();
	}
	return true;
}

bool AUnitDinosaur::OnBadWeatherMsgBoxHandler_Retire(AUnitDinosaur* dinosaur, AMessagePopupState* popup,
                                                     AMessagePopupState::ResponseEvent*)
{
	popup->RemoveSelf();
	dinosaur->ShowRetireDialog();
	return false;
}

void AUnitDinosaur::ShowRetireDialog()
{
	auto* question = new AMessagePopupState(
	    GetText(TEXT_RETIRE_HEADING), GetText(TEXT_RETIRE_QUESTION), false, AGUICommands::COMMAND_YES,
	    AGUICommands::COMMAND_NO, AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_NONE, false, MESSAGE_TIME);
	m_oRetireListener.Connect(&question->GetResponseEmitter(), this, OnRetireConfirmMsgBoxHandler, 0);
	GetState().TransferControl(question);
}

bool AUnitDinosaur::OnRetireConfirmMsgBoxHandler(AUnitDinosaur* dinosaur, AMessagePopupState*,
                                                 AMessagePopupState::ResponseEvent* event)
{
	const AGUICommands::eSimJPCommandEnum command = event->m_eCommand; // the event goes with the message
	if (command == AGUICommands::COMMAND_YES)
	{
		GetState().RemoveSelf();
		GetRangers().AddServiceTarget(new AServiceTarget(
		    dinosaur, AServiceTarget::TARGET_RETIRE, AConstants::GetIntConstant(Types::RangerUserRetirePriority), 0));
	}
	else if (command == AGUICommands::COMMAND_NO)
	{
		GetState().RemoveSelf();
	}
	return true;
}

// Vaccines

bool AUnitDinosaur::IsOrderAllowed_Vaccinate()
{
	return !IsUnitDead() && CanRangersFly();
}

bool AUnitDinosaur::ExecuteOrder_Vaccinate()
{
	if (AUnitManager::GetUnitManager()->GetDiseaseManager()->NumVaccinesFound() == 0)
	{
		auto* message = new AMessagePopupState(
		    GetText(TEXT_NO_VACCINES_HEADING), GetText(TEXT_NO_VACCINES), AGUICommands::COMMAND_GOTO_RESEARCH, false,
		    AGUICommands::COMMAND_GOTO_RESEARCH, AGUICommands::COMMAND_CANCEL, AGUICommands::COMMAND_NONE,
		    AGUICommands::COMMAND_NONE, false, MESSAGE_TIME);
		m_oVaccinationListener.Connect(&message->GetResponseEmitter(), this, OnVaccinationMsgBoxHandler, 0);
		GetState().TransferControl(message);
	}
	else if (GetRangers().IsBadWeather())
	{
		Toshi::TEmitter<AMessagePopupState, AMessagePopupState::ResponseEvent>* emitter;
		GetRangers().ShowBadWeatherDialog(&emitter);
		m_oBadWeatherVaccinateListener.Connect(emitter, this, OnBadWeatherMsgBoxHandler_Vaccinate, 0);
	}
	else
	{
		ShowVaccinationDialog();
	}
	return true;
}

bool AUnitDinosaur::OnBadWeatherMsgBoxHandler_Vaccinate(AUnitDinosaur* dinosaur, AMessagePopupState* popup,
                                                        AMessagePopupState::ResponseEvent*)
{
	popup->RemoveSelf();
	dinosaur->ShowVaccinationDialog();
	return false;
}

void AUnitDinosaur::ShowVaccinationDialog()
{
	GetState().TransferControl(new VaccinationState(m_pProxy));
}

bool AUnitDinosaur::OnVaccinationMsgBoxHandler(AUnitDinosaur*, AMessagePopupState*,
                                               AMessagePopupState::ResponseEvent* event)
{
	const AGUICommands::eSimJPCommandEnum command = event->m_eCommand; // the event goes with the message
	if (command == AGUICommands::COMMAND_GOTO_RESEARCH)
	{
		GetState().RemoveSelf();
		GetState().TransferControl(new AModalDialogState(&AResearchDialog::m_sClass));
		AGameDialog* dialog = AGUISystem::GetGUISystem()->GetCachedGameDialog(&AResearchDialog::m_sClass);
		static_cast<AResearchDialog*>(dialog)->GotoCategory(AResearchManager::CATEGORY_VACCINES);
	}
	else if (command == AGUICommands::COMMAND_CANCEL)
	{
		GetState().RemoveSelf();
	}
	return true;
}

// The others; the rangers can't do some of them

bool AUnitDinosaur::IsOrderAllowed_LethalGene()
{
	return !IsUnitDead() && GetRangers().GetNumControllers() != 0 && HasDinoFlag(DINO_LETHAL_GENE_AVAILABLE) &&
	       !HasDinoFlag(DINO_LETHAL_GENE_USED);
}

bool AUnitDinosaur::ExecuteOrder_LethalGene()
{
	SetDinoFlag(DINO_LETHAL_GENE_USED, true);
	return true;
}

bool AUnitDinosaur::IsOrderAllowed_SpeciesInfo()
{
	return true;
}

bool AUnitDinosaur::ExecuteOrder_SpeciesInfo()
{
	GetState().TransferControl(new AModalDialogState(&ADinoSummaryDialog::m_sClass));
	AGameDialog* dialog = AGUISystem::GetGUISystem()->GetCachedGameDialog(&ADinoSummaryDialog::m_sClass);
	static_cast<ADinoSummaryDialog*>(dialog)->SelectSpecies(GetDinoInfo());
	return true;
}

bool AUnitDinosaur::IsOrderAllowed_Analyse()
{
	return !IsUnitDead() && CanRangersFly();
}

bool AUnitDinosaur::ExecuteOrder_Analyse()
{
	return true;
}

bool AUnitDinosaur::IsOrderAllowed_Serum()
{
	return !IsUnitDead() && GetRangers().GetNumControllers() > 0;
}

bool AUnitDinosaur::ExecuteOrder_Serum()
{
	return true;
}

bool AUnitDinosaur::IsOrderAllowed_Monitor()
{
	return false;
}

bool AUnitDinosaur::ExecuteOrder_Monitor()
{
	return true;
}

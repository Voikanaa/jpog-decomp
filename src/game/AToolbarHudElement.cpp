#include "game/AToolbarHudElement.h"

#include "game/AGUIMenu.h"
#include "game/AGUISystem.h"
#include "game/AGameMenuState.h"
#include "game/ARootState.h"
#include "game/ARootStateController.h"
#include "game/AStartMenuState.h"
#include "game/AUnit.h"
#include "game/AUnitOrders.h"
#include "game/AUnitProxy.h"
#include "pguicore/PGUIButton.h"
#include "pguicore/PGUIMenuBar.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/gui/TGUIStyle.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"

#include <new>

using namespace Toshi;

namespace
{

constexpr unsigned int COMPONENT_BACK = 0x4000;
constexpr unsigned int COMPONENT_MENU = 0x8000;

ARootStateController& GetStateController()
{
	return *ARootStateController::GetRootStateController();
}

} // namespace

TClass AToolbarHudElement::m_sClass("AToolbarHudElement", &AWidgetHudElement::m_sClass, CreateObject,
                                    CreateObjectInPlace, InitialiseStatic, DeinitialiseStatic, 0x10000);

AToolbarHudElement::AToolbarHudElement() = default;

AToolbarHudElement::~AToolbarHudElement() = default;

TClass& AToolbarHudElement::GetClass() const
{
	return m_sClass;
}

bool AToolbarHudElement::Init()
{
	const bool isReady = AWidgetHudElement::Init();
	AGUISystem* system = AGUISystem::GetGUISystem();
	SetWidget(system->GetHUDDialog(AGUISystem::HUD_BACK), false);
	EnableInput(true);
	m_pBack = GetWidget()->FindNamedChild("Back");
	m_pMenuBar = static_cast<PGUIMenuBar*>(GetWidget()->FindNamedChild("MenuPanel"));
	m_pTooltip = GetWidget()->FindNamedChild("MenuTooltip");
	m_oBackListener.Connect(static_cast<PGUIButton*>(m_pBack)->GetActionEmitter(), this, OnBackEvent, 0);

	TCStringPool* pool = TSystem::GetCStringPool();
	m_sToolbar = pool->Get("ParkManager_Toolbar");
	m_sBuildMenu = pool->Get("ParkManager_Build");
	m_sManagerMenu = pool->Get("ParkManager_Manager");
	m_sDinosaursMenu = pool->Get("ParkManager_Dinosaurs");
	m_sActionsMenu = pool->Get("ParkManager_Actions");
	m_sBuild = pool->Get("Build");
	m_sManager = pool->Get("Manager");
	m_sDinosaurs = pool->Get("Dinosaurs");
	m_sActions = pool->Get("Actions");
	m_sStartMenu = pool->Get("StartMenu");

	m_pMenu = system->GetMenu();
	m_pMenuBar->DeleteAllWidgets();
	m_pMenuBar->SetMenuTree(m_pMenu); // the original writes the member inline
	m_pTooltip->SetParameter(0, TLString());
	SetSelectedUnit(nullptr);
	SetVisible(true);
	m_oMenuListener.Connect(m_pMenu->GetCloseEmitter(), this, OnActionEvent, 0);
	m_oRolloverListener.Connect(system->GetScreen()->GetRolloverEmitter(), this, OnRolloverEvent, 0);
	return isReady;
}

void AToolbarHudElement::SetHudVisibility(AGUIGameHUD::HUDComponents components)
{
	m_bHasBack = (components & COMPONENT_BACK) != 0;
	m_bHasMenu = (components & COMPONENT_MENU) != 0;
	SetEnabled(m_bHasBack || m_bHasMenu);
	m_pMenuBar->SetState(TGUIWidget::STATE_VISIBLE, m_bHasMenu);
}

PGUIMenuBar* AToolbarHudElement::GetMenuBar()
{
	return m_pMenuBar;
}

TListener<AToolbarHudElement, AUnitSelection, AUnitSelection::UnitSelectionEvent>& AToolbarHudElement::
    GetUnitSelectionListener()
{
	return m_oSelectionListener;
}

// The button is there if the state's first command goes back.
void AToolbarHudElement::Imp_Update(float)
{
	const AGUICommands::eSimJPCommandEnum command =
	    jpog::HudView{GetStateController().GetCurrentHUDState()}.GetCommand(AGUIGameHUD::CONTEXT_BUTTON_1);
	const bool goesBack = command == AGUICommands::COMMAND_CANCEL || command == AGUICommands::COMMAND_BACK ||
	                      command == AGUICommands::COMMAND_CLOSE;
	m_pBack->SetState(TGUIWidget::STATE_VISIBLE, m_bHasBack && goesBack);
}

void AToolbarHudElement::Imp_UpdateAesthetics(float)
{
}

void AToolbarHudElement::SetSelectedUnit(TManagedPtr<AUnitProxy> unit)
{
	m_pUnit = unit;
	PGUIMenuTreeItem* root = m_pMenu->GetRootItem();
	if (m_pUnitMenu != nullptr)
	{
		root->RemoveItem(m_pUnitMenu);
		m_pUnitMenu = nullptr;
	}
	if (AUnit* selected = m_pUnit ? m_pUnit->GetUnit() : nullptr)
	{
		m_pUnitMenu = selected->GetOrders()->GetCommandMenu();
		root->PGUIMenuTreeItem::AddItem(m_pUnitMenu);
		m_pMenuBar->SetRootItem(m_pUnitMenu);
		UpdateMenu();
		return;
	}
	m_pUnit = nullptr;
	m_pMenuBar->SetRootItem(m_pMenu->FindItemByCommand(m_sToolbar, true));
}

void AToolbarHudElement::DoMenuCommand(AGUIMenuItem* item)
{
	ARootState& state = GetStateController().GetCurrentGameState();
	const TPCString command = item->GetCommand();
	AUnit* unit = m_pUnitMenu != nullptr ? m_pUnit->GetUnit() : nullptr;
	// Quirk `toolbar-drinkable`: the original asks the unit for the flag of drinkable water.
	if (unit != nullptr && !unit->IsDrinkableWater())
	{
		// The original doesn't expect that there is no such order.
		const AUnitOrder* order = unit->GetOrders()->FindOrder(command, nullptr);
		if (order != nullptr && order->is_allowed(unit))
			order->execute(unit);
	}
	if (command == m_sStartMenu)
		state.TransferControl(new AStartMenuState());
	else if (command == m_sBuild)
		state.TransferControl(new AGameMenuState(m_sBuildMenu));
	else if (command == m_sManager)
		state.TransferControl(new AGameMenuState(m_sManagerMenu));
	else if (command == m_sDinosaurs)
		state.TransferControl(new AGameMenuState(m_sDinosaursMenu));
	else if (command == m_sActions)
		state.TransferControl(new AGameMenuState(m_sActionsMenu));
}

void AToolbarHudElement::UpdateMenu()
{
	if (!m_pUnit || m_pUnit->GetUnit() == nullptr || m_pUnitMenu == nullptr)
		return;
	m_pUnitMenu->RecurseTree(nullptr, nullptr, update_menu_item, this);
	m_pMenuBar->UpdateMenu();
}

bool TSTDCALL AToolbarHudElement::update_menu_item(PGUIMenuTreeItem* item, void* toolbar)
{
	const TManagedPtr<AUnitProxy>& proxy = static_cast<AToolbarHudElement*>(toolbar)->m_pUnit;
	AUnit* unit = proxy ? proxy->GetUnit() : nullptr;
	const AUnitOrder* order = unit->GetOrders()->FindOrder(static_cast<AGUIMenuItem*>(item)->GetCommand(), nullptr);
	if (order != nullptr)
		item->SetState(TGUIWidget::STATE_ENABLED, order->is_allowed(unit));
	return true;
}

bool TSTDCALL AToolbarHudElement::OnBackEvent(AToolbarHudElement*, PGUIButton* button, TGUIActionEvent*)
{
	ARootState& state = GetStateController().GetCurrentGameState();
	state.ProcessCommand(jpog::HudView{state.GetHUDState()}.GetCommand(AGUIGameHUD::CONTEXT_BUTTON_1), button);
	return true;
}

bool TSTDCALL AToolbarHudElement::OnActionEvent(AToolbarHudElement* toolbar, PGUIMenuTree* menu, TGUIActionEvent* event)
{
	if (!toolbar->m_bHasMenu)
		return true;
	if (event->m_iAction == 0)
	{
		PGUIMenuTreeItem* item = menu->GetSelectedItem();
		if (menu->IsInvoked())
			menu->CancelMenu();
		toolbar->DoMenuCommand(static_cast<AGUIMenuItem*>(item));
	}
	else if (event->m_iAction == 1 && menu->IsInvoked())
		menu->CancelMenu();
	return true;
}

// The tooltip shows what the button under the pointer shows.
bool TSTDCALL AToolbarHudElement::OnRolloverEvent(AToolbarHudElement* toolbar, TGUIScreen*, TGUIRolloverEvent* event)
{
	TGUIWidget* tooltip = toolbar->m_pTooltip;
	const int count = tooltip->GetStyle()->GetParameterCount();
	if (event->m_pTo == nullptr || event->m_pTo->GetParentWidget() != toolbar->m_pMenuBar)
	{
		for (int i = 0; i < count; ++i)
			tooltip->SetParameter(i, PPropertyValue());
		return true;
	}
	for (int i = 0; i < count; ++i)
		tooltip->SetParameter(i, event->m_pTo->GetParameter(i));
	tooltip->Pack();
	return true;
}

bool TSTDCALL AToolbarHudElement::OnUnitSelection(AToolbarHudElement* toolbar, AUnitSelection*,
                                                  AUnitSelection::UnitSelectionEvent* event)
{
	toolbar->SetSelectedUnit(event->GetUnit());
	return true;
}

TObject* TSTDCALL AToolbarHudElement::CreateObject()
{
	return new AToolbarHudElement();
}

TObject* TSTDCALL AToolbarHudElement::CreateObjectInPlace(void* memory)
{
	return memory == nullptr ? nullptr : new (memory) AToolbarHudElement();
}

void TSTDCALL AToolbarHudElement::InitialiseStatic()
{
}

void TSTDCALL AToolbarHudElement::DeinitialiseStatic()
{
}

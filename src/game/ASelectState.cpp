#include "game/ASelectState.h"

#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/AGUISystem.h"
#include "game/AParkManager.h"
#include "game/ATacMapState.h"
#include "game/AUnit.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitOrdersState.h"
#include "game/AUnitSelection.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_NO_STATICS(ASelectState)
JPOG_DEFINE_CLASS_COMMON(ASelectState, AFollowState)

namespace
{

constexpr auto HUD_COMPONENTS = static_cast<AGUIGameHUD::HUDComponents>(0x59F4B);

} // namespace

const float ASelectState::sm_cfUpdateTime = 0.1f;

// It needs a unit.
TObject* TSTDCALL ASelectState::CreateObject()
{
	return nullptr;
}

TObject* TSTDCALL ASelectState::CreateObjectInPlace(void*)
{
	return nullptr;
}

ASelectState::ASelectState(Toshi::TManagedPtr<AUnitProxy> unit) : AFollowState(unit)
{
	unit->GetUnit()->GetTypeInfo()->SetSelectedFlag();
}

ASelectState::~ASelectState() = default;

bool ASelectState::ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget)
{
	AUnit* unit = m_pUnit ? m_pUnit->GetUnit() : nullptr;
	if (!unit)
		return false;
	AGUISystem* gui = AGUISystem::GetGUISystem();
	m_bHUDVisible = true;
	switch (command)
	{
	case AGUICommands::COMMAND_CANCEL:
	case AGUICommands::COMMAND_BACK:
	case AGUICommands::COMMAND_CLOSE:
		m_bHUDVisible = gui->IsHUDVisible();
		break;
	case AGUICommands::COMMAND_NEXT_SELECTION:
	case AGUICommands::COMMAND_PREV_SELECTION:
	{
		AUnitSelection* selection = AParkManager::GetUnitSelection();
		selection->SetSelectedUnit(unit);
		if (command == AGUICommands::COMMAND_NEXT_SELECTION)
			selection->SelectNextUnitSameType();
		else
			selection->SelectPrevUnitSameType();
		m_pUnit = jpog::GetUnitProxy(*selection->GetSelectedUnit());
		UpdateSelection();
		return true;
	}
	case AGUICommands::COMMAND_MENU:
	{
		Toshi::TGUIScreen* screen = gui->GetScreen();
		if (screen->GetWidgetUnderPointer() != screen || unit->GetOrders()->IsEmpty())
			break;
		TransferControl(new AUnitOrdersState(m_pUnit, AUnitOrder::TYPE_COMMAND));
		return true;
	}
	case AGUICommands::COMMAND_CONTEXT2:
		return ExecuteContextButtonOrder(AGUIGameHUD::CONTEXT_BUTTON_2);
	case AGUICommands::COMMAND_CONTEXT3:
		return ExecuteContextButtonOrder(AGUIGameHUD::CONTEXT_BUTTON_3);
	case AGUICommands::COMMAND_CONTEXT4:
		return ExecuteContextButtonOrder(AGUIGameHUD::CONTEXT_BUTTON_4);
	case AGUICommands::COMMAND_TOGGLE_HUD:
		gui->SetHUDVisible(!gui->IsHUDVisible());
		gui->UpdateHUDComponents();
		return true;
	case AGUICommands::COMMAND_TAC_MAP_ACTIVATE:
		m_pUnit = nullptr;
		TransferControl(new ATacMapState);
		return true;
	default:
		break;
	}
	return AGameState::ProcessCommand(command, widget);
}

bool ASelectState::ExecuteContextButtonOrder(AGUIGameHUD::ContextButton button)
{
	const AUnitOrder* order = GetContextButtonOrder(button);
	AUnit* unit = m_pUnit->GetUnit();
	return order && order->is_allowed(unit) && order->execute(unit);
}

bool ASelectState::OnUpdate(float deltaTime)
{
	const float time = -deltaTime + m_fUpdateTime;
	if (time < 0.0f)
	{
		m_fUpdateTime = sm_cfUpdateTime;
		UpdateSelection();
	}
	else
	{
		m_fUpdateTime = time;
	}
	return AFollowState::OnUpdate(deltaTime);
}

void ASelectState::OnInsertion()
{
	AFollowState::OnInsertion();
	GetHUDState().SetHUD(HUD_COMPONENTS);
	UpdateSelection();
	ACameraManager::GetCameraManager()->GetActiveCamera()->SetProjectionCentre(0.5f, 0.5f, true);
}

void ASelectState::OnRemoval()
{
	AFollowState::OnRemoval();
}

void ASelectState::OnActivate()
{
	AFollowState::OnActivate();
	AParkManager::GetUnitSelection()->SetSelectionColour(AUnitSelection::COLOUR_YELLOW);
	UpdateSelection();
}

void ASelectState::OnDeactivate()
{
	AGUISystem::GetGUISystem()->SetHUDVisible(m_bHUDVisible);
	AFollowState::OnDeactivate();
}

void ASelectState::UpdateSelection()
{
	AUnit* unit = m_pUnit ? m_pUnit->GetUnit() : nullptr;
	if (!unit)
		return;
	GetHUDState().SetContextCommands(AGUICommands::COMMAND_BACK, AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_NONE,
	                                 AGUICommands::COMMAND_NONE);
	ClearContextButtonOrders();
	SetContextButtonOrder(AGUIGameHUD::CONTEXT_BUTTON_3, unit, AUnitOrder::TYPE_COMMAND);
	SetContextButtonOrder(AGUIGameHUD::CONTEXT_BUTTON_4, unit, AUnitOrder::TYPE_COMMAND_4);
	SetContextButtonOrder(AGUIGameHUD::CONTEXT_BUTTON_2, unit, AUnitOrder::TYPE_COMMAND_LAST);
}

void ASelectState::SetContextButtonOrder(AGUIGameHUD::ContextButton button, AUnit* unit, AUnitOrder::Type type)
{
	const AUnitOrder* order = nullptr;
	if (unit)
	{
		const AUnitOrders* orders = unit->GetOrders();
		do
			order = orders->FindOrder(type, order);
		while (order && !order->is_allowed(unit));
	}
	if (order)
		GetHUDState().SetContextCommand(button, order->GetLabel());
	m_apOrders[button] = order;
}

void ASelectState::ClearContextButtonOrders()
{
	for (const AUnitOrder*& order : m_apOrders)
		order = nullptr;
}

void ASelectState::ClearContextButtonOrder(AGUIGameHUD::ContextButton button)
{
	m_apOrders[button] = nullptr;
}

const AUnitOrder* ASelectState::GetContextButtonOrder(AGUIGameHUD::ContextButton button) const
{
	return m_apOrders[button];
}

void ASelectState::TargetNextNearestUnit()
{
}

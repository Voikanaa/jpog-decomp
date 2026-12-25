#include "game/AUnitOrdersState.h"

#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/AGUIMenu.h"
#include "game/AUnit.h"
#include "game/AUnitProxy.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_ABSTRACT_CLASS(AUnitOrdersState, AMenuState)

namespace
{

constexpr auto HUD_ORDERS = static_cast<AGUIGameHUD::HUDComponents>(0x414A);
constexpr float UPDATE_INTERVAL = 0.5f;

float s_fTime = 0.0f; // since the last update of the menu

} // namespace

AUnitOrdersState::AUnitOrdersState(Toshi::TManagedPtr<AUnitProxy> unit, AUnitOrder::Type type)
    : AMenuState(nullptr, nullptr), m_pUnit(unit)
{
	if ((type & AUnitOrder::TYPE_ORDERS) != 0)
		m_pItem = m_pUnit->GetUnit()->GetOrders()->GetOrderMenu();
	else if ((type & AUnitOrder::TYPE_COMMAND) != 0)
		m_pItem = m_pUnit->GetUnit()->GetOrders()->GetCommandMenu();
	m_pMenu = AGUISystem::GetGUISystem()->GetMenu();
	m_pMenu->GetRootItem()->AddItem(m_pItem);
}

AUnitOrdersState::~AUnitOrdersState()
{
	m_pMenu->GetRootItem()->RemoveItem(m_pItem);
}

bool AUnitOrdersState::OnUpdate(float deltaTime)
{
	if (m_pUnit->GetUnit() == nullptr || m_pUnit->GetUnit()->IsUnitDead())
	{
		RemoveSelf();
		return false;
	}
	s_fTime += deltaTime;
	if (!(s_fTime < UPDATE_INTERVAL))
	{
		UpdateMenu();
		AGUISystem::GetGUISystem()->GetMenu()->PGUIMenuTree::UpdateMenu(nullptr);
		s_fTime = 0.0f;
	}
	return ARootState::OnUpdate(deltaTime);
}

void AUnitOrdersState::OnInsertion()
{
	AMenuState::OnInsertion();
	GetHUDState().SetHUD(HUD_ORDERS);
	GetHUDState().SetContextCommands(AGUICommands::COMMAND_CANCEL, AGUICommands::COMMAND_NONE,
	                                 AGUICommands::COMMAND_SELECT, AGUICommands::COMMAND_NONE);
}

void AUnitOrdersState::OnRemoval()
{
	AMenuState::OnRemoval();
}

// The unit is to the left of the menu.
void AUnitOrdersState::OnActivate()
{
	if (m_pUnit->GetUnit() == nullptr)
	{
		RemoveSelf();
		return;
	}
	UpdateMenu();
	AMenuState::OnActivate();
	ACameraManager::GetCameraManager()->GetActiveCamera()->SetProjectionCentre(0.25f, 0.5f, true);
}

void AUnitOrdersState::OnDeactivate()
{
	ACameraManager::GetCameraManager()->GetActiveCamera()->SetProjectionCentre(0.5f, 0.5f, true);
	AMenuState::OnDeactivate();
}

void AUnitOrdersState::FlushUnitProxy()
{
	m_pUnit = nullptr;
}

bool AUnitOrdersState::DoMenuPreCommand(AGUIMenuItem*)
{
	return true;
}

void AUnitOrdersState::DoMenuCommand(AGUIMenuItem* item)
{
	// Removing the state deletes it.
	const Toshi::TManagedPtr<AUnitProxy> proxy = m_pUnit;
	AUnit* unit = proxy->GetUnit();
	if (unit == nullptr)
		return;
	const AUnitOrder* order = unit->GetOrders()->FindOrder(item->GetCommand(), nullptr);
	RemoveSelf();
	if (order->is_allowed(unit))
		order->execute(unit);
}

void AUnitOrdersState::DoMenuChange(AGUIMenuItem*)
{
}

AMenuState::MenuPosition AUnitOrdersState::GetMenuPosition()
{
	return POSITION_TOP_RIGHT;
}

bool TSTDCALL AUnitOrdersState::update_menu_item(PGUIMenuTreeItem* item, void* state)
{
	AUnit* unit = static_cast<AUnitOrdersState*>(state)->m_pUnit->GetUnit();
	const AUnitOrder* order = unit->GetOrders()->FindOrder(static_cast<AGUIMenuItem*>(item)->GetCommand(), nullptr);
	if (order != nullptr)
		item->SetState(Toshi::TGUIWidget::STATE_ENABLED, order->is_allowed(unit));
	return true;
}

void AUnitOrdersState::UpdateMenu()
{
	m_pItem->RecurseTree(nullptr, nullptr, update_menu_item, this);
}

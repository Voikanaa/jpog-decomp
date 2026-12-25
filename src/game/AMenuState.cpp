#include "game/AMenuState.h"

#include "game/AGUIMenu.h"
#include "pguicore/PGUIMenuDialog.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TGUIWidget;
using Toshi::TObject;

JPOG_DEFINE_ABSTRACT_CLASS(AMenuState, ARootState)

namespace
{

constexpr auto HUD_MENU = static_cast<AGUIGameHUD::HUDComponents>(0x4A);
constexpr int SOUND_OPEN = 6;
constexpr unsigned int STATE_SELECTABLE = TGUIWidget::STATE_ENABLED | TGUIWidget::STATE_VISIBLE;
constexpr int PANEL_GAP = 10;

} // namespace

AMenuState::AMenuState(AGUISystem::Menu menu)
    : m_pMenu(AGUISystem::GetGUISystem()->GetMenu()), m_pItem(AGUISystem::GetGUISystem()->FindMenu(menu))
{
}

AMenuState::AMenuState(AGUIMenu* menu, AGUIMenuItem* item) : m_pMenu(menu), m_pItem(item)
{
}

AMenuState::AMenuState(const Toshi::TPCString& menu)
    : m_pMenu(AGUISystem::GetGUISystem()->GetMenu()),
      m_pItem(static_cast<AGUIMenuItem*>(m_pMenu->GetRootItem())->FindChildItem(menu, true))
{
}

AMenuState::~AMenuState() = default;

// The menu itself notices these commands (OnActionEvent).
bool AMenuState::ProcessCommand(AGUICommands::eSimJPCommandEnum command, TGUIWidget* widget)
{
	if (command == AGUICommands::COMMAND_CANCEL || command == AGUICommands::COMMAND_BACK ||
	    command == AGUICommands::COMMAND_CLOSE)
		return false;
	return ARootState::ProcessCommand(command, widget);
}

void AMenuState::OnInsertion()
{
	ARootState::OnInsertion();
	GetHUDState().SetHUD(HUD_MENU);
	GetHUDState().SetContextCommands(AGUICommands::COMMAND_BACK, AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_NONE,
	                                 AGUICommands::COMMAND_NONE);
	PlayTransitionSound(SOUND_OPEN);
}

void AMenuState::OnRemoval()
{
	ARootState::OnRemoval();
}

void AMenuState::OnActivate()
{
	ARootState::OnActivate();
	AGUISystem* system = AGUISystem::GetGUISystem();
	const Toshi::TGUIScreen* screen = system->GetScreen();
	AGUIMenu* menu = system->GetMenu();
	int x = AGUISystem::DIALOG_MARGIN_LEFT;
	int y = AGUISystem::DIALOG_MARGIN_TOP;
	switch (GetMenuPosition())
	{
	case POSITION_TOP_RIGHT:
		x = screen->GetWidth() - AGUISystem::DIALOG_MARGIN_RIGHT;
		break;
	case POSITION_BOTTOM_LEFT:
		y = screen->GetHeight() - AGUISystem::DIALOG_MARGIN_BOTTOM;
		break;
	case POSITION_POINTER:
		screen->GetPointerPosition(x, y);
		break;
	default:
		break;
	}
	m_oPreSelectListener.Connect(menu->GetPreSelectionEmitter(), this, OnPreSelectEvent, 0);
	m_oActionListener.Connect(menu->GetCloseEmitter(), this, OnActionEvent, 0);
	m_oItemChangeListener.Connect(menu->GetItemChangeEmitter(), this, OnItemChangeEvent, 0);
	// The item from before another state was on top; the menu starts with none.
	AGUIMenuItem* previous = m_pSelectedItem;
	m_bIsOpen = system->ActivateMenu(m_pItem, x, y);
	if (!m_bIsOpen)
		return;
	if (previous != nullptr && (previous->GetState() & STATE_SELECTABLE) == STATE_SELECTABLE)
		menu->SetSelectedItem(previous);
	UpdateContextButtons();
}

void AMenuState::OnDeactivate()
{
	if (m_bIsOpen)
		m_pSelectedItem = AGUISystem::GetGUISystem()->DeactivateMenu();
	m_oPreSelectListener.Disconnect();
	m_oActionListener.Disconnect();
	m_oItemChangeListener.Disconnect();
	m_bIsOpen = false;
	ARootState::OnDeactivate();
}

bool AMenuState::ParentAllowed(ARootState&)
{
	return true;
}

bool TSTDCALL AMenuState::OnItemChangeEvent(AMenuState* state, PGUIMenuTree*, Toshi::PGUIItemChangeEvent* event)
{
	auto* item = static_cast<AGUIMenuItem*>(event->m_pItem);
	state->GetHUDState().SetHintMessage(item != nullptr ? item->GetHint() : Toshi::TLString(), 0.0f);
	state->m_pSelectedItem = item;
	state->DoMenuChange(item);
	state->UpdateContextButtons();
	return true;
}

bool TSTDCALL AMenuState::OnPreSelectEvent(AMenuState* state, PGUIMenuTree*, PGUIMenuTree::PreSelectionEvent* event)
{
	if (state->m_bIsOpen)
		event->m_bAccepted = state->DoMenuPreCommand(static_cast<AGUIMenuItem*>(event->m_pItem));
	return false;
}

bool TSTDCALL AMenuState::OnActionEvent(AMenuState* state, PGUIMenuTree* menu, Toshi::TGUIActionEvent* event)
{
	if (!state->m_bIsOpen)
		return true;
	if (event->m_iAction == 0)
		state->DoMenuCommand(static_cast<AGUIMenuItem*>(menu->GetSelectedItem()));
	else if (event->m_iAction == 1)
		state->RemoveSelf();
	return true;
}

bool AMenuState::DoMenuPreCommand(AGUIMenuItem*)
{
	return true;
}

// The third button opens the menu below the selected item, or uses the item.
void AMenuState::UpdateContextButtons()
{
	AGUICommands::eSimJPCommandEnum command = AGUICommands::COMMAND_NONE;
	if (m_pSelectedItem != nullptr && (m_pSelectedItem->GetState() & TGUIWidget::STATE_ENABLED) != 0)
		command = m_pSelectedItem->GetChildren().IsEmpty() ? AGUICommands::COMMAND_OK : AGUICommands::COMMAND_SELECT;
	GetHUDState().SetContextCommand(AGUIGameHUD::CONTEXT_BUTTON_3, command);
}

void AMenuState::PositionInfoPanel(TGUIWidget* panel)
{
	AGUISystem* system = AGUISystem::GetGUISystem();
	const Toshi::TGUIScreen* screen = system->GetScreen();
	const int x = screen->GetWidth() / 2 + PANEL_GAP;
	panel->SetPosition(x, AGUISystem::SCREEN_MARGIN_TOP);
	panel->SetFixedSize(screen->GetWidth() - (AGUISystem::SCREEN_MARGIN_RIGHT + x),
	                    screen->GetHeight() - AGUISystem::SCREEN_MARGIN_TOP -
	                        system->GetMenu()->GetScreenMarginBottom());
}

void AMenuState::SetMenu(AGUIMenu* menu, AGUIMenuItem* item)
{
	m_pMenu = menu;
	m_pItem = item;
}

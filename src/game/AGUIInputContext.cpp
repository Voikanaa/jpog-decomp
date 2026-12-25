#include "game/AGUIInputContext.h"

#include "game/AGUIGameHUD.h"
#include "game/AGUIMenu.h"
#include "game/AParkManager.h"
#include "game/ARootState.h"
#include "game/ARootStateController.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/gui/TGUIWidget.h"
#include "toshi/gui/TGUIWidgetAction.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TGUIWidget;
using Toshi::TLString;
using Toshi::TObject;

JPOG_DEFINE_CLASS(AGUIInputContext, TGUIInputContext)

namespace jpog
{

// The use of a button, with the widget and the menu item that show it.
struct ContextButton : Toshi::TGUIInputContext::ContextCommandInfo
{
	ContextButton(int doodad, TGUIWidget* widget, int parameter, PGUIMenuTreeItem* item)
	    : ContextCommandInfo(doodad), m_pWidget(widget), m_iParameter(parameter), m_pItem(item)
	{
	}

	TGUIWidget* m_pWidget;
	int m_iParameter;
	PGUIMenuTreeItem* m_pItem;
	int m_iCommand = AGUICommands::COMMAND_NONE; // the original leaves it undefined
};

} // namespace jpog

using jpog::ContextButton;

namespace
{

constexpr int CLOSED_BY_ACTION = 0;
constexpr int CLOSED_BY_PLAYER = 1;

ARootState& GetCurrentState()
{
	return ARootStateController::GetRootStateController()->GetCurrentGameState();
}

} // namespace

AGUIInputContext::AGUIInputContext() = default;

AGUIInputContext::~AGUIInputContext()
{
	m_pMenu.reset();
	// The original doesn't delete them.
	while (!m_oContextCommands.IsEmpty())
	{
		ContextCommandInfo* info = m_oContextCommands.Begin();
		m_oContextCommands.Remove(info);
		delete info;
	}
}

void AGUIInputContext::Create()
{
	m_pMenu = std::make_unique<AGUIMenu>();
	m_pMenu->SetInterface(m_pScreen->GetInterface());
	m_pMenu->SetScreen(m_pScreen);
	// Nothing uses the first two styles.
	m_pMenu->CreateMenuStyleGroup("CurrentDiscItem", "CurrentDiscItemSelected", "NextItem", nullptr, "CurrentDiscMenu",
	                              "NextMenuTemplate");
	m_pMenu->CreateMenuStyleGroup("CurrentDiscItemNoIcon", "CurrentDiscItemNoIconSelected", "NextItem", nullptr,
	                              "CurrentDiscMenu", "NextMenuTemplate");
	PGUIMenuTreeItemStyle* style = m_pMenu->CreateMenuStyleGroup("CurrentItem", "CurrentItemSelected", "NextItem",
	                                                             nullptr, "CurrentPopupMenu", "NextMenuTemplate");
	m_oCloseListener.Connect(m_pMenu->GetCloseEmitter(), this, OnActionEvent, 0);

	const auto makeItem = [style]
	{
		return new AGUIMenuItem(style, Toshi::TPCString(), TLString(), PPropertyValue(TLString()),
		                        AGUIMenuItem::ITEM_COMMAND, TGUIWidget::STATE_VISIBLE | TGUIWidget::STATE_ENABLED);
	};
	AGUIMenuItem* menu = makeItem();
	m_pMenu->GetRootItem()->AddItem(menu);
	for (int i = 0; i < AGUIGameHUD::CONTEXT_BUTTON_COUNT; ++i)
		menu->AddItem(makeItem());
}

void AGUIInputContext::SetContextButton(int index, int doodad, TGUIWidget* widget, int parameter)
{
	PGUIMenuTreeItem* item = m_pMenu->GetRootItem()->FindChildItem(0)->FindChildItem(index);
	m_oContextCommands.InsertTail(new ContextButton(doodad, widget, parameter, item));
}

void AGUIInputContext::RemoveContextButton(TGUIWidget* widget)
{
	for (ContextCommandInfo* info = m_oContextCommands.Begin(); info != m_oContextCommands.End(); info = info->Next())
	{
		if (static_cast<ContextButton*>(info)->m_pWidget != widget)
			continue;
		m_oContextCommands.Remove(info);
		delete info;
		return;
	}
}

// First the buttons without a command, then what the focused widget does with any of them, then the state's commands.
void AGUIInputContext::UpdateStatusDisplay()
{
	const jpog::HudView hud{GetCurrentState().GetHUDState()};
	int index = 0;
	for (ContextCommandInfo* info = m_oContextCommands.Begin(); info != m_oContextCommands.End(); info = info->Next())
	{
		if (hud.GetCommand(index++) == AGUICommands::COMMAND_NONE)
			SetContextCommand(*info, AGUICommands::COMMAND_NONE, TLString());
	}
	TGUIInputContext::UpdateStatusDisplay();
	index = 0;
	for (ContextCommandInfo* info = m_oContextCommands.Begin(); info != m_oContextCommands.End(); info = info->Next())
	{
		if (hud.GetCommand(index) != AGUICommands::COMMAND_NONE)
			SetContextCommand(*info, hud.GetCommand(index), hud.GetLabel(index));
		++index;
	}
}

void AGUIInputContext::SetContextCommand(ContextCommandInfo& info, int command, const TLString& label)
{
	if (m_bIsMenuOpen)
		return;
	auto& button = static_cast<ContextButton&>(info);
	const bool isUsed = !label.GetLocalisedString().IsEmpty();
	button.m_iCommand = command;
	button.m_pWidget->SetParameter(button.m_iParameter, label);
	button.m_pWidget->SetState(TGUIWidget::STATE_ENABLED, isUsed);
	button.m_pItem->GetParameterValues()[0].SetTLString(label);
	// The player leaves the menu without these.
	const bool isWayOut = command == AGUICommands::COMMAND_BACK || command == AGUICommands::COMMAND_CANCEL ||
	                      command == AGUICommands::COMMAND_CLOSE;
	button.m_pItem->SetState(TGUIWidget::STATE_VISIBLE, isUsed && !isWayOut);
}

void AGUIInputContext::FireWidgetAction(TGUIWidget* widget, Toshi::TGUIWidgetAction* action)
{
	if (const int command = action->GetCommandID())
		GetCurrentState().ProcessCommand(static_cast<AGUICommands::eSimJPCommandEnum>(command), widget);
}

Toshi::TGUIWidgetAction* TSTDCALL AGUIInputContext::AddWidgetAction(TGUIWidget* widget, int doodad,
                                                                    AGUICommands::eSimJPCommandEnum command)
{
	return widget->AddAction(doodad, AGUICommands::GetCommandString(command), command);
}

bool AGUIInputContext::PopupContextMenu(TGUIWidget* widget)
{
	m_bIsMenuOpen = true;
	if (!m_pMenu->InvokeMenu(m_pMenu->GetRootItem()->FindChildItem(0), m_pScreen->GetPointerPositionX(),
	                         m_pScreen->GetPointerPositionY()))
	{
		m_bIsMenuOpen = false;
		return false;
	}
	AParkManager::SafePause(true);
	m_pMenuWidget = widget;
	return true;
}

bool TSTDCALL AGUIInputContext::OnActionEvent(AGUIInputContext* context, PGUIMenuTree* menu,
                                              Toshi::TGUIActionEvent* event)
{
	if (event->m_iAction != CLOSED_BY_ACTION && event->m_iAction != CLOSED_BY_PLAYER)
		return true;
	const PGUIMenuTreeItem* selected = menu->GetSelectedItem();
	menu->CancelMenu();
	if (event->m_iAction == CLOSED_BY_ACTION)
	{
		auto& buttons = context->m_oContextCommands;
		for (ContextCommandInfo* info = buttons.Begin(); info != buttons.End(); info = info->Next())
		{
			const auto& button = static_cast<ContextButton&>(*info);
			if (button.m_pItem != selected)
				continue;
			if (button.m_iCommand != AGUICommands::COMMAND_NONE)
				GetCurrentState().ProcessCommand(static_cast<AGUICommands::eSimJPCommandEnum>(button.m_iCommand),
				                                 context->m_pMenuWidget);
			break;
		}
	}
	context->m_bIsMenuOpen = false;
	context->UpdateStatusDisplay();
	AParkManager::SafePause(false);
	return true;
}

#pragma once

#include "common/layout.h"
#include "pguicore/PGUIButton.h"
#include "pguicore/PGUIMenuTreeItem.h"
#include "pguicore/PGUIMenuTreeItemStyle.h"
#include "toshi/gui/TGUIActionEvent.h"
#include "toshi/gui/TGUIStyle.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/containers/TGenericDList.h"
#include "toshi/kernel/containers/TNodeList.h"

namespace jpog::pguicore
{

// The widgets that show the items of a menu (private to PGUICore.dll; the original has this twice). Keeps those that
// aren't in use for later.
template <class Menu> class MenuButtons
{
public:
	using Callback = typename Toshi::TListener<Menu, PGUIButton, Toshi::TGUIActionEvent>::TypedCallback;

	// Calls `callback` when the player uses one that is a PGUIButton.
	MenuButtons(Menu* menu, Callback callback) : m_pMenu(menu), m_fnCallback(callback) {}
	~MenuButtons()
	{
		while (Listener* listener = m_oListeners.Head())
		{
			m_oListeners.Remove(listener);
			delete listener;
		}
	}
	MenuButtons(const MenuButtons&) = delete;
	MenuButtons& operator=(const MenuButtons&) = delete;

	// Shows the visible items below `root`, instead of the children `bucket` has.
	void Show(Toshi::TGUIWidget& bucket, PGUIMenuTreeItem& root, PGUIMenuTreeItemStyle::DisplayLevel level)
	{
		using Toshi::TGUIWidget;
		while (bucket.GetChildCount() > 0)
			Discard(bucket.GetChildren().Begin());
		const Toshi::TNodeList<PGUIItemData>& items = root.GetChildren();
		for (PGUIItemData* data = items.Begin(); data != items.End(); data = data->Next())
		{
			auto* item = static_cast<PGUIMenuTreeItem*>(data);
			if ((item->GetState() & TGUIWidget::STATE_VISIBLE) == 0)
				continue;
			TGUIWidget* button = Recycle(item->GetStyle()->GetItemStyle(level));
			bucket.AddWidget(button, false);
			button->SetSizeMode(TGUIWidget::SIZE_FREE, TGUIWidget::SIZE_FREE);
			item->UpdateWidget(button);
			button->SetState(TGUIWidget::STATE_ENABLED,
			                 (item->GetState() & root.GetState() & TGUIWidget::STATE_ENABLED) != 0);
			button->SetState(TGUIWidget::STATE_VISIBLE, true);
			button->SetState(TGUIWidget::STATE_FOCUSED, false);
		}
	}

	void Discard(Toshi::TGUIWidget* button)
	{
		if (Toshi::TGUIWidget* parent = button->GetParentWidget())
			parent->RemoveWidget(button);
		m_oDiscarded.InsertTail(button);
	}

	// Returns one of the style's class: a discarded one if there is any.
	Toshi::TGUIWidget* Recycle(Toshi::TGUIStyle* style)
	{
		using Toshi::TGUIWidget;
		constexpr unsigned int STATE = TGUIWidget::STATE_ENABLED | TGUIWidget::STATE_VISIBLE;
		for (TGUIWidget* button = m_oDiscarded.Begin(); button != m_oDiscarded.End(); button = button->Next())
		{
			if (button->GetWidgetInfo() != style->GetWidgetInfo())
				continue;
			m_oDiscarded.Remove(button);
			if (button->GetStyle() != style)
			{
				button->SetStyle(nullptr);
				button->SetStyle(style);
			}
			button->SetState(~0u, STATE);
			return button;
		}
		TGUIWidget* button = style->CreateWidget();
		button->SetPlaceMode(TGUIWidget::PLACE_MANAGED);
		button->SetState(~0u, STATE);
		if (button->IsA(PGUIButton::m_sClass))
		{
			auto* listener = new Listener;
			listener->Connect(static_cast<PGUIButton*>(button)->GetActionEmitter(), m_pMenu, m_fnCallback, 0);
			m_oListeners.InsertTail(listener);
		}
		return button;
	}

private:
	struct Listener : Toshi::TDList<Listener>::Node, Toshi::TListener<Menu, PGUIButton, Toshi::TGUIActionEvent>
	{
	};

	Toshi::TNodeList<Toshi::TGUIWidget> m_oDiscarded;
	Menu* m_pMenu;
	Callback m_fnCallback;
	Toshi::TDList<Listener> m_oListeners;
};

} // namespace jpog::pguicore

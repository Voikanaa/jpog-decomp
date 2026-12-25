#include "pguicore/PGUIMenuTree.h"

#include "pguicore/PGUIMenuDialog.h"
#include "pguicore/WidgetHelpers.h"
#include "toshi/kernel/TLocale.h"

#include <vector>

using namespace jpog::pguicore;
using namespace Toshi;

namespace
{

constexpr int CLOSE_ACTION = 0;
constexpr int CLOSE_CANCELLED = 1;

// Selecting an item can select the one under the pointer, which can go on.
constexpr int MAX_SELECTION_DEPTH = 3;
int s_iSelectionDepth = 0;

} // namespace

JPOG_DEFINE_CLASS_WITH_STATICS(PGUIMenuTree, TGUIDeserialisable)
PGUI_DEFINE_PROPERTY_LISTS(PGUIMenuTree)

void PGUIMenuTree::InitialiseStatic()
{
	PropertyLists<PGUIMenuTree> properties(ms_oPropertySet, ms_oPropertySetOrdered, nullptr);
}

void PGUIMenuTree::DeinitialiseStatic()
{
	DeletePropertyLists(ms_oPropertySet, ms_oPropertySetOrdered);
}

PGUIMenuTree::PGUIMenuTree()
    : m_pRootItem(new PGUIMenuTreeItem(nullptr, TLString())), m_oPreSelectionEmitter(this), m_oCloseEmitter(this),
      m_oItemChangeEmitter(this)
{
}

PGUIMenuTree::PGUIMenuTree(const PGUIMenuTree& other)
    : TGUIDeserialisable(other), TGUIInputManager(), m_pInterface(other.m_pInterface), m_pScreen(other.m_pScreen),
      m_pRootItem(other.m_pRootItem->Clone()), m_iScreenMarginLeft(other.m_iScreenMarginLeft),
      m_iScreenMarginRight(other.m_iScreenMarginRight), m_iScreenMarginTop(other.m_iScreenMarginTop),
      m_iScreenMarginBottom(other.m_iScreenMarginBottom), m_oPreSelectionEmitter(this), m_oCloseEmitter(this),
      m_oItemChangeEmitter(this)
{
}

PGUIMenuTree::~PGUIMenuTree()
{
	delete m_pRootItem;
	FlushOldDialogs();
}

PGUIMenuTree* PGUIMenuTree::Clone() const
{
	return new PGUIMenuTree(*this);
}

bool PGUIMenuTree::Deserialise(const PProperties* properties)
{
	return TGUIDeserialisable::Deserialise(properties);
}

bool PGUIMenuTree::Serialise(PProperties* properties)
{
	return TGUIDeserialisable::Serialise(properties);
}

void PGUIMenuTree::SetInterface(TGUIInterface* interface_)
{
	m_pInterface = interface_;
}

TGUIInterface* PGUIMenuTree::GetInterface() const
{
	return m_pInterface;
}

PGUIMenuTreeItem* PGUIMenuTree::GetRootItem()
{
	return m_pRootItem;
}

void PGUIMenuTree::Reset()
{
	delete m_pRootItem;
	m_pRootItem = new PGUIMenuTreeItem(nullptr, TLString());
	// The original keeps using the deleted items.
	m_pFirstMenu = nullptr;
	m_pCurrentMenu = nullptr;
	m_pSelectedItem = nullptr;
}

void PGUIMenuTree::RecurseTree(PGUIMenuTreeItem::Callback before, PGUIMenuTreeItem::Callback after,
                               PGUIMenuTreeItem::Callback enter, void* data)
{
	if (enter != nullptr && !enter(m_pRootItem, data))
		return;
	if (before != nullptr)
		before(m_pRootItem, data);
	m_pRootItem->RecurseTree(before, after, enter, data);
	if (after != nullptr)
		after(m_pRootItem, data);
}

PGUIMenuTreeItemStyle* PGUIMenuTree::CreateItemStyleGroup(const char* currentItem, const char* currentItemSelected,
                                                          const char* nextItem)
{
	const TGUIInterface* gui = GetInterface();
	auto* style = new PGUIMenuTreeItemStyle(gui->FindStyleInstance(Name(currentItem)),
	                                        gui->FindStyleInstance(Name(currentItemSelected)),
	                                        gui->FindStyleInstance(Name(nextItem)), nullptr, nullptr, nullptr);
	m_oStyles.InsertTail(style);
	return style;
}

PGUIMenuTreeItemStyle* PGUIMenuTree::CreateMenuStyleGroup(const char* currentItem, const char* currentItemSelected,
                                                          const char* nextItem, const char* previousMenu,
                                                          const char* currentMenu, const char* nextMenu)
{
	const TGUIInterface* gui = GetInterface();
	auto* style = new PGUIMenuTreeItemStyle(
	    gui->FindStyleInstance(Name(currentItem)), gui->FindStyleInstance(Name(currentItemSelected)),
	    gui->FindStyleInstance(Name(nextItem)), gui->FindTopLevelInstance(Name(previousMenu), 0),
	    gui->FindTopLevelInstance(Name(currentMenu), 0), gui->FindTopLevelInstance(Name(nextMenu), 0));
	m_oStyles.InsertTail(style);
	return style;
}

void PGUIMenuTree::SetScreen(TGUIScreen* screen)
{
	if (m_pScreen == screen)
		return;
	if (m_pScreen != nullptr && m_bInvoked)
		RemoveMenus();
	m_pScreen = screen;
	if (m_pScreen != nullptr && m_bInvoked)
		AddMenus();
}

TGUIScreen* PGUIMenuTree::GetScreen() const
{
	return m_pScreen;
}

void PGUIMenuTree::SetScreenMargins(int left, int right, int top, int bottom)
{
	m_iScreenMarginLeft = left;
	m_iScreenMarginRight = right;
	m_iScreenMarginTop = top;
	m_iScreenMarginBottom = bottom;
}

void PGUIMenuTree::SetScreenMarginLeft(int margin)
{
	m_iScreenMarginLeft = margin;
}

void PGUIMenuTree::SetScreenMarginRight(int margin)
{
	m_iScreenMarginRight = margin;
}

void PGUIMenuTree::SetScreenMarginTop(int margin)
{
	m_iScreenMarginTop = margin;
}

void PGUIMenuTree::SetScreenMarginBottom(int margin)
{
	m_iScreenMarginBottom = margin;
}

int PGUIMenuTree::GetScreenMarginLeft() const
{
	return m_iScreenMarginLeft;
}

int PGUIMenuTree::GetScreenMarginRight() const
{
	return m_iScreenMarginRight;
}

int PGUIMenuTree::GetScreenMarginTop() const
{
	return m_iScreenMarginTop;
}

int PGUIMenuTree::GetScreenMarginBottom() const
{
	return m_iScreenMarginBottom;
}

bool PGUIMenuTree::InvokeMenu(PGUIMenuTreeItem* menu, int x, int y)
{
	PGUIMenuTreeItem* item = menu->ChooseChildItem();
	if (item == nullptr || m_pScreen == nullptr) // the original crashes without a screen
		return false;
	m_bInvoked = true;
	m_iX = x;
	m_iY = y;
	m_pFirstMenu = item->GetParent();
	SetSelectedItem(item);
	DeselectMenu();
	m_pScreen->PushInputManager(this);
	return true;
}

bool PGUIMenuTree::InvokeMenu(int index, int x, int y)
{
	PGUIMenuTreeItem* menu = m_pRootItem->FindChildItem(index);
	return menu != nullptr && InvokeMenu(menu, x, y); // the original crashes if there is none
}

void PGUIMenuTree::CancelMenu()
{
	m_pScreen->PopInputManager(this);
	RemoveMenus();
	m_bInvoked = false;
}

bool PGUIMenuTree::IsInvoked()
{
	return m_bInvoked;
}

PGUIMenuTreeItem* PGUIMenuTree::GetSelectedItem() const
{
	return m_pSelectedItem;
}

void PGUIMenuTree::SetSelectedItem(PGUIMenuTreeItem* item)
{
	if (s_iSelectionDepth >= MAX_SELECTION_DEPTH)
	{
		// The original also counts this one, for good: each time allows one less.
		m_bSelecting = false;
		return;
	}
	++s_iSelectionDepth;
	m_bSelecting = true;
	PGUIMenuTreeItem* previous = m_pSelectedItem;
	m_pSelectedItem = item;
	m_pCurrentMenu = item->GetParent();
	if (m_bInvoked)
	{
		Toshi::PGUIItemChangeEvent event{item};
		m_oItemChangeEmitter.Throw(&event);
		// Again, as a listener may have selected another.
		m_pSelectedItem = item;
		m_pCurrentMenu = item->GetParent();
		UpdateMenu(previous);
	}
	m_bSelecting = false;
	DoRolloverUpdate();
	--s_iSelectionDepth;
}

PGUIMenuDialog* PGUIMenuTree::GetCurrentMenu()
{
	const int count = m_oDialogs.GetNumElements();
	return count > 1 ? m_oDialogs[count - 2] : nullptr;
}

void PGUIMenuTree::ScrollMenu(int direction)
{
	if (m_pSelectedItem == nullptr)
		return;
	PlayWidgetSound(*m_pInterface, *m_pScreen, "PGUIMenuTree", "navigate");
	if (PGUIMenuTreeItem* item = m_pSelectedItem->ChooseNextItem(direction)) // the original crashes for null
		SetSelectedItem(item);
}

void PGUIMenuTree::DescendMenu()
{
	PGUIMenuTreeItem* item =
	    m_pSelectedItem != nullptr && m_pSelectedItem->CanSelect() ? m_pSelectedItem->ChooseChildItem() : nullptr;
	PlayWidgetSound(*m_pInterface, *m_pScreen, "PGUIMenuTree", item != nullptr ? "descend" : "descend_fail");
	if (item != nullptr)
		SetSelectedItem(item);
}

void PGUIMenuTree::AscendMenu()
{
	if (m_pCurrentMenu == nullptr)
		return;
	const bool isFirst = m_pCurrentMenu == m_pFirstMenu;
	PlayWidgetSound(*m_pInterface, *m_pScreen, "PGUIMenuTree", isFirst ? "ascend_fail" : "ascend");
	if (!isFirst)
		SetSelectedItem(m_pCurrentMenu);
}

void PGUIMenuTree::BackMenu()
{
	if (m_pCurrentMenu == nullptr)
		return;
	if (m_pCurrentMenu != m_pFirstMenu)
	{
		AscendMenu();
		return;
	}
	PlayWidgetSound(*m_pInterface, *m_pScreen, "PGUIMenuTree", "exit");
	TGUIActionEvent event{CLOSE_CANCELLED};
	m_oCloseEmitter.Throw(&event);
}

void PGUIMenuTree::SelectMenu()
{
	if (m_pSelectedItem == nullptr)
		return;
	if (m_pSelectedItem->GetChildren().Count() > 0)
	{
		if (!m_bInvoked)
			InvokeMenu(m_pSelectedItem, 0, 0);
		DescendMenu();
		return;
	}
	if (!m_pSelectedItem->CanSelect())
		return;
	PreSelectionEvent action{m_pSelectedItem, true};
	m_oPreSelectionEmitter.Throw(&action);
	PlayWidgetSound(*m_pInterface, *m_pScreen, "PGUIMenuTree", action.m_bAccepted ? "select" : "select_fail");
	if (!action.m_bAccepted)
		return;
	TGUIActionEvent close{CLOSE_ACTION};
	m_oCloseEmitter.Throw(&close);
}

void PGUIMenuTree::DeselectMenu()
{
	if (m_pCurrentMenu == nullptr)
		return;
	m_pSelectedItem = nullptr;
	Toshi::PGUIItemChangeEvent event{nullptr};
	m_oItemChangeEmitter.Throw(&event);
	UpdateMenu(nullptr);
}

unsigned int PGUIMenuTree::PropagateState(unsigned int mask, PGUIMenuTreeItem* item)
{
	const TNodeList<PGUIItemData>& items = item->GetChildren();
	if (items.Count() == 0)
		return item->GetState();
	unsigned int state = item->GetState() & ~mask;
	for (PGUIItemData* child = items.Begin(); child != items.End(); child = child->Next())
		state |= PropagateState(mask, static_cast<PGUIMenuTreeItem*>(child)) & mask;
	item->SetState(state);
	return state;
}

void PGUIMenuTree::PropagateState(unsigned int mask, unsigned int state, PGUIMenuTreeItem* item, PGUIMenuTreeItem* end)
{
	for (; item != end && item != nullptr; item = item->GetParent()) // the original goes on after the root
		item->SetState(mask, state);
	UpdateMenu(nullptr);
}

void PGUIMenuTree::UpdateMenu(PGUIMenuTreeItem* /*previous*/)
{
	if (m_pScreen == nullptr || m_pCurrentMenu == nullptr)
		return;
	m_pScreen->AllowRolloverUpdate(false);

	// The selected item, or null, and all it is below.
	std::vector<PGUIMenuTreeItem*> path = {m_pSelectedItem};
	for (PGUIMenuTreeItem* menu = m_pCurrentMenu; menu != nullptr && menu != m_pRootItem; menu = menu->GetParent())
		path.push_back(menu);

	m_pScreen->RequestFocus();
	while (m_oDialogs.GetNumElements() > 0)
	{
		if (PGUIMenuDialog* dialog = m_oDialogs[m_oDialogs.GetNumElements() - 1])
			DiscardDialog(dialog);
		m_oDialogs.Pop();
	}

	for (std::size_t i = path.size(); i-- > 0;)
	{
		PGUIMenuTreeItem* menu = path[i];
		TGUIWidget* menuTemplate = nullptr;
		PGUIMenuTreeItemStyle::DisplayLevel level = PGUIMenuTreeItemStyle::DISPLAY_PREVIOUS;
		if (menu != nullptr)
		{
			const PGUIMenuTreeItemStyle& style = *menu->GetStyle();
			if (i == 0)
			{
				level = PGUIMenuTreeItemStyle::DISPLAY_NEXT;
				menuTemplate = style.GetNextMenuTemplate();
			}
			else if (i == 1)
			{
				level = PGUIMenuTreeItemStyle::DISPLAY_CURRENT;
				menuTemplate = style.GetCurrentMenuTemplate();
			}
			else
				menuTemplate = style.GetPreviousMenuTemplate();
		}
		if (menuTemplate == nullptr || menu->GetChildren().Count() == 0)
		{
			m_oDialogs.Push(nullptr);
			continue;
		}
		PGUIMenuDialog* dialog = RecycleDialog(static_cast<PGUIMenuDialog*>(menuTemplate));
		dialog->SetMenuTree(this);
		dialog->SetDisplayMode(level);
		if (i == 0 || path[i - 1] == nullptr)
			dialog->SetRootItem(menu);
		else
			dialog->SetSelectedItem(path[i - 1]);
		if (dialog->GetParentWidget() == nullptr)
			m_pScreen->AddWidget(dialog, false);
		if (level == PGUIMenuTreeItemStyle::DISPLAY_CURRENT)
			dialog->RequestFocus();
		m_oDialogs.Push(dialog);
	}

	int x = m_iX;
	int y = m_iY;
	for (int i = 0; i < m_oDialogs.GetNumElements(); ++i)
		if (m_oDialogs[i] != nullptr)
			m_oDialogs[i]->UpdatePosition(x, y);
	m_pScreen->AllowRolloverUpdate(true);
}

void PGUIMenuTree::FlushOldDialogs()
{
	for (int i = m_oDialogs.GetNumElements(); i-- > 0;)
		if (m_oDialogs[i] != nullptr)
			DiscardDialog(m_oDialogs[i]);
	m_oDialogs = TArray<PGUIMenuDialog*>(10, 0);
	m_oDiscardedDialogs.DeleteAll();
}

void PGUIMenuTree::AddMenus()
{
	for (int i = 0; i < m_oDialogs.GetNumElements(); ++i)
		if (m_oDialogs[i] != nullptr && m_oDialogs[i]->GetParentWidget() == nullptr)
			m_pScreen->AddWidget(m_oDialogs[i], false);
}

void PGUIMenuTree::RemoveMenus()
{
	for (int i = 0; i < m_oDialogs.GetNumElements(); ++i)
		if (m_oDialogs[i] != nullptr && m_oDialogs[i]->GetParentWidget() != nullptr)
			m_oDialogs[i]->GetParentWidget()->RemoveWidget(m_oDialogs[i]);
}

void PGUIMenuTree::DiscardDialog(PGUIMenuDialog* dialog)
{
	if (TGUIWidget* parent = dialog->GetParentWidget())
		parent->RemoveWidget(dialog);
	m_oDiscardedDialogs.InsertTail(dialog);
}

PGUIMenuDialog* PGUIMenuTree::RecycleDialog(PGUIMenuDialog* menuTemplate)
{
	for (TGUIWidget* dialog = m_oDiscardedDialogs.Begin(); dialog != m_oDiscardedDialogs.End(); dialog = dialog->Next())
		if (dialog->GetName() == menuTemplate->GetName())
		{
			m_oDiscardedDialogs.Remove(dialog);
			return static_cast<PGUIMenuDialog*>(dialog);
		}
	return menuTemplate->Clone();
}

bool PGUIMenuTree::DoButtonPress(TInputInterface::InputEvent* event, int action)
{
	const auto isInMenu = [this](const TGUIWidget* widget)
	{
		for (int i = 0; i < m_oDialogs.GetNumElements(); ++i)
			if (m_oDialogs[i] != nullptr && (widget == m_oDialogs[i] || m_oDialogs[i]->IsAncestorOf(widget)))
				return true;
		return false;
	};
	if ((action & (ACTION_POINTER | ACTION_CLOSE)) != 0)
	{
		if ((action & ACTION_POINTER) != 0 && isInMenu(m_pScreen->GetWidgetUnderPointer()))
			return m_pScreen->DoButtonPress(event, action);
		TGUIActionEvent close{CLOSE_CANCELLED};
		m_oCloseEmitter.Throw(&close);
		return true;
	}
	if ((action & ACTION_BACK) != 0)
	{
		BackMenu();
		return true;
	}
	return !isInMenu(m_pScreen->GetFocusedWidget()) || m_pScreen->DoButtonPress(event, action);
}

bool PGUIMenuTree::DoButtonRepeat(TInputInterface::InputEvent* event, int action)
{
	return m_pScreen->DoButtonRepeat(event, action);
}

bool PGUIMenuTree::DoButtonRelease(TInputInterface::InputEvent* event, int action)
{
	return m_pScreen->DoButtonRelease(event, action);
}

bool PGUIMenuTree::DoAxisMove(TInputInterface::InputEvent* event, int action)
{
	return m_pScreen->DoAxisMove(event, action);
}

bool PGUIMenuTree::DoPointerMove(TInputInterface::InputEvent* event, int action)
{
	return m_pScreen->UpdatePointerPosition(event, action);
}

void PGUIMenuTree::DoRolloverUpdate()
{
	if (m_bSelecting || m_pScreen == nullptr) // the original crashes without a screen
		return;
	int x = 0;
	int y = 0;
	TGUIWidget* widget =
	    m_pScreen->HitTestDeepest(m_pScreen->GetPointerPositionX(), m_pScreen->GetPointerPositionY(), x, y, 0, 0);
	for (int i = 0; widget != nullptr && i < m_oDialogs.GetNumElements(); ++i)
	{
		PGUIMenuDialog* dialog = m_oDialogs[i];
		if (dialog == nullptr || !dialog->IsAncestorOf(widget))
			continue;
		m_pScreen->RefreshPointerPosition(widget, x, y);
		PGUIMenuTreeItem* item = dialog->FindItemData(widget);
		if (item != nullptr && item != m_pSelectedItem && item->CanSelect())
			SetSelectedItem(item);
		return;
	}
	m_pScreen->RefreshPointerPosition(m_pScreen, m_pScreen->GetPointerPositionX(), m_pScreen->GetPointerPositionY());
}

#include "gui/WidgetScenarios.h"

#include "pguicore/PGUIListBox.h"
#include "pguicore/PGUIListItem.h"
#include "pguicore/PGUIMenuBar.h"
#include "pguicore/PGUIMenuDialog.h"
#include "pguicore/PGUIMenuTree.h"
#include "pguicore/PGUISliderBar.h"
#include "pguicore/PGUITableBox.h"
#include "toshi/gui/TGUIInterface.h"
#include "toshi/gui/TGUITextureSection.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"

#include <algorithm>
#include <cmath>
#include <string>

using namespace Toshi;

namespace jpog::test
{
namespace
{

constexpr int UP = 0x20072;
constexpr int RIGHT = 0x20075;
constexpr int DOWN = 0x20077;
constexpr int LEFT = 0x20074;
constexpr int SELECT = 0x2003D;
constexpr int BACK = 0x20012;
constexpr int POINTER_BUTTON = 0x30001;
constexpr int POINTER_BUTTON_2 = 0x30002;
constexpr int WHEEL_UP = 0x30009;
constexpr int WHEEL_DOWN = 0x3000A;
constexpr int STICKS[] = {0x10019, 0x1001B, 0x20001, 0x10010};

// The player's input, and what the screen shows after it.
class Player
{
public:
	Player(TGUIScreen& screen, DisplayContext& context) : m_oScreen(screen), m_oContext(context) {}

	void Press(int doodad)
	{
		for (const auto type : {TInputInterface::EVENT_BUTTON_DOWN, TInputInterface::EVENT_BUTTON_REPEAT,
		                        TInputInterface::EVENT_BUTTON_UP})
		{
			TInputInterface::InputEvent event(&m_oDevice, doodad, type);
			Log("button %x %d: %d\n", doodad, static_cast<int>(type), m_oScreen.NotifyInputEvent(&event));
		}
	}
	void Click(int x, int y, int doodad = POINTER_BUTTON)
	{
		Log("click at %d %d\n", x, y);
		MovePointer(x, y);
		Press(doodad);
	}
	void MovePointer(int x, int y)
	{
		constexpr int POINTER = 0x3000B;
		TInputInterface::InputEvent event(&m_oDevice, POINTER, TInputInterface::EVENT_AXIS_ABSOLUTE, x, y);
		m_oScreen.NotifyInputEvent(&event);
	}
	void MoveStick(int doodad, float x, float y)
	{
		TInputInterface::InputEvent event(&m_oDevice, doodad, TInputInterface::EVENT_AXIS_ABSOLUTE, x, y);
		Log("stick %x %a %a: %d\n", doodad, x, y, m_oScreen.NotifyInputEvent(&event));
	}
	void Paint()
	{
		m_fTime += 0.71f;
		m_oContext.SetCurrentTime(m_fTime);
		m_oScreen.RestartPaint();
		for (int i = 0; i < 100 && m_oScreen.IsPaintContinued(); ++i)
			m_oScreen.ContinuePaint();
	}

private:
	TGUIScreen& m_oScreen;
	DisplayContext& m_oContext;
	Device m_oDevice;
	float m_fTime = 0.0f;
};

TPCString MakeName(const char* name)
{
	return TSystem::GetCStringPool()->Get(name);
}

// Texts, and nothing for the pictures.
void SetTexts(PPropertyValue* values, const TGUIStyle* style, int number)
{
	for (int i = 0; style != nullptr && i < style->GetParameterCount(); ++i)
	{
		const TClass* type = style->GetParameterInfo(i)->GetType();
		if (type == nullptr || !type->IsA(TGUITextureSection::m_sClass))
			values[i] = PPropertyValue(MakeName(("Text " + std::to_string(number * 10 + i)).c_str()));
	}
}

// The position of an item in a list, or -1.
template <class Node> int GetIndex(const TNodeList<Node>& nodes, const Node* wanted)
{
	int index = 0;
	for (const Node* node = nodes.Begin(); node != nodes.End(); node = node->Next(), ++index)
		if (node == wanted)
			return index;
	return -1;
}

constexpr unsigned int GetItemState(int index)
{
	return TGUIWidget::STATE_VISIBLE | (index % 4 != 2 ? TGUIWidget::STATE_ENABLED : 0u);
}

// The middle of a widget and points around it.
template <class Function> void ForPointsIn(TGUIWidget& widget, Function function)
{
	constexpr int STEPS = 5;
	for (int i = 0; i <= STEPS; ++i)
		for (int j = 0; j <= STEPS; ++j)
		{
			int x = 0;
			int y = 0;
			widget.TransformWidgetToDevice(widget.GetWidth() * i / STEPS - (i == STEPS), widget.GetHeight() * j / STEPS,
			                               x, y);
			function(x, y);
		}
}

bool TSTDCALL OnListSelection(void*, PGUIListBox* list, PGUIListBox::SelectionEvent* event)
{
	Log("list selects %d\n", GetIndex(*list->GetItemData(), event->m_pItem));
	return true;
}

bool TSTDCALL OnListAction(void*, PGUIListBox* list, TGUIActionEvent* event)
{
	Log("list action %d with %d\n", event->m_iAction, GetIndex(*list->GetItemData(), list->GetSelectedItem()));
	return true;
}

PGUIItemData* GetItem(PGUIListBox& list, int index)
{
	PGUIItemData* item = list.GetItemData()->Begin();
	for (; index > 0; --index)
		item = item->Next();
	return item;
}

void LogList(PGUIListBox& list)
{
	LogTree("list", list);
	Log("selected %d back %d forward %d visible", GetIndex(*list.GetItemData(), list.GetSelectedItem()),
	    list.IsScrollableBackward(), list.IsScrollableForward());
	for (PGUIItemData* item = list.GetItemData()->Begin(); item != list.GetItemData()->End(); item = item->Next())
		Log(" %d/%x", list.IsItemVisible(item), item->GetState());
	Log("\n");
}

// A list that got smaller also counts items as visible whose widgets it hides. The original crashes when it scrolls
// with the pointer to one of those.
bool HasWidgetsForItems(PGUIListBox& list)
{
	int count = 0;
	for (PGUIItemData* item = list.GetItemData()->Begin(); item != list.GetItemData()->End(); item = item->Next())
		count -= list.IsItemVisible(item);
	const TNodeList<TGUIWidget>& widgets = list.GetChildren();
	for (const TGUIWidget* widget = widgets.Begin(); widget != widgets.End(); widget = widget->Next())
		count += widget->IsVisible();
	return count >= 0;
}

void UseList(Player& player, PGUIListBox& list, bool pointer)
{
	const TGUIStyle* style = list.GetListItemStyle();
	if (style == nullptr)
		return;
	TListener<void, PGUIListBox, PGUIListBox::SelectionEvent> selection;
	TListener<void, PGUIListBox, TGUIActionEvent> action;
	selection.Connect(list.GetSelectionEmitter(), nullptr, OnListSelection, 0);
	action.Connect(list.GetActionEmitter(), nullptr, OnListAction, 0);
	constexpr int ITEM_COUNT = 9;
	for (int i = 0; i < ITEM_COUNT; ++i)
	{
		auto* item = new PGUIItemData(style->GetParameterCount(), GetItemState(i));
		SetTexts(item->GetParameterValues(), style, i);
		list.AddItem(item);
	}
	list.SetFixedSize(300, 160);
	list.Layout(-1, -1);
	list.Pack();
	list.RefreshItemList();
	LogList(list);
	player.Paint();

	list.RequestFocus();
	for (const int doodad : {DOWN, DOWN, RIGHT, RIGHT, SELECT, UP, LEFT, UP, LEFT, SELECT, WHEEL_DOWN, WHEEL_UP})
		player.Press(doodad);
	LogList(list);
	if (pointer)
	{
		ForPointsIn(list,
		            [&](int x, int y)
		            {
			            if (list.GetSelectedItem() == nullptr)
				            list.SelectItem(GetItem(list, 5));
			            list.EnsureVisible(list.GetSelectedItem());
			            if (HasWidgetsForItems(list))
				            player.Click(x, y);
		            });
		LogList(list);
	}

	list.EnsureVisible(GetItem(list, 8));
	LogList(list);
	list.SelectItem(GetItem(list, 4));
	LogList(list);
	list.RemoveItem(GetItem(list, 4));
	// The original crashes if this one is just out of sight.
	list.EnsureVisible(GetItem(list, 0));
	list.RemoveItem(GetItem(list, 0));
	list.RemoveItem(GetItem(list, 6));
	LogList(list);
	for (const auto mode : {PGUIListBox::SELECTION_NONE, PGUIListBox::SELECTION_DISABLED, PGUIListBox::SELECTION_ANY})
	{
		list.SetSelectionMode(mode);
		for (const int doodad : {DOWN, RIGHT, SELECT})
			player.Press(doodad);
	}
	list.SetHoverSelectMode(true);
	ForPointsIn(list, [&](int x, int y) { player.MovePointer(x, y); });
	LogList(list);
	list.SetHoverSelectMode(false);
	list.SetEnabled(false);
	list.RefreshItemList();
	LogList(list);
	player.Paint();
	list.SetEnabled(true);
	list.SizeToFit(3);
	list.Pack();
	LogList(list);
	list.SizeToFit(2, 2);
	list.Pack();
	LogList(list);
	list.RemoveAllItems();
	LogList(list);
	player.Press(DOWN);
	player.Press(SELECT);
}

bool TSTDCALL OnTableSelection(void*, PGUITableBox* table, PGUITableBox::SelectionEvent* event)
{
	Log("table selects %d\n", GetIndex(*table->GetItemData(), event->m_pRow));
	return true;
}

bool TSTDCALL OnTableAction(void*, PGUITableBox* table, PGUITableBox::ActionEvent* event)
{
	Log("table action %d with %d column %d\n", event->m_iAction, GetIndex(*table->GetItemData(), event->m_pRow),
	    event->m_iColumn);
	return true;
}

PGUIRowData* GetRow(PGUITableBox& table, int index)
{
	PGUIRowData* row = table.GetItemData()->Begin();
	for (; index > 0; --index)
		row = row->Next();
	return row;
}

void LogTable(PGUITableBox& table)
{
	LogTree("table", table);
	Log("selected %d back %d forward %d visible", GetIndex(*table.GetItemData(), table.GetSelectedItem()),
	    table.IsScrollableBackward(), table.IsScrollableForward());
	for (PGUIRowData* row = table.GetItemData()->Begin(); row != table.GetItemData()->End(); row = row->Next())
		Log(" %d/%x", table.IsItemVisible(row), row->GetState());
	Log("\n");
}

void UseTable(Player& player, PGUITableBox& table)
{
	const int columnCount = table.GetColumnCount();
	Log("table with %d columns and %d children\n", columnCount, table.GetChildCount());
	if (columnCount == 0 || table.GetChildCount() < columnCount)
		return;
	std::vector<int> valueCounts;
	std::vector<const TGUIStyle*> styles;
	for (int i = 0; i < columnCount; ++i)
	{
		const bool hasStamps = table.GetChildCount() >= 2 * columnCount;
		const TGUIStyle* style = table.FindIndexedChild(hasStamps ? i + columnCount : i)->GetStyle();
		valueCounts.push_back(style != nullptr ? style->GetParameterCount() : 0);
		styles.push_back(style);
	}
	TListener<void, PGUITableBox, PGUITableBox::SelectionEvent> selection;
	TListener<void, PGUITableBox, PGUITableBox::ActionEvent> action;
	selection.Connect(table.GetSelectionEmitter(), nullptr, OnTableSelection, 0);
	action.Connect(table.GetActionEmitter(), nullptr, OnTableAction, 0);
	table.Initialise();
	constexpr int ROW_COUNT = 40;
	for (int i = 0; i < ROW_COUNT; ++i)
	{
		auto* row = new PGUIRowData(columnCount, valueCounts.data(), GetItemState(i));
		for (int column = 0; column < columnCount; ++column)
			SetTexts(row->GetParameterValues(column), styles[static_cast<size_t>(column)], i * 10 + column);
		if (i % 5 == 1)
			row->RemoveState(columnCount - 1, TGUIWidget::STATE_ENABLED);
		table.AddItem(row);
	}
	table.SetFixedSize(520, 240); // the original crashes if no row is visible
	table.Layout(-1, -1);
	table.Pack();
	LogTable(table);
	player.Paint();

	table.RequestFocus();
	for (const int doodad : {DOWN, DOWN, SELECT, RIGHT, UP, SELECT, LEFT, UP, UP, WHEEL_DOWN, WHEEL_UP})
		player.Press(doodad);
	LogTable(table);
	for (int i = 0; i < ROW_COUNT; ++i)
		player.Press(DOWN);
	LogTable(table);
	player.Paint();
	ForPointsIn(table, [&](int x, int y) { player.Click(x, y); });
	LogTable(table);
	table.EnsureVisible(GetRow(table, 1));
	LogTable(table);
	table.EnsureVisible(GetRow(table, ROW_COUNT - 2));
	LogTable(table);
	table.SelectItem(GetRow(table, 7));
	table.RemoveItem(GetRow(table, 7));
	table.EnsureVisible(GetRow(table, 0));
	table.RemoveItem(GetRow(table, 0));
	table.RemoveItem(GetRow(table, ROW_COUNT - 3));
	LogTable(table);
	table.SetSelectionMode(PGUITableBox::SELECTION_DISABLED);
	for (const int doodad : {SELECT, UP, SELECT, UP, SELECT, UP, SELECT})
		player.Press(doodad);
	table.SetHoverSelectMode(true);
	ForPointsIn(table, [&](int x, int y) { player.MovePointer(x, y); });
	LogTable(table);
	table.SetEnabled(false);
	player.Paint();
	table.SetEnabled(true);
	table.RemoveAllItems();
	LogTable(table);
	player.Press(DOWN);
	player.Press(SELECT);
	table.Flush();
	LogTable(table);
	player.Paint();
}

bool TSTDCALL OnSliderValue(void*, PGUISliderBar*, PPropertyValue* value)
{
	Log("slider value %a\n", value->GetFloat());
	return true;
}

void UseSlider(Player& player, PGUISliderBar& slider)
{
	Log("slider '%s' %a to %a step %a at %a\n", GetName(slider), slider.GetMinimumValue(), slider.GetMaximumValue(),
	    slider.GetStepValue(), slider.GetCurrentValue());
	TListener<void, PGUISliderBar, PPropertyValue> listener;
	listener.Connect(slider.GetValueEmitter(), nullptr, OnSliderValue, 0);
	slider.RequestFocus();
	for (const int doodad : {RIGHT, DOWN, LEFT, UP, UP, WHEEL_UP, WHEEL_DOWN})
		player.Press(doodad);
	// The original divides by zero for these.
	if (slider.GetMinimumValue() == slider.GetMaximumValue() || slider.GetWidth() <= 0 || slider.GetHeight() <= 0)
		return;
	ForPointsIn(slider, [&](int x, int y) { player.Click(x, y); });
	slider.SetRange(-3.0f, 11.0f);
	slider.SetStepValue(1.25f);
	for (const float value : {-7.0f, 0.3f, 5.0f, 20.0f})
	{
		slider.SetCurrentValue(value);
		slider.Pack();
		Log("value %a, more %d, less %d\n", slider.GetCurrentValue(), slider.IsCanIncrement(), slider.IsCanDecrement());
		player.Press(RIGHT);
		player.Press(LEFT);
	}
	player.Paint();
}

bool TSTDCALL OnMenuAction(void*, PGUIMenuTree*, PGUIMenuTree::ActionEvent* event)
{
	static int s_iCount = 0;
	event->m_bAccepted = ++s_iCount % 3 != 0;
	Log("menu action, accepted %d\n", event->m_bAccepted);
	return true;
}

bool TSTDCALL OnMenuClose(void*, PGUIMenuTree* tree, PGUIMenuTree::CloseEvent* event)
{
	Log("menu closes: %d, open %d\n", event->m_iReason, tree->IsInvoked());
	if (tree->IsInvoked())
		tree->CancelMenu();
	return true;
}

// All items of the menu, for their numbers in the log.
std::vector<const PGUIMenuTreeItem*> g_aMenuItems;

int GetNumber(const PGUIMenuTreeItem* item)
{
	const auto found = std::find(g_aMenuItems.begin(), g_aMenuItems.end(), item);
	return found != g_aMenuItems.end() ? static_cast<int>(found - g_aMenuItems.begin()) : -1;
}

bool TSTDCALL OnMenuSelection(void*, PGUIMenuTree*, PGUIMenuTree::SelectionEvent* event)
{
	Log("menu selects %d\n", GetNumber(event->m_pItem));
	return true;
}

void AddMenu(PGUIMenuTreeItem& menu, int depth)
{
	const int count = depth == 0 ? 3 : 2 + static_cast<int>(g_aMenuItems.size()) % 5;
	for (int i = 0; i < count; ++i)
	{
		auto* item = new PGUIMenuTreeItem(menu.GetStyle(), menu.GetStyle()->GetParameterCount(), GetItemState(i));
		const int number = static_cast<int>(g_aMenuItems.size());
		if (number % 11 == 5)
			item->RemoveState(TGUIWidget::STATE_VISIBLE);
		SetTexts(item->GetParameterValues(), menu.GetStyle()->GetCurrentItemStyle(), number);
		menu.AddItem(item);
		g_aMenuItems.push_back(item);
		if (depth == 0 || (depth < 3 && i % 3 != 1))
			AddMenu(*item, depth + 1);
	}
}

bool TSTDCALL LogItem(PGUIMenuTreeItem* item, void* what)
{
	Log("%s %d state %x children %d\n", static_cast<const char*>(what), GetNumber(item), item->GetState(),
	    item->GetChildren().Count());
	return item->GetState() != TGUIWidget::STATE_VISIBLE;
}

void LogMenu(TGUIScreen& screen, PGUIMenuTree& tree)
{
	Log("open %d selected %d\n", tree.IsInvoked(), GetNumber(tree.GetSelectedItem()));
	LogWidget("current menu", tree.GetCurrentMenu());
	LogWidget("focus", screen.GetFocusedWidget());
	LogTree("screen", screen);
}

struct MenuNames
{
	const char* m_szItem;
	const char* m_szSelected;
	const char* m_szNextItem;
	const char* m_szPrevious;
	const char* m_szCurrent;
	const char* m_szNext;
};

void UseMenu(TGUIInterface& gui, TGUIScreen& screen, Player& player, const MenuNames& names)
{
	Log("== menu %s\n", names.m_szCurrent);
	auto* tree = new PGUIMenuTree;
	tree->SetInterface(&gui);
	tree->SetScreen(&screen);
	tree->SetScreenMargins(20, 30, 40, 50);
	PGUIMenuTreeItemStyle* style = tree->CreateMenuStyleGroup(names.m_szItem, names.m_szSelected, names.m_szNextItem,
	                                                          names.m_szPrevious, names.m_szCurrent, names.m_szNext);
	TListener<void, PGUIMenuTree, PGUIMenuTree::ActionEvent> action;
	TListener<void, PGUIMenuTree, PGUIMenuTree::CloseEvent> close;
	TListener<void, PGUIMenuTree, PGUIMenuTree::SelectionEvent> selection;
	action.Connect(tree->GetActionEmitter(), nullptr, OnMenuAction, 0);
	close.Connect(tree->GetCloseEmitter(), nullptr, OnMenuClose, 0);
	selection.Connect(tree->GetSelectionEmitter(), nullptr, OnMenuSelection, 0);
	PGUIMenuTreeItem* root = tree->GetRootItem();
	root->SetStyle(style);
	g_aMenuItems = {root};
	AddMenu(*root, 0);
	char before[] = "before";
	root->RecurseTree(LogItem, nullptr, LogItem, before);

	for (int i = 0; i < 3; ++i)
	{
		Log("invoked: %d\n", tree->InvokeMenu(i, 300, 200 + i * 100));
		LogMenu(screen, *tree);
		player.Paint();
		player.Press(DOWN); // nothing is selected yet
		tree->SetSelectedItem(root->FindChildItem(i)->ChooseChildItem());
		LogMenu(screen, *tree);
		player.Paint();
		for (const int doodad : {DOWN, RIGHT, DOWN, UP, UP, RIGHT, LEFT, SELECT, DOWN, SELECT, DOWN, BACK})
		{
			player.Press(doodad);
			LogMenu(screen, *tree);
		}
		player.Paint();
		if (!tree->IsInvoked())
			tree->InvokeMenu(i, 0, 0);
		for (int step = 0; step < 40; ++step)
		{
			player.MovePointer(step * 97 % 640, step * 61 % 480);
			Log("selected %d\n", GetNumber(tree->GetSelectedItem()));
		}
		LogMenu(screen, *tree);
		for (int step = 0; step < 24 && tree->IsInvoked(); ++step)
		{
			const float angle = 0.4f * static_cast<float>(step);
			const float length = step % 5 == 0 ? 0.6f : 0.95f;
			player.MoveStick(STICKS[step % 4], std::cos(angle) * length, std::sin(angle) * length);
			Log("selected %d\n", GetNumber(tree->GetSelectedItem()));
		}
		LogMenu(screen, *tree);
		for (int step = 0; step < 30 && tree->IsInvoked(); ++step)
			player.Click(320 + step * 53 % 300, 60 + step * 37 % 400);
		LogMenu(screen, *tree);
		if (!tree->IsInvoked())
			tree->InvokeMenu(i, 100, 100);
		player.Click(1, 1, POINTER_BUTTON_2);
		Log("open %d\n", tree->IsInvoked());
		if (tree->IsInvoked())
			tree->CancelMenu();
	}

	PGUIMenuTreeItem* deep = root->FindChildItem(0)->FindChildItem(0)->FindChildItem(0);
	if (deep != nullptr)
	{
		Log("parent %d %d\n", root->IsParentOf(deep), deep->IsParentOf(root));
		tree->PropagateState(TGUIWidget::STATE_SELECTED, TGUIWidget::STATE_SELECTED, deep, root);
	}
	Log("state %x\n", tree->PropagateState(TGUIWidget::STATE_ENABLED, root));
	char after[] = "after";
	tree->RecurseTree(nullptr, LogItem, nullptr, after);
	PGUIMenuTree* clone = tree->Clone();
	char cloned[] = "clone";
	clone->RecurseTree(LogItem, nullptr, nullptr, cloned);
	delete clone;

	auto* bar = new PGUIMenuBar;
	bar->Create(&gui, nullptr, MakeName("bar"));
	bar->SetFixedSize(500, 40);
	bar->SetMenuTree(tree);
	screen.AddWidget(bar, false);
	bar->SetRootItem(root);
	LogTree("bar", *bar);
	bar->SetSelectedItem(root->FindChildItem(1));
	LogTree("bar", *bar);
	LogWidget("button", bar->GetSelectedButton());
	player.Paint();
	for (int i = 0; i < bar->GetChildCount(); ++i)
		Log("shows %d\n", GetNumber(bar->FindItemData(bar->FindIndexedChild(i))));
	ForPointsIn(*bar, [&](int x, int y) { player.Click(x, y); });
	LogMenu(screen, *tree);
	if (tree->IsInvoked())
		tree->CancelMenu();
	screen.RemoveWidget(bar);
	delete bar;
	tree->FlushOldDialogs();
	LogMenu(screen, *tree);
	action.Disconnect();
	close.Disconnect();
	selection.Disconnect();
	delete tree;
}

} // namespace

void UseWidgets(TGUIScreen& screen, DisplayContext& context, const TGUIWidget& original)
{
	Player player(screen, context);
	const auto use = [&](TGUIWidget& dialog)
	{
		screen.AddWidget(&dialog, false);
		dialog.SetState(TGUIWidget::STATE_VISIBLE, TGUIWidget::STATE_VISIBLE);
		dialog.SetSize(620, 460);
		dialog.Layout(620, 460);
		dialog.Pack();
		for (TGUIWidget* widget : GetTree(dialog))
			if (widget->IsA(PGUISliderBar::m_sClass))
				UseSlider(player, *static_cast<PGUISliderBar*>(widget));
		for (TGUIWidget* widget : GetTree(dialog))
			if (widget->IsA(PGUIListBox::m_sClass))
				UseList(player, *static_cast<PGUIListBox*>(widget), true);
		for (TGUIWidget* widget : GetTree(dialog))
			if (widget->IsA(PGUITableBox::m_sClass))
				UseTable(player, *static_cast<PGUITableBox*>(widget));
		screen.RemoveWidget(&dialog);
	};
	TGUIWidget* dialog = original.Clone();
	const Widgets widgets = GetTree(*dialog);
	const bool isUsed = std::any_of(widgets.begin(), widgets.end(),
	                                [](const TGUIWidget* widget)
	                                {
		                                return widget->IsA(PGUISliderBar::m_sClass) ||
		                                       widget->IsA(PGUIListBox::m_sClass) ||
		                                       widget->IsA(PGUITableBox::m_sClass);
	                                });
	if (isUsed)
	{
		Log("== use %s\n", GetName(original));
		use(*dialog);
	}
	delete dialog;
}

void UseMenus(TGUIInterface& gui, TGUIScreen& screen, DisplayContext& context)
{
	// The original crashes if a disc menu is also the template of the next menu, and with the game's
	// "HistoryMenuDialog", which has no "_MenuBucket".
	constexpr MenuNames MENUS[] = {
	    {"CurrentDiscItem", "CurrentDiscItemSelected", "CurrentDiscItemNoIcon", "", "CurrentDiscMenu", ""},
	    {"CurrentDiscItemNoIcon", "CurrentDiscItemNoIconSelected", "CurrentDiscItemNoIcon", "", "CurrentDiscMenu",
	     "NextMenuTemplate"},
	    {"CurrentItem", "CurrentItemSelected", "NextItem", "CurrentMenu", "CurrentMenu", "NextMenuTemplate"},
	    {"CurrentItem", "CurrentItemSelected", "NextItem", "CurrentPopupMenu", "CurrentPopupMenu", "CurrentPopupMenu"},
	};
	Player player(screen, context);
	for (const MenuNames& names : MENUS)
		UseMenu(gui, screen, player, names);
}

} // namespace jpog::test

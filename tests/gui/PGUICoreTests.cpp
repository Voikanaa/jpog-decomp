#include "gui/Player.h"
#include "gui/TestGui.h"
#include "pguicore/PGUIGridLayout.h"
#include "pguicore/PGUIListBox.h"
#include "pguicore/PGUIListItem.h"
#include "pguicore/PGUIMenuDialog.h"
#include "pguicore/PGUIMenuTree.h"
#include "pguicore/PGUIPushButton.h"
#include "pguicore/PGUISliderBar.h"
#include "pguicore/PGUIStackLayout.h"
#include "pguicore/PGUITableBox.h"

#include <doctest/doctest.h>
#include <string>
#include <vector>

// These need no game files; gui_comparison compares the same classes with the original.

using namespace jpog::test;
using namespace Toshi;

namespace
{

// The widget classes a GUI file only has the names of. This makes linkers keep them.
const TClass* const CLASSES[] = {&PGUIDialog::m_sClass, &PGUIGridLayout::m_sClass, &PGUIStackLayout::m_sClass,
                                 &PGUIPushButton::m_sClass, &PGUISliderBar::m_sClass};

const std::string STYLES = R"([texturesections]
Box	Pictures	0	0	40	20	0	false	false	false;

)";

// Its widgets have the size of the picture, or fill the space there is.
std::string MakeStyle(const char* name, const char* widget, bool fills = true)
{
	return std::string("[style]\ntype = TGUIStyle;\nname = ") + name + ";\nwidget = " + widget +
	       (fills ? ";" : ";\nwidgetprop {\nsizemode_vert = preferred;\n}") + R"(
component[background] {
	state {
		component {
			type = TGUIIconComponent;
			element[icon] {
				fillx = none;
				filly = none;
				texture {
					name = Box;
				}
			}
		}
	}
}

)";
}

std::string MakeDialog(const std::string& content)
{
	return "[dialog]\ntype = PGUIDialog;\nname = Dialog;\nplacemode = managed;\nsizemode_horiz = fixed;\n"
	       "sizemode_vert = fixed;\nwidth = 200;\nheight = 100;\nxpos = 10;\nypos = 20;\nEnabled = true;\n"
	       "Visible = true;\n" +
	       content;
}

std::string MakeWidget(const char* type, const char* name, int width, int height, const std::string& content)
{
	return std::string("widget {\ntype = ") + type + ";\nname = " + name +
	       ";\nplacemode = managed;\nsizemode_horiz = fixed;\nsizemode_vert = fixed;\nwidth = " +
	       std::to_string(width) + ";\nheight = " + std::to_string(height) + ";\nEnabled = true;\nVisible = true;\n" +
	       content + "}\n";
}

const std::string STACK = "layout {\ntype = PGUIStackLayout;\nflow = horizontal;\njustifyhoriz = left;\n"
                          "justifyvert = top;\npadx = 5;\npady = 5;\n}\n";

template <class Widget> Widget& Find(TGUIWidget* dialog, const char* name)
{
	TGUIWidget* widget = dialog->FindNamedChild(Name(name));
	REQUIRE(widget != nullptr);
	REQUIRE(widget->IsA(Widget::m_sClass));
	return *static_cast<Widget*>(widget);
}

constexpr unsigned int USABLE = TGUIWidget::STATE_VISIBLE | TGUIWidget::STATE_ENABLED;

} // namespace

TEST_SUITE("PGUICore")
{
	TEST_CASE("classes")
	{
		for (const TClass* type : CLASSES)
			CHECK(TClass::Find(type->GetName(), &TGUIDeserialisable::m_sClass) == type);
	}

	TEST_CASE("stack and grid layouts")
	{
		const TemporaryFolder folder("jpog_pgui_layouts");
		const std::string boxes =
		    MakeWidget("PGUIPanel", "First", 30, 20, "") + MakeWidget("PGUIPanel", "Second", 50, 10, "");
		{
			TestGui gui(folder);
			REQUIRE(gui.Load(MakeDialog(STACK + boxes)));
			CHECK(gui.m_oLastError == "");
			TGUIWidget* dialog = gui.Show();
			const auto& first = Find<PGUIPanel>(dialog, "First");
			const auto& second = Find<PGUIPanel>(dialog, "Second");
			CHECK(second.GetXPos() == first.GetXPos() + 30 + 5);
			CHECK(second.GetYPos() == first.GetYPos());
		}
		TestGui gui(folder);
		const char* grid = "layout {\ntype = PGUIGridLayout;\ncolumns = 1;\nrows = 2;\npady = 3;\n}\n";
		REQUIRE(gui.Load(MakeDialog(grid + boxes)));
		TGUIWidget* dialog = gui.Show();
		CHECK(Find<PGUIPanel>(dialog, "Second").GetYPos() > Find<PGUIPanel>(dialog, "First").GetYPos());
	}

	TEST_CASE("slider bar")
	{
		const TemporaryFolder folder("jpog_pgui_slider");
		TestGui gui(folder);
		REQUIRE(gui.Load(STYLES + MakeStyle("Slider", "PGUISliderBar") +
		                 MakeDialog(STACK + MakeWidget("PGUISliderBar", "Volume", 100, 20,
		                                               "orientation = horizontal;\nvaluemin = 0f;\nvaluemax = 4f;\n"
		                                               "valuestep = 1f;\nvaluecurr = 2f;\nstyle = Slider;\n"))));
		CHECK(gui.m_oLastError == "");
		auto& slider = Find<PGUISliderBar>(gui.Show(), "Volume");
		CHECK(slider.GetCurrentValue() == 2.0f);
		slider.RequestFocus();
		Player player(*gui.m_pScreen, gui.m_oDisplay);
		player.Press(RIGHT); // also repeats once
		CHECK(slider.GetCurrentValue() == 4.0f);
		CHECK_FALSE(slider.IsCanIncrement());
		player.Press(LEFT);
		CHECK(slider.GetCurrentValue() == 2.0f);
		slider.SetCurrentValue(9.0f);
		CHECK(slider.GetCurrentValue() == 4.0f);

		// The original divides by zero.
		slider.SetRange(1.0f, 1.0f);
		slider.Pack();
		player.Click(10 + slider.GetXPos() + 20, 20 + slider.GetYPos() + 5);
		CHECK(slider.GetCurrentValue() == 1.0f);
	}

	TEST_CASE("list box")
	{
		const TemporaryFolder folder("jpog_pgui_list");
		TestGui gui(folder);
		REQUIRE(gui.Load(STYLES + MakeStyle("List", "PGUIListBox") + MakeStyle("Item", "PGUIListItem", false) +
		                 MakeDialog(STACK + MakeWidget("PGUIListBox", "Dinosaurs", 100, 60,
		                                               "orientation = vertical;\nselectionmode = Enabled;\n"
		                                               "style = List;\nlistitemstyle = Item;\n"))));
		CHECK(gui.m_oLastError == "");
		auto& list = Find<PGUIListBox>(gui.Show(), "Dinosaurs");
		std::vector<PGUIItemData*> items;
		for (int i = 0; i < 6; ++i)
		{
			items.push_back(new PGUIItemData(0, i != 1 ? USABLE : TGUIWidget::STATE_VISIBLE));
			list.AddItem(items.back());
		}
		list.Pack();
		list.RefreshItemList();
		CHECK(list.GetSelectedItem() == items[0]);
		CHECK(list.IsItemVisible(items[2]));
		CHECK_FALSE(list.IsItemVisible(items[3])); // three of 20 fit
		CHECK(list.IsScrollableForward());
		CHECK_FALSE(list.IsScrollableBackward());

		list.RequestFocus();
		Player player(*gui.m_pScreen, gui.m_oDisplay);
		player.Press(DOWN);
		CHECK(list.GetSelectedItem() == items[2]);
		list.SelectItem(items[5]);
		CHECK(list.IsItemVisible(items[5]));
		CHECK_FALSE(list.IsScrollableForward());
		CHECK(list.IsScrollableBackward());

		// At the end, removing an item brings the one before the visible ones into sight. The original crashes if that
		// is the removed one.
		list.RemoveItem(items[2]);
		CHECK(list.GetSelectedItem() == items[5]);
		CHECK(list.IsItemVisible(items[1]));
		CHECK_FALSE(list.IsItemVisible(items[5]));
		list.RemoveItem(items[5]);
		CHECK(list.GetSelectedItem() == items[4]);
		list.EnsureVisible(nullptr); // the original never returns
		list.RemoveAllItems();
		CHECK(list.GetSelectedItem() == nullptr);
		player.Press(DOWN);
		CHECK(list.GetSelectedItem() == nullptr);
	}

	TEST_CASE("table box")
	{
		const TemporaryFolder folder("jpog_pgui_table");
		TestGui gui(folder);
		const std::string cell = MakeWidget("PGUIPanel", "Heading", 80, 20, "") +
		                         MakeWidget("PGUIPushButton", "Cell", 80, 20, "style = Cell;\n");
		REQUIRE(
		    gui.Load(STYLES + MakeStyle("Table", "PGUITableBox") + MakeStyle("Cell", "PGUIPushButton") +
		             MakeDialog(STACK + MakeWidget("PGUITableBox", "Visitors", 100, 80,
		                                           "columns = 1;\nselectionmode = Enabled;\nstyle = Table;\n"
		                                           "layout {\ntype = PGUIGridLayout;\ncolumns = 1;\nrows = 2;\n}\n" +
		                                               cell))));
		CHECK(gui.m_oLastError == "");
		auto& table = Find<PGUITableBox>(gui.Show(), "Visitors");
		table.Initialise();
		CHECK(table.GetColumnCount() == 1);
		std::vector<PGUIRowData*> rows;
		const int valueCounts[] = {0};
		for (int i = 0; i < 8; ++i)
		{
			rows.push_back(new PGUIRowData(1, valueCounts, USABLE));
			table.AddItem(rows.back());
		}
		table.Layout(-1, -1);
		table.Pack();
		table.RefreshItemList();
		CHECK(table.GetSelectedItem() == rows[0]);
		CHECK(table.IsItemVisible(rows[0]));
		CHECK_FALSE(table.IsItemVisible(rows[7]));
		table.RequestFocus();
		Player player(*gui.m_pScreen, gui.m_oDisplay);
		player.Press(DOWN); // also repeats once
		CHECK(table.GetSelectedItem() == rows[2]);
		table.SelectItem(rows[7]);
		CHECK(table.IsItemVisible(rows[7]));
		for (PGUIRowData* row : rows)
			table.RemoveItem(row);
		CHECK(table.GetSelectedItem() == nullptr);
		table.Flush();
	}

	TEST_CASE("menus")
	{
		const TemporaryFolder folder("jpog_pgui_menus");
		TestGui gui(folder);
		const std::string bucket = MakeWidget("PGUIPanel", "\"_MenuBucket\"", 100, 80,
		                                      "layout {\ntype = PGUIStackLayout;\nflow = vertical;\n}\n");
		std::string menu = MakeDialog(STACK + bucket);
		menu.replace(menu.find("PGUIDialog"), 10, "PGUIMenuDialog");
		REQUIRE(gui.Load(STYLES + MakeStyle("MenuItem", "PGUIPushButton") + menu));
		CHECK(gui.m_oLastError == "");

		PGUIMenuTree tree;
		tree.SetInterface(gui.m_pInterface);
		tree.SetScreen(gui.m_pScreen);
		auto* style = tree.CreateMenuStyleGroup("MenuItem", "MenuItem", "MenuItem", "", "Dialog", "");
		REQUIRE(style != nullptr);
		const auto add = [style](PGUIMenuTreeItem* parent)
		{
			auto* item = new PGUIMenuTreeItem(style, 0, USABLE);
			parent->AddItem(item);
			return item;
		};
		PGUIMenuTreeItem* build = add(tree.GetRootItem());
		PGUIMenuTreeItem* fences = add(build);
		PGUIMenuTreeItem* paths = add(build);
		PGUIMenuTreeItem* electric = add(fences);
		CHECK(build->IsParentOf(electric));
		CHECK(build->FindChildItem(1) == paths);

		REQUIRE(tree.InvokeMenu(build, 50, 50));
		CHECK(tree.IsInvoked());
		CHECK(tree.GetCurrentMenu() != nullptr);
		CHECK(tree.GetSelectedItem() == nullptr); // until the player moves
		tree.SetSelectedItem(fences);
		tree.ScrollMenu(1);
		CHECK(tree.GetSelectedItem() == paths);
		tree.ScrollMenu(-1);
		tree.DescendMenu();
		CHECK(tree.GetSelectedItem() == electric);
		tree.AscendMenu();
		CHECK(tree.GetSelectedItem() == fences);
		tree.CancelMenu();
		CHECK_FALSE(tree.IsInvoked());

		// The original keeps pointers to the deleted items.
		tree.Reset();
		CHECK(tree.GetSelectedItem() == nullptr);
		CHECK(tree.GetRootItem()->GetChildren().Count() == 0);
	}
}

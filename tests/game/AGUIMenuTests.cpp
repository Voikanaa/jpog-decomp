#include "game/AGUIMenu.h"
#include "game/StateFixture.h"
#include "game/TestParkManagers.h"
#include "game/TestParkState.h"
#include "game/TestUnit.h"
#include "game/UnitFiles.h"
#include "gui/TestGui.h"
#include "pguicore/PGUIDialog.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/gui/TGUITextureSection.h"
#include "toshi/kernel/TSystem.h"

#include <doctest/doctest.h>
#include <fstream>
#include <string>

using jpog::test::Name;
using Toshi::TGUIWidget;

namespace
{

// Menus without a language file: only what has a text of its own can be told apart.
class MenuFixture
{
public:
	MenuFixture() : m_oFolder("jpog_menus"), m_oGui((jpog::test::SetGameFolder(m_oFolder.Get()), m_oFolder))
	{
		REQUIRE(
		    m_oGui.Load("[texturesections]\nMenu_Park_Rides_Icon\tPictures\t0\t0\t40\t20\t0\tfalse\tfalse\tfalse;\n"
		                "Menu_Park_Close\tPictures\t0\t0\t40\t20\t0\tfalse\tfalse\tfalse;\n\n"
		                "[style]\ntype = TGUIStyle;\nname = Label;\nwidget = PGUIDialog;\nparam = {text};\n\n"
		                "[dialog]\ntype = PGUIDialog;\nname = Dialog;\n"
		                "widget {\ntype = PGUIDialog;\nstyle = Label;\nname = Heading;\ntext = \"Research\";\n}\n"));
		m_oGui.GetDialog()->FindNamedChild("Heading")->SetParameter(
		    0, Toshi::TSystem::GetLocale()->GetTemporary(Toshi::TWString("Research")));
		jpog::test::g_pGuiInterface = m_oGui.m_pInterface;
		m_oMenu.SetInterface(m_oGui.m_pInterface);
		m_pStyle = m_oMenu.CreateItemStyleGroup("Label", "Label", "Label");
		m_pPlainStyle = m_oMenu.CreateItemStyleGroup("Label", "Label", "Label");
	}
	~MenuFixture() { jpog::test::g_pGuiInterface = nullptr; }

	bool Load(const std::string& text)
	{
		std::ofstream(m_oFolder.Get() / "menu.ini", std::ios::binary) << text;
		return m_oMenu.Load("local:menu.ini", m_pStyle, m_pPlainStyle);
	}
	AGUIMenuItem& Find(const char* command)
	{
		AGUIMenuItem* item = m_oMenu.FindItemByCommand(Name(command), true);
		REQUIRE(item);
		return *item;
	}

	jpog::test::StatePark m_oPark;
	jpog::test::TemporaryFolder m_oFolder;
	jpog::test::TestGui m_oGui;
	AGUIMenu m_oMenu;
	PGUIMenuTreeItemStyle* m_pStyle;
	PGUIMenuTreeItemStyle* m_pPlainStyle; // for items without a picture
};

std::string GetText(AGUIMenuItem& item)
{
	return Toshi::TCString(item.GetParameterValues()[0].GetTLString().GetLocalisedString()).GetString(0);
}

} // namespace

TEST_SUITE("AGUIMenu")
{
	TEST_CASE("loads the items of a file")
	{
		MenuFixture fixture;
		REQUIRE(fixture.Load("menu[Park] {\nsubmenu[Rides] {\ncommand = Open;\nlabel[Icon] = \"Soon\";\n}\n"
		                     "command = Close;\ndialog = Dialog;\n}\n"));
		AGUIMenuItem& menu = fixture.Find("Park");
		CHECK(menu.GetType() == AGUIMenuItem::ITEM_MENU);
		CHECK(menu.GetStyle() == fixture.m_pStyle);
		CHECK(menu.GetState() == (TGUIWidget::STATE_VISIBLE | TGUIWidget::STATE_ENABLED));

		AGUIMenuItem& rides = fixture.Find("Park_Rides");
		CHECK(rides.GetType() == AGUIMenuItem::ITEM_MENU);
		CHECK(rides.GetStyle() == fixture.m_pPlainStyle);
		AGUIMenuItem& open = fixture.Find("Open");
		CHECK(open.GetType() == AGUIMenuItem::ITEM_COMMAND);
		CHECK(open.GetStyle() == fixture.m_pPlainStyle);

		AGUIMenuItem& close = fixture.Find("Close");
		CHECK(close.GetStyle() == fixture.m_pStyle);
		CHECK(close.GetParameterValues()[1].GetTObject() ==
		      fixture.m_oGui.m_pInterface->FindTextureSection(Name("Menu_Park_Close")));

		AGUIMenuItem& dialog = fixture.Find("Dialog");
		CHECK(dialog.GetType() == AGUIMenuItem::ITEM_DIALOG);
		CHECK(GetText(dialog) == "Research");

		// Labels can't be used.
		auto& label = static_cast<AGUIMenuItem&>(*rides.GetChildren().Last());
		CHECK(label.GetType() == AGUIMenuItem::ITEM_LABEL);
		CHECK(GetText(label) == "Soon");
		CHECK(label.GetState() == TGUIWidget::STATE_VISIBLE);
		CHECK(label.GetCommand().IsEmpty());

		// Only a recursive search finds items of a menu.
		CHECK(fixture.m_oMenu.FindItemByCommand(Name("Park"), false) == &menu);
		CHECK(fixture.m_oMenu.FindItemByCommand(Name("Close"), false) == nullptr);
	}

	TEST_CASE("files with errors")
	{
		MenuFixture fixture;
		CHECK_FALSE(fixture.m_oMenu.Load("local:nothing.ini", fixture.m_pStyle, fixture.m_pPlainStyle));
		CHECK_FALSE(fixture.Load("list[Park] {\n}\n"));
		CHECK_FALSE(fixture.Load("menu[Park] = 1;\n"));
		// The rest of a menu is left out, which nobody is told.
		CHECK(fixture.Load("menu[Park] {\ncommand = Open;\ndialog = Nothing;\ncommand = Close;\n}\n"));
		fixture.Find("Open");
		CHECK(fixture.m_oMenu.FindItemByCommand(Name("Close"), true) == nullptr);
	}

	TEST_CASE("units")
	{
		MenuFixture fixture;
		REQUIRE(fixture.Load("menu[Park] {\nunit = kiosk;\n}\n"));
		AGUIMenuItem& kiosk = fixture.Find("kiosk");
		CHECK(kiosk.GetType() == AGUIMenuItem::ITEM_UNIT);
		CHECK(GetText(kiosk).empty());
		CHECK(kiosk.GetState() == TGUIWidget::STATE_VISIBLE); // there is no such type yet
	}

	TEST_CASE("hints for the kind of mission")
	{
		MenuFixture fixture;
		REQUIRE(fixture.Load("menu[Park] {\ncommand = Open;\n}\n"));
		const Toshi::TLString hints[] = {Toshi::TSystem::GetLocale()->GetTemporary(Toshi::TWString("park")),
		                                 Toshi::TSystem::GetLocale()->GetTemporary(Toshi::TWString("site B"))};
		auto* item = new AGUIMenuItem(fixture.m_pStyle, Name("Hint"), const_cast<Toshi::TLString*>(hints),
		                              PPropertyValue(), AGUIMenuItem::ITEM_COMMAND, 5);
		fixture.Find("Park").AddItem(item);
		jpog::test::g_bMissionSiteB = true;
		fixture.m_oMenu.RefreshHints();
		CHECK(item->GetHint() == hints[1]);
		jpog::test::g_bMissionSiteB = false;
		fixture.m_oMenu.RefreshHints();
		CHECK(item->GetHint() == hints[0]);
	}
}

#include "game/AGUIInputContext.h"
#include "game/AGameState.h"
#include "game/StateFixture.h"
#include "game/TestParkManagers.h"
#include "game/UnitFiles.h"
#include "gui/TestGui.h"
#include "pguicore/PGUIDialog.h"
#include "pguicore/PGUIMenuDialog.h"
#include "pguicore/PGUIMenuTree.h"
#include "pguicore/PGUIPanel.h"
#include "pguicore/PGUIPushButton.h"
#include "pguicore/PGUIStackLayout.h"
#include "toshi/gui/TGUIWidgetAction.h"
#include "toshi/kernel/TSystem.h"

#include <doctest/doctest.h>
#include <string>
#include <vector>

using Commands = AGUICommands;
using Toshi::TClass;
using Toshi::TGUIWidget;

namespace
{

// Remembers the commands it gets.
class CommandState : public AGameState
{
public:
	bool ProcessCommand(Commands::eSimJPCommandEnum command, TGUIWidget* widget) override
	{
		m_aCommands.push_back(command);
		m_pWidget = widget;
		return true;
	}

	std::vector<int> m_aCommands;
	TGUIWidget* m_pWidget = nullptr;
};

std::string ButtonStyle(const char* name)
{
	return std::string("[style]\ntype = TGUIStyle;\nname = ") + name +
	       ";\nwidget = PGUIPushButton;\nparam = {text};\n\n";
}

// A screen with four buttons, "Button0" to "Button3", for the commands of a state.
class ContextFixture
{
public:
	ContextFixture() : m_oFolder("jpog_input_context"), m_oGui((jpog::test::SetGameFolder(m_oFolder.Get()), m_oFolder))
	{
		// Uses the classes that the text only names, or the linker drops them.
		for (const TClass* used :
		     {&PGUIPushButton::m_sClass, &PGUIMenuDialog::m_sClass, &PGUIPanel::m_sClass, &PGUIStackLayout::m_sClass})
			REQUIRE(TClass::Find(used->GetName(), nullptr) == used);
		std::string buttons;
		for (int i = 0; i < AGUIGameHUD::CONTEXT_BUTTON_COUNT; ++i)
			buttons += "widget {\ntype = PGUIPushButton;\nstyle = CurrentItem;\nname = Button" + std::to_string(i) +
			           ";\nVisible = true;\n}\n";
		REQUIRE(m_oGui.Load(ButtonStyle("CurrentItem") + ButtonStyle("CurrentItemSelected") + ButtonStyle("NextItem") +
		                    "[dialog]\ntype = PGUIDialog;\nname = Dialog;\nVisible = true;\n" + buttons +
		                    "\n[dialog]\ntype = PGUIMenuDialog;\nname = CurrentPopupMenu;\nEnabled = true;\n"
		                    "Visible = true;\nlayout {\ntype = PGUIStackLayout;\nflow = vertical;\n}\n"
		                    "widget {\ntype = PGUIPanel;\nname = \"_MenuBucket\";\nEnabled = true;\nVisible = true;\n"
		                    "layout {\ntype = PGUIStackLayout;\nflow = vertical;\n}\n}\n"));
		REQUIRE(m_oGui.m_oLastError == "");
		m_oContext.SetScreen(m_oGui.m_pScreen);
		m_oContext.Create();
		for (int i = 0; i < AGUIGameHUD::CONTEXT_BUTTON_COUNT; ++i)
			m_oContext.SetContextButton(i, 0x20010 + i, &GetButton(i), 0);
		m_pState = new CommandState();
		m_oStates->TransferControl(m_pState);
	}
	~ContextFixture() { jpog::test::g_iPauses = 0; }

	TGUIWidget& GetButton(int index)
	{
		return *m_oGui.GetDialog()->FindNamedChild(("Button" + std::to_string(index)).c_str());
	}
	std::string GetText(int index)
	{
		const Toshi::TLString text = GetButton(index).GetParameter(0).GetTLString();
		return Toshi::TCString(text.GetLocalisedString()).GetString(0);
	}
	void SetCommand(int button, Commands::eSimJPCommandEnum command, const char* text)
	{
		m_pState->GetHUDState().SetContextCommand(static_cast<AGUIGameHUD::ContextButton>(button), command,
		                                          Toshi::TSystem::GetLocale()->GetTemporary(Toshi::TWString(text)));
	}

	jpog::test::StateFixture m_oStates;
	jpog::test::TemporaryFolder m_oFolder;
	jpog::test::TestGui m_oGui;
	AGUIInputContext m_oContext;
	CommandState* m_pState;
};

} // namespace

TEST_SUITE("AGUIInputContext")
{
	TEST_CASE("the buttons show the commands of the state")
	{
		ContextFixture fixture;
		fixture.SetCommand(0, Commands::COMMAND_BUILD, "Build");
		fixture.SetCommand(1, Commands::COMMAND_CLOSE, "Close");
		fixture.m_oContext.UpdateStatusDisplay();
		CHECK(fixture.GetText(0) == "Build");
		CHECK(fixture.GetButton(0).IsEnabled());
		CHECK(fixture.GetText(1) == "Close");
		CHECK(fixture.GetButton(1).IsEnabled());
		CHECK(fixture.GetText(2).empty());
		CHECK_FALSE(fixture.GetButton(2).IsEnabled());

		fixture.SetCommand(0, Commands::COMMAND_NONE, "");
		fixture.m_oContext.UpdateStatusDisplay();
		CHECK(fixture.GetText(0).empty());
		CHECK_FALSE(fixture.GetButton(0).IsEnabled());

		// One that isn't there any more: the others move up.
		fixture.m_oContext.RemoveContextButton(&fixture.GetButton(0));
		fixture.SetCommand(0, Commands::COMMAND_SELECT, "Select");
		fixture.m_oContext.UpdateStatusDisplay();
		CHECK(fixture.GetText(0).empty());
		CHECK(fixture.GetText(1) == "Select");
	}

	TEST_CASE("a widget's action is a command")
	{
		ContextFixture fixture;
		TGUIWidget& button = fixture.GetButton(3);
		Toshi::TGUIWidgetAction* action =
		    AGUIInputContext::AddWidgetAction(&button, 0x20020, Commands::COMMAND_PARK_MANAGER);
		CHECK(action->GetCommandID() == Commands::COMMAND_PARK_MANAGER);
		CHECK(action->GetDoodadID() == 0x20020);
		fixture.m_oContext.FireWidgetAction(&button, action);
		CHECK(fixture.m_pState->m_aCommands == std::vector<int>{Commands::COMMAND_PARK_MANAGER});
		CHECK(fixture.m_pState->m_pWidget == &button);
		fixture.m_oContext.FireWidgetAction(
		    &button, AGUIInputContext::AddWidgetAction(&button, 0x20021, Commands::COMMAND_NONE));
		CHECK(fixture.m_pState->m_aCommands.size() == 1);
	}

	TEST_CASE("the pop-up menu")
	{
		ContextFixture fixture;
		AGUIInputContext& context = fixture.m_oContext;
		TGUIWidget& widget = fixture.GetButton(3);
		// It can't open without a command, or with only the way out.
		context.UpdateStatusDisplay();
		CHECK_FALSE(context.PopupContextMenu(&widget));
		fixture.SetCommand(1, Commands::COMMAND_CLOSE, "Close");
		context.UpdateStatusDisplay();
		CHECK_FALSE(context.PopupContextMenu(&widget));
		CHECK(jpog::test::g_iPauses == 0);

		fixture.SetCommand(0, Commands::COMMAND_BUILD, "Build");
		context.UpdateStatusDisplay();
		REQUIRE(context.PopupContextMenu(&widget));
		CHECK(jpog::test::g_iPauses == 1);
		// The commands don't change while it is open.
		fixture.SetCommand(0, Commands::COMMAND_SELECT, "Select");
		context.UpdateStatusDisplay();
		CHECK(fixture.GetText(0) == "Build");

		auto& menu = static_cast<PGUIMenuTree&>(*fixture.m_oGui.m_pScreen->GetInputManager());
		menu.SetSelectedItem(menu.GetRootItem()->FindChildItem(0)->FindChildItem(0));
		menu.SelectMenu();
		CHECK_FALSE(menu.IsInvoked());
		CHECK(fixture.m_pState->m_aCommands == std::vector<int>{Commands::COMMAND_BUILD});
		CHECK(fixture.m_pState->m_pWidget == &widget);
		CHECK(jpog::test::g_iPauses == 0);
		CHECK(fixture.GetText(0) == "Select");

		// The player goes back.
		REQUIRE(context.PopupContextMenu(&widget));
		menu.BackMenu();
		CHECK_FALSE(menu.IsInvoked());
		CHECK(fixture.m_pState->m_aCommands.size() == 1);
		CHECK(jpog::test::g_iPauses == 0);
	}
}

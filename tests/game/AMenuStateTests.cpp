#include "game/AMenuState.h"
#include "game/AMessagePopupState.h"
#include "game/AStartMenuState.h"
#include "game/AToolbarHudElement.h"
#include "game/GuiSystem.h"
#include "pguicore/PGUIMenuTreeItem.h"

#include <doctest/doctest.h>
#include <string>
#include <vector>

using Commands = AGUICommands;
using jpog::test::GuiSystem;
using jpog::test::Name;
using Toshi::TGUIWidget;

namespace
{

// A menu that remembers what was used.
class FenceMenu : public AMenuState
{
public:
	explicit FenceMenu(AGUIMenuItem* item) : AMenuState(AGUISystem::GetGUISystem()->GetMenu(), item) {}

	using AMenuState::PositionInfoPanel;

	bool m_bAccepts = true;
	std::vector<Toshi::TPCString> m_aUsed;
	std::vector<Toshi::TPCString> m_aSelected;
	MenuPosition m_ePosition = POSITION_TOP_LEFT;

protected:
	bool DoMenuPreCommand(AGUIMenuItem*) override { return m_bAccepts; }
	void DoMenuCommand(AGUIMenuItem* item) override { m_aUsed.push_back(item->GetCommand()); }
	void DoMenuChange(AGUIMenuItem* item) override
	{
		m_aSelected.push_back(item != nullptr ? item->GetCommand() : Toshi::TPCString());
	}
	MenuPosition GetMenuPosition() override { return m_ePosition; }
};

struct MenuFixture : GuiSystem
{
	AGUIMenuItem* Find(const char* command)
	{
		AGUIMenuItem* item = GetSystem().GetMenu()->FindItemByCommand(Name(command), true);
		REQUIRE(item != nullptr);
		return item;
	}
	template <class State> State* Show(State* state)
	{
		m_pState->TransferControl(state);
		GetStates().OnUpdate(0.1f);
		REQUIRE(&GetStates().GetCurrentGameState() == state);
		return state;
	}
	Commands::eSimJPCommandEnum GetCommand(int button)
	{
		return jpog::HudView{GetStates().GetCurrentGameState().GetHUDState()}.GetCommand(button);
	}
	// As the menu does when the player uses the selected item, or goes back.
	void Close(int action)
	{
		Toshi::TGUIActionEvent event{};
		event.m_iAction = action;
		GetSystem().GetMenu()->GetCloseEmitter()->Throw(&event);
	}
	void Use(const char* command)
	{
		GetSystem().GetMenu()->SetSelectedItem(Find(command));
		Close(0);
	}
};

} // namespace

TEST_SUITE("AMenuState")
{
	TEST_CASE("shows a menu and its hints")
	{
		MenuFixture fixture;
		auto* state = fixture.Show(new FenceMenu(fixture.Find("Fences")));
		AGUIMenu& menu = *fixture.GetSystem().GetMenu();
		CHECK(menu.IsInvoked());
		CHECK(state->GetHUDState().GetHUD() == static_cast<AGUIGameHUD::HUDComponents>(0x4A));
		CHECK(fixture.GetCommand(0) == Commands::COMMAND_BACK);

		menu.SetSelectedItem(fixture.Find("Gate"));
		REQUIRE_FALSE(state->m_aSelected.empty());
		CHECK(state->m_aSelected.back() == Name("Gate"));
		CHECK(fixture.GetCommand(2) == Commands::COMMAND_OK);
		fixture.Close(0);
		REQUIRE(state->m_aUsed.size() == 1);
		CHECK(state->m_aUsed[0] == Name("Gate"));

		PGUIMenuTree::PreSelectionEvent event{};
		event.m_pItem = fixture.Find("Gate");
		state->m_bAccepts = false;
		event.m_bAccepted = true;
		menu.GetPreSelectionEmitter()->Throw(&event);
		CHECK_FALSE(event.m_bAccepted);

		// The menu notices these itself.
		CHECK_FALSE(state->ProcessCommand(Commands::COMMAND_BACK, nullptr));
		CHECK_FALSE(state->ProcessCommand(Commands::COMMAND_CANCEL, nullptr));
		fixture.Close(1);
		fixture.GetStates().OnUpdate(0.1f);
		CHECK(&fixture.GetStates().GetCurrentGameState() == fixture.m_pState);
		CHECK_FALSE(menu.IsInvoked());
	}

	TEST_CASE("selects the same item again after another state")
	{
		MenuFixture fixture;
		auto* state = fixture.Show(new FenceMenu(fixture.Find("Fences")));
		AGUIMenu& menu = *fixture.GetSystem().GetMenu();
		menu.SetSelectedItem(fixture.Find("Gate"));
		auto* other = new jpog::test::HudState();
		state->TransferControl(other);
		fixture.GetStates().OnUpdate(0.1f);
		CHECK_FALSE(menu.IsInvoked());
		other->RemoveSelf();
		fixture.GetStates().OnUpdate(0.1f);
		CHECK(menu.IsInvoked());
		CHECK(menu.GetSelectedItem() == fixture.Find("Gate"));
	}

	TEST_CASE("a panel gets the right half of the screen")
	{
		MenuFixture fixture;
		auto* state = fixture.Show(new FenceMenu(fixture.Find("Fences")));
		TGUIWidget* panel = fixture.GetSystem().GetSkuDialog("Plain");
		state->PositionInfoPanel(panel);
		CHECK(panel->GetXPos() == 330);
		CHECK(panel->GetYPos() == 0);
		CHECK(panel->GetWidth() == 310);
		CHECK(panel->GetHeight() == 480 - fixture.GetSystem().GetMenu()->GetScreenMarginBottom());
	}
}

TEST_SUITE("AStartMenuState")
{
	TEST_CASE("pauses the park while it is there")
	{
		MenuFixture fixture;
		const int pauses = jpog::test::g_iPauses;
		auto* state = fixture.Show(new AStartMenuState());
		CHECK(jpog::test::g_iPauses == pauses + 1);
		CHECK((state->GetHUDState().GetHUD() & 0x40) == 0);
		CHECK(state->ProcessCommand(Commands::COMMAND_START, nullptr));
		fixture.GetStates().OnUpdate(0.1f);
		CHECK(&fixture.GetStates().GetCurrentGameState() == fixture.m_pState);
		CHECK(jpog::test::g_iPauses == pauses);
	}
}

TEST_SUITE("AToolbarHudElement")
{
	TEST_CASE("the button goes back as the state's first command does")
	{
		MenuFixture fixture;
		AGUISystem& system = fixture.GetSystem();
		auto* toolbar = new AToolbarHudElement();
		CHECK(toolbar->Init());
		system.AddHudElement(toolbar);
		TGUIWidget& back = *toolbar->GetWidget()->FindNamedChild("Back");
		const auto update = [&](unsigned int components, Commands::eSimJPCommandEnum command)
		{
			AGUIGameHUD& hud = fixture.m_pState->GetHUDState();
			hud.SetHUD(static_cast<AGUIGameHUD::HUDComponents>(components));
			hud.SetContextCommand(AGUIGameHUD::CONTEXT_BUTTON_1, command);
			system.UpdateHUDComponents();
			toolbar->Update(0.1f);
		};
		update(0x4000, Commands::COMMAND_BACK);
		CHECK(toolbar->IsShown());
		CHECK(GuiSystem::IsVisible(back));
		CHECK_FALSE(GuiSystem::IsVisible(*toolbar->GetMenuBar()));
		Toshi::TGUIActionEvent event{};
		static_cast<PGUIButton&>(back).GetActionEmitter()->Throw(&event);
		CHECK(fixture.m_pState->m_aCommands == std::vector<int>{Commands::COMMAND_BACK});

		update(0x4000, Commands::COMMAND_OK);
		CHECK_FALSE(GuiSystem::IsVisible(back));
		update(0x8000, Commands::COMMAND_BACK);
		CHECK_FALSE(GuiSystem::IsVisible(back));
		CHECK(GuiSystem::IsVisible(*toolbar->GetMenuBar()));
		update(0, Commands::COMMAND_BACK);
		CHECK_FALSE(toolbar->IsShown());
	}

	TEST_CASE("opens the start menu")
	{
		MenuFixture fixture;
		auto* toolbar = new AToolbarHudElement();
		toolbar->Init();
		fixture.m_pState->GetHUDState().SetHUD(static_cast<AGUIGameHUD::HUDComponents>(0x8000));
		fixture.GetSystem().AddHudElement(toolbar);
		CHECK(toolbar->GetMenuBar()->GetRootItem() == fixture.Find("ParkManager_Toolbar"));
		fixture.Use("StartMenu");
		fixture.GetStates().OnUpdate(0.1f);
		CHECK(fixture.GetStates().GetCurrentGameState().IsA(AStartMenuState::m_sClass));
	}
}

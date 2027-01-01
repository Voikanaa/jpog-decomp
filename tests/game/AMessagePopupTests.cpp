#include "game/AEndGamePopupState.h"
#include "game/AFrontEndDialogState.h"
#include "game/AGUICommands.h"
#include "game/AMessagePopupState.h"
#include "game/PopupGui.h"
#include "game/UnitFiles.h"

#include <vector>

using Commands = AGUICommands;
using jpog::test::g_oStates;
using Toshi::TGUIWidget;
using Toshi::TLString;

namespace
{

TLString Text(const char* text)
{
	return Toshi::TSystem::GetLocale()->GetTemporary(Toshi::TWString(text));
}

struct PopupFixture
{
	PopupFixture() : folder("jpog_popup"), gui((jpog::test::SetGameFolder(folder.Get()), folder)) {}
	~PopupFixture()
	{
		jpog::test::g_bMissionRunning = false;
		jpog::test::g_bMissionTutorial = false;
	}

	static bool TSTDCALL OnResponse(PopupFixture* fixture, AMessagePopupState*,
	                                AMessagePopupState::ResponseEvent* event)
	{
		fixture->responses.push_back(event->m_eCommand);
		return false;
	}
	// "Yes" and "No".
	AMessagePopupState* Ask(bool closes = true, bool isTimed = false)
	{
		auto* state =
		    new AMessagePopupState(Text("Sell"), Text("Really?"), closes, Commands::COMMAND_OK, Commands::COMMAND_YES,
		                           Commands::COMMAND_NO, Commands::COMMAND_NONE, isTimed, 2.0f);
		listener.Connect(&state->GetResponseEmitter(), this, OnResponse, 0);
		states->TransferControl(state);
		return state;
	}
	bool IsShown() { return states->GetCurrentGameState().IsA(AMessagePopupState::m_sClass); }

	jpog::test::StateFixture states;
	jpog::test::TemporaryFolder folder;
	jpog::test::PopupGui gui;
	std::vector<Commands::eSimJPCommandEnum> responses;
	Toshi::TListener<PopupFixture, AMessagePopupState, AMessagePopupState::ResponseEvent> listener;
};

} // namespace

TEST_SUITE("AMessagePopup")
{
	TEST_CASE_FIXTURE(PopupFixture, "texts and buttons")
	{
		AMessagePopup& popup = *gui.m_pPopup;
		Ask();
		CHECK(gui.GetText(gui.Find("Heading")) == "Sell");
		CHECK(gui.GetText(gui.Find("Message")) == "Really?");
		CHECK(gui.Find("Button3").IsVisible());
		CHECK_FALSE(gui.Find("Button4").IsVisible());
		CHECK(gui.Find("Button3").GetPlaceMode() == TGUIWidget::PLACE_MANAGED);
		CHECK(gui.Find("Button4").GetPlaceMode() == TGUIWidget::PLACE_FIXED);
		CHECK(popup.GetGUIDialog()->GetWidth() == 540);
		CHECK(popup.GetLocation() == AGUISystem::DIALOG_POPUP);
		CHECK_FALSE(popup.IsShowButtonIcons());
		CHECK_FALSE(popup.WasCommandSelected());
	}

	TEST_CASE_FIXTURE(PopupFixture, "a button closes it")
	{
		Ask();
		REQUIRE(IsShown());
		CHECK(g_oStates.gameDialogs == std::vector<AGameDialog*>{gui.m_pPopup.get()});
		gui.Press("Button2");
		CHECK(gui.m_pPopup->GetCommand() == Commands::COMMAND_YES);
		CHECK(responses == std::vector{Commands::COMMAND_YES});
		CHECK_FALSE(IsShown());
		CHECK(g_oStates.gameDialogs.empty());

		Ask(false);
		gui.Press("Button1");
		CHECK(responses.back() == Commands::COMMAND_OK);
		CHECK(IsShown());
	}

	TEST_CASE_FIXTURE(PopupFixture, "the keys that close a dialog mean No")
	{
		AMessagePopupState* state = Ask();
		CHECK_FALSE(state->ProcessCommand(Commands::COMMAND_START, nullptr));
		CHECK(responses.empty());
		CHECK(state->ProcessCommand(Commands::COMMAND_BACK, nullptr));
		CHECK(responses == std::vector{Commands::COMMAND_NO});
		CHECK_FALSE(IsShown());
	}

	TEST_CASE_FIXTURE(PopupFixture, "it closes by itself")
	{
		AMessagePopupState* state = Ask(true, true);
		CHECK(state->OnUpdate(1.5f));
		CHECK(IsShown());
		CHECK(state->OnUpdate(0.5f));
		CHECK_FALSE(IsShown());
		CHECK(responses.empty());
	}

	TEST_CASE_FIXTURE(PopupFixture, "the park behind it is dark and paused")
	{
		PGUIDialog* mask = gui.FindDialog("BackgroundMask");
		AMessagePopupState* state = Ask();
		CHECK(jpog::test::g_iPauses == 1);
		CHECK(mask->GetParentWidget() == gui.m_oGui.m_pScreen);
		CHECK(mask->GetWidth() == 640);
		CHECK(mask->GetHeight() == 480);
		CHECK(mask->Next() == gui.m_pPopup->GetGUIDialog());
		const jpog::HudView hud{state->GetHUDState()};
		CHECK(hud.GetCommand(0) == Commands::COMMAND_NONE);
		CHECK(hud.GetCommand(2) == Commands::COMMAND_SELECT);
		state->RemoveSelf();
		CHECK(jpog::test::g_iPauses == 0);
		CHECK(mask->GetParentWidget() == nullptr);

		// Not while a mission teaches the game.
		jpog::test::g_bMissionRunning = true;
		Ask()->RemoveSelf();
		jpog::test::g_bMissionTutorial = true;
		Ask();
		CHECK(mask->GetParentWidget() == nullptr);
	}

	TEST_CASE_FIXTURE(PopupFixture, "the focus")
	{
		const auto getFocus = [&](Commands::eSimJPCommandEnum command) -> std::string
		{
			auto* state = new AMessagePopupState(Text("Sell"), Text("Really?"), command, true, Commands::COMMAND_OK,
			                                     Commands::COMMAND_YES, Commands::COMMAND_NO, Commands::COMMAND_NONE,
			                                     false, 0.0f);
			states->TransferControl(state);
			for (const char* name : {"Button1", "Button2", "Button3"})
			{
				if (gui.Find(name).IsFocused())
					return name;
			}
			return "";
		};
		CHECK(getFocus(Commands::COMMAND_NOT_FOUND) == "Button1");
		CHECK(getFocus(Commands::COMMAND_NO) == "Button3");
		CHECK(AMessagePopupState::m_sClass.CreateObject() == nullptr);
	}

	TEST_CASE_FIXTURE(PopupFixture, "the end of the game")
	{
		ARootState* menu = nullptr;
		g_oStates.createMainMenu = [&menu] { return menu = new ARootState(); };
		states->TransferControl(new AEndGamePopupState(AEndGamePopupState::REASON_WITH_MESSAGE));
		CHECK(IsShown());
		gui.Press("Button1");
		CHECK(menu != nullptr);
		CHECK(&states->GetCurrentGameState() == menu);
	}
}

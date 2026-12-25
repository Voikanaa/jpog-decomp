#include "game/ADissolveState.h"
#include "game/AFeatureInfo.h"
#include "game/AHeadOfficeDialogState.h"
#include "game/AHeadOfficeMainDialog.h"
#include "game/AHeadOfficeObjectivesDialog.h"
#include "game/AHeadOfficePerformanceDialog.h"
#include "game/ALostControllerState.h"
#include "game/AMusicManager.h"
#include "game/ATacMapDialog.h"
#include "game/GuiSystem.h"
#include "pguicore/PGUIRowData.h"
#include "pguicore/PGUITableBox.h"

#include <algorithm>

namespace
{

using Commands = AGUICommands;
using EventDialog = AHeadOfficeGameEventDialog;
using jpog::test::g_oStates;
using jpog::test::GuiSystem;
using jpog::test::Name;
using Toshi::TGUIWidget;

constexpr const char* FEATURES[] = {
    "Path", "Build", "AResearchDialog", "AFossilHuntDialog", "AFossilMarketDialog", "ADNAInventoryDialog", "Mail",
};

std::string GetDialogs()
{
	REQUIRE(Toshi::TClass::Find("PGUITableBox", nullptr) == &PGUITableBox::m_sClass);
	const auto widget = [](const char* type, const char* name, const char* style)
	{ return GuiSystem::Widget(type, name, style); };
	std::string text = "[style]\ntype = TGUIStyle;\nname = FaceLabel;\nwidget = PGUIDialog;\nparam = {FACE};\n\n" +
	                   GuiSystem::Dialog("AHeadOfficeMainDialog") + GuiSystem::Dialog("ATacMapDialog");
	for (const char* name : {"AHeadOfficePerformanceDialog", "AHeadOfficeGameEventDialog"})
	{
		text +=
		    std::string("\n[dialog]\ntype = PGUIDialog;\nname = ") + name + ";\nstyle = FaceLabel;\nEnabled = true;\n";
		for (const char* label : {"Heading", "ReportSummary", "ReportDateName", "PagePanel"})
			text += widget("PGUIDialog", label, "Label");
		for (const char* button : {"OkButton", "LeaveButton", "ContinueButton", "SaveButton"})
			text += widget("PGUIPushButton", button, "CurrentItem");
	}
	text += GuiSystem::Style("Table", "PGUITableBox") + GuiSystem::Dialog("AHeadOfficeObjectivesDialog") +
	        "widget {\ntype = PGUITableBox;\nname = Table;\nstyle = Table;\nEnabled = true;\nVisible = true;\n"
	        "sizemode_vert = fixed;\nheight = 100;\ncolumns = 2;\n";
	for (const char* cell : {"TickHeader", "NameHeader", "Tick", "Name"})
		text += widget("PGUIDialog", cell, "Label");
	text += "}\n" + GuiSystem::Dialog("ALostControllerPopup") + widget("PGUIDialog", "Heading", "Label") +
	        widget("PGUIDialog", "Message", "Label") + GuiSystem::Dialog("AMessagePopup");
	for (const char* label : {"Heading", "Message", "ButtonBox"})
		text += widget("PGUIDialog", label, "Label");
	for (const char* button : {"Button1", "Button2", "Button3", "Button4"})
		text += widget("PGUIPushButton", button, "CurrentItem");
	return text;
}

struct HeadOffice : GuiSystem
{
	HeadOffice() : GuiSystem("", GetDialogs())
	{
		Toshi::TLocale& locale = *Toshi::TSystem::GetLocale();
		for (const auto& [id, text] :
		     {std::pair(0x108C, "Five stars"), std::pair(0x108E, "Over"), std::pair(0x108F, "A visitor died"),
		      std::pair(0x1091, "Well done"), std::pair(0x1092, "Leave"), std::pair(0x1093, "Head office"),
		      std::pair(0x1094, "Good"), std::pair(0x2063, "Welcome")})
			locale.Insert(id, Toshi::TSystem::GetWStringPool()->Get(Toshi::TWString(text)));
		g_oStates.createMainMenu = [this] { return menu = new jpog::test::HudState(); };
		jpog::GetFeatureInfo().ClearAll();
	}
	~HeadOffice()
	{
		jpog::test::g_bMissionRunning = false;
		jpog::test::g_aObjectives.clear();
		jpog::GetFeatureInfo().ClearAll();
	}

	ARootState& GetState() const { return GetStates().GetCurrentGameState(); }
	AHeadOfficeDialogState& Open(const char* dialog) const
	{
		auto* state = new AHeadOfficeDialogState(dialog);
		GetState().TransferControl(state);
		return *state;
	}
	AHeadOfficeDialogState& Open(EventDialog::EventType type) const
	{
		auto* state = new AHeadOfficeDialogState("AHeadOfficeGameEventDialog", type);
		GetState().TransferControl(state);
		return *state;
	}
	template <class Dialog> Dialog& GetDialog() const
	{
		return static_cast<Dialog&>(*GetSystem().GetCachedGameDialog(&Dialog::m_sClass));
	}
	template <class Dialog> bool IsShown() const { return g_oStates.gameDialogs.back() == &GetDialog<Dialog>(); }
	TGUIWidget& Find(const char* dialog, const char* widget) const
	{
		TGUIWidget* found = GetSystem().GetSkuDialog(dialog)->FindNamedChild(widget);
		REQUIRE(found != nullptr);
		return *found;
	}
	std::string GetEventText(const char* widget) const { return GetText(Find("AHeadOfficeGameEventDialog", widget)); }
	void Press(const char* button, const char* dialog = "AHeadOfficeGameEventDialog") const
	{
		Toshi::TGUIActionEvent event{};
		static_cast<PGUIPushButton&>(Find(dialog, button)).GetActionEmitter()->Throw(&event);
	}
	// The answer to a question with "Yes" and "No".
	void Answer(bool isYes) const { Press(isYes ? "Button1" : "Button3", "AMessagePopup"); }
	std::vector<int> GetCommands() const
	{
		std::vector<int> commands;
		for (int i = 0; i < 4; ++i)
			commands.push_back(jpog::HudView{GetState().GetHUDState()}.GetCommand(i));
		return commands;
	}
	static bool IsAllowed(const char* feature) { return jpog::GetFeatureInfo().IsFeatureAllowed(Name(feature)); }

	AMusicManager music;
	jpog::test::HudState* menu = nullptr;
};

} // namespace

TEST_SUITE("AHeadOffice")
{
	TEST_CASE_FIXTURE(HeadOffice, "from one dialog to another")
	{
		AHeadOfficeDialogState& state = Open("AHeadOfficeMainDialog");
		CHECK(jpog::test::g_iPauses == 1);
		CHECK(IsShown<AHeadOfficeMainDialog>());
		CHECK(GetCommands() ==
		      std::vector<int>{Commands::COMMAND_CLOSE, Commands::COMMAND_NONE, Commands::COMMAND_PERFORMANCE, 0});
		CHECK(state.ProcessCommand(Commands::COMMAND_PERFORMANCE, nullptr));
		CHECK(IsShown<AHeadOfficePerformanceDialog>());
		CHECK(g_oStates.gameDialogs.size() == 1);
		CHECK(GetCommands() == std::vector<int>{Commands::COMMAND_BACK, 0, 0, 0});

		jpog::test::g_bMissionRunning = true;
		state.SetDialog(&AHeadOfficePerformanceDialog::m_sClass);
		CHECK(GetCommands() == std::vector<int>{Commands::COMMAND_BACK, Commands::COMMAND_OBJECTIVES, 0, 0});
		jpog::GetFeatureInfo().SetFeatureAllowed(Name("AHeadOfficeObjectivesDialog"), false);
		CHECK(state.ProcessCommand(Commands::COMMAND_OBJECTIVES, nullptr));
		CHECK(IsShown<AHeadOfficePerformanceDialog>());
		jpog::GetFeatureInfo().SetFeatureAllowed(Name("AHeadOfficeObjectivesDialog"), true);
		CHECK(state.ProcessCommand(Commands::COMMAND_OBJECTIVES, nullptr));
		CHECK(IsShown<AHeadOfficeObjectivesDialog>());
		CHECK(GetCommands() == std::vector<int>{Commands::COMMAND_BACK, 0, Commands::COMMAND_PERFORMANCE, 0});

		CHECK(state.ProcessCommand(Commands::COMMAND_CONTINUE, nullptr));
		CHECK(&GetState() == m_pState);
		CHECK(jpog::test::g_iPauses == 0);
	}

	TEST_CASE_FIXTURE(HeadOffice, "the report")
	{
		Open("AHeadOfficePerformanceDialog");
		CHECK(GetText(Find("AHeadOfficePerformanceDialog", "ReportSummary")) == "Welcome");
		CHECK(jpog::test::g_aEvents.back() == 0x93);
	}

	TEST_CASE_FIXTURE(HeadOffice, "the objectives of a mission")
	{
		jpog::test::g_bMissionRunning = true;
		jpog::test::g_aObjectives = {{"Build a park", true}, {"Get five stars", false}};
		Open("AHeadOfficeObjectivesDialog");
		auto& table = static_cast<PGUITableBox&>(Find("AHeadOfficeObjectivesDialog", "Table"));
		CHECK(table.IsFocused());
		std::vector<std::string> names;
		auto& rows = *table.GetItemData();
		for (PGUIRowData* row = rows.Begin(); row != rows.End(); row = row->Next())
			names.push_back(
			    Toshi::TCString(row->GetParameterValues(1)->GetTLString().GetLocalisedString()).GetString(0));
		CHECK(names == std::vector<std::string>{"Build a park", "Get five stars"});
	}

	TEST_CASE_FIXTURE(HeadOffice, "a message")
	{
		Open(EventDialog::EVENT_VISITOR_DIED);
		CHECK(IsShown<EventDialog>());
		CHECK(GetEventText("ReportSummary") == "A visitor died");
		CHECK(GetEventText("Heading") == "Head office");
		CHECK(AParkManager::GetParkManager()->HasRecievedVisitorWarning());
		CHECK(GetCommands() == std::vector<int>{0, 0, Commands::COMMAND_OK, 0});
		CHECK(IsVisible(Find("AHeadOfficeGameEventDialog", "OkButton")));
		CHECK_FALSE(IsVisible(Find("AHeadOfficeGameEventDialog", "LeaveButton")));
		CHECK(jpog::test::g_iPauses == 2);
		for (const char* feature : FEATURES)
			CHECK_FALSE(IsAllowed(feature));
		CHECK_FALSE(jpog::GetFeatureInfo().IsFeatureAvailable(Name("AHeadOfficeObjectivesDialog")));

		Press("OkButton");
		CHECK(&GetState() == m_pState);
		CHECK(jpog::test::g_iPauses == 0);
		for (const char* feature : FEATURES)
			CHECK(IsAllowed(feature));
		CHECK(jpog::GetFeatureInfo().IsFeatureAvailable(Name("AHeadOfficeObjectivesDialog")));
	}

	TEST_CASE_FIXTURE(HeadOffice, "the sounds and buttons of the messages")
	{
		struct Event
		{
			EventDialog::EventType type;
			int voice;
			const char* text;
			const char* heading;
			std::vector<int> commands;
		};
		const Event events[] = {
		    {EventDialog::EVENT_MONEY_WARNING, 0x1E6, "", "Head office", {0, 0, Commands::COMMAND_OK, 0}},
		    {EventDialog::EVENT_FIVE_STARS,
		     0x1EB,
		     "Well done",
		     "Five stars",
		     {Commands::COMMAND_LEAVE, Commands::COMMAND_SAVE, Commands::COMMAND_CONTINUE, 0}},
		    {EventDialog::EVENT_MONEY_GAME_OVER, 0x1E7, "Leave", "Over", {Commands::COMMAND_LEAVE, 0, 0, 0}},
		    {EventDialog::EVENT_4, 0x1EA, "Good", "Head office", {0, 0, Commands::COMMAND_OK, 0}},
		};
		for (const Event& event : events)
		{
			CAPTURE(event.voice);
			jpog::test::g_aChannels.clear();
			AHeadOfficeDialogState& state = Open(event.type);
			CHECK(GetCommands() == event.commands);
			CHECK(GetEventText("ReportSummary") == event.text);
			CHECK(GetEventText("Heading") == event.heading);
			const bool isSpoken = std::any_of(jpog::test::g_aChannels.begin(), jpog::test::g_aChannels.end(),
			                                  [&](const auto& channel) { return channel.second.sound == event.voice; });
			CHECK(isSpoken);
			state.RemoveSelf();
		}
	}

	TEST_CASE_FIXTURE(HeadOffice, "when the money is gone the player has to leave")
	{
		jpog::test::g_bMissionRunning = true;
		AHeadOfficeDialogState& state = Open(EventDialog::EVENT_MONEY_GAME_OVER);
		CHECK(state.ProcessCommand(Commands::COMMAND_BACK, nullptr));
		CHECK(GetState().IsA(AMessagePopupState::m_sClass));
		Answer(false);
		CHECK(&GetState() == &state);
		CHECK(menu == nullptr);

		Press("LeaveButton");
		CHECK(GetState().IsA(AMessagePopupState::m_sClass));
		Answer(true);
		CHECK(menu != nullptr);
		CHECK(&GetState() == menu);
		CHECK_FALSE(jpog::test::g_bMissionRunning);
		m_pState = menu; // the only one left
	}

	TEST_CASE_FIXTURE(HeadOffice, "a message after the screen became black")
	{
		EventDialog::FadeInEvent(EventDialog::EVENT_4);
		REQUIRE(GetState().IsExactly(ADissolveState::m_sClass));
		CHECK_FALSE(IsAllowed("Path"));
		GetState().OnUpdate(1.5f);
		CHECK(GetState().IsExactly(ADissolveState::m_sClass));
		GetState().OnUpdate(0.5f);
		CHECK(GetState().IsExactly(AHeadOfficeDialogState::m_sClass));
		GetState().RemoveSelf();
		CHECK(IsAllowed("Path"));
	}

	TEST_CASE_FIXTURE(HeadOffice, "the map does nothing itself")
	{
		ATacMapDialog& map = GetDialog<ATacMapDialog>();
		CHECK(map.OnUpdate(1.0f));
	}
}

TEST_SUITE("ADissolveState")
{
	struct Events
	{
		static bool TSTDCALL OnEvent(Events* events, ADissolveState*, ADissolveState::ADissolveEvent* event)
		{
			events->types.push_back(event->m_eType);
			return false;
		}
		std::vector<int> types;
		Toshi::TListener<Events, ADissolveState, ADissolveState::ADissolveEvent> listener;
	};

	TEST_CASE_FIXTURE(HeadOffice, "becomes black and bright")
	{
		Events events;
		auto* state = new ADissolveState(nullptr, 1.0f, 0.5f, 2.0f);
		events.listener.Connect(&state->GetDissolveEventEmitter(), &events, Events::OnEvent, 0);
		GetState().TransferControl(state);
		CHECK(events.types == std::vector<int>{0});
		const auto isPainted = [this](const char* colour)
		{ return m_oGui.Paint(0.0f).find(std::string(" fill 0 0 640 480 ") + colour) != std::string::npos; };
		CHECK(isPainted("00000000"));
		state->OnUpdate(0.5f);
		CHECK(isPainted("7f000000"));
		state->OnUpdate(0.75f);
		CHECK(isPainted("ff000000"));
		CHECK(events.types == std::vector<int>{0, 1});
		state->OnUpdate(0.125f);
		CHECK(events.types.size() == 2);
		state->OnUpdate(1.125f);
		CHECK(isPainted("7f000000"));
		CHECK(state->ProcessInput(nullptr, nullptr));
		state->OnUpdate(1.5f);
		CHECK(events.types == std::vector<int>{0, 1, 2});
		CHECK(&GetState() == m_pState);
	}

	TEST_CASE_FIXTURE(HeadOffice, "a lost controller is noticed at the end")
	{
		g_oStates.screen = m_oGui.m_pScreen;
		auto* state = new ADissolveState(new jpog::test::HudState(), 0.0f, 0.0f, 0.0f);
		GetState().TransferControl(state);
		state->ProcessControllerLoss(nullptr);
		CHECK(&GetState() == state);
		state->OnUpdate(0.5f);
		CHECK(GetState().IsExactly(ALostControllerState::m_sClass));
	}

	TEST_CASE_FIXTURE(HeadOffice, "the next state goes too if it never came")
	{
		GetState().TransferControl(new ADissolveState(new jpog::test::HudState()));
		GetState().RemoveSelf();
		CHECK(&GetState() == m_pState);
	}
}

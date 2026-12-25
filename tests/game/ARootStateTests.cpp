#include "game/AFrontEndDialogState.h"
#include "game/AGameState.h"
#include "game/AInputMap.h"
#include "game/ALostControllerState.h"
#include "game/AOptions.h"
#include "game/ARootStateController.h"
#include "game/AUnitIcons.h"
#include "game/AUnitSelection.h"
#include "game/TestGameKernel.h"
#include "game/TestParkManagers.h"
#include "game/TestParkState.h"
#include "game/TestSoundManager.h"
#include "game/TestStates.h"
#include "game/UnitFiles.h"
#include "gui/TestGui.h"
#include "pguicore/PGUIDialog.h"
#include "toshi/input/TInputDevice.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/kernel/TSystem.h"

#include <doctest/doctest.h>
#include <string>
#include <vector>

using Commands = AGUICommands;
using jpog::HudView;
using jpog::test::g_oStates;
using Toshi::TInputInterface;

namespace
{

constexpr int KEY = 0x20010;
constexpr int BUTTON_KEY = 0x20011; // that presses the HUD's first button

std::string g_oLog; // what happens to the states, by their names

Toshi::TLString Text(const char* text)
{
	return Toshi::TSystem::GetLocale()->GetTemporary(Toshi::TWString(text));
}

template <class Base> class LoggedState : public Base
{
public:
	template <class... Args> explicit LoggedState(char name, Args... args) : Base(args...), m_cName(name) {}
	~LoggedState() override { Log("~"); }

	bool OnUpdate(float deltaTime) override
	{
		Log("u");
		return Base::OnUpdate(deltaTime);
	}
	void OnInsertion() override
	{
		Log("+");
		Base::OnInsertion();
	}
	void OnRemoval() override
	{
		Log("-");
		Base::OnRemoval();
	}
	void OnActivate() override
	{
		Log("a");
		Base::OnActivate();
	}
	void OnDeactivate() override
	{
		Log("d");
		Base::OnDeactivate();
	}
	void Render() override { Log("r"); }
	void FlushUnitProxy() override { Log("f"); }
	bool ProcessCommand(Commands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override
	{
		if (command == m_eUsedCommand)
		{
			Log("!");
			return true;
		}
		return Base::ProcessCommand(command, widget);
	}

	Commands::eSimJPCommandEnum m_eUsedCommand = Commands::COMMAND_NONE;

private:
	void Log(const char* what) const { (g_oLog += what) += m_cName; }

	char m_cName;
};
using State = LoggedState<ARootState>;
using ParkState = LoggedState<AGameState>;
using MenuState = LoggedState<AFrontEndState>;

std::string TakeLog()
{
	std::string log;
	log.swap(g_oLog);
	return log;
}

// The commands and keys, without files.
struct Keys
{
	AGUICommands m_oCommands;
	AOptions m_oOptions;
	AInputMap m_oMap;
};

// The controller of the states with an empty stack, in a park.
class StateFixture
{
public:
	StateFixture()
	{
		g_oStates = {};
		g_oLog.clear();
		m_pController = static_cast<ARootStateController*>(
		    m_oKernel->GetScheduler()->CreateTask(ARootStateController::m_sClass, nullptr));
		m_pController->Create();
	}
	~StateFixture()
	{
		m_oKernel->GetScheduler()->DestroyTask(*m_pController);
		m_oKernel->GetScheduler()->Update(); // deletes it, before the park's managers go
		g_oStates = {};
	}
	ARootStateController* operator->() const { return m_pController; }
	TestGameKernel m_oKernel;
	jpog::test::ParkManagerAccess m_oManagers;
	Keys m_oKeys;

private:
	ARootStateController* m_pController;
};

class TestController : public Toshi::TInputDeviceController
{
public:
	bool Acquire() override { return true; }
	bool Unacquire() override { return true; }
	void Release() override {}
	void Update(float) override {}
	int ProcessEvents(InputEmitter&, float) override { return 0; }
	int GetButtonCount() override { return 0; }
	int GetAxisCount() override { return 0; }
	int GetAxisInt(int, int) const override { return 0; }
	float GetAxisFloat(int, int) const override { return 0.0f; }
};

TInputInterface::InputEvent MakeEvent(int doodad, TInputInterface::EventType type)
{
	return TInputInterface::InputEvent(nullptr, doodad, type);
}

} // namespace

TEST_SUITE("ARootState")
{
	TEST_CASE("the stack")
	{
		StateFixture states;
		CHECK(ARootStateController::GetRootStateController() == states.operator->());
		CHECK(&states->GetCurrentGameState() == states->GetBaseAppState());
		CHECK(g_oStates.isPointerVisible);
		auto* a = new State('A');
		states->TransferControl(a);
		CHECK(TakeLog() == "+AaA");
		CHECK(a->GetParent() == states->GetBaseAppState());
		auto* b = new State('B');
		auto* c = new State('C');
		states->TransferControl(b);
		states->TransferControl(c);
		CHECK(TakeLog() == "dA+BaBdB+CaC");
		CHECK(&states->GetCurrentGameState() == c);
		CHECK(&states->GetCurrentHUDState() == &c->GetHUDState());

		// Another child takes the place of those there are.
		auto* d = new State('D');
		a->TransferControl(d);
		CHECK(TakeLog() == "dC-C~C-B~B+DaD");
		CHECK_FALSE(a->AddChild(*d));
		states->TransferControl(new State('E'));
		TakeLog();
		d->RemoveSelf();
		CHECK(TakeLog() == "dE-E~E-D~DaA");
		CHECK_FALSE(a->RemoveChild());
		CHECK(a->AddChild(*new State('F')));
		CHECK(TakeLog() == "dA+FaF");
		CHECK(a->RemoveChild());
		CHECK(TakeLog() == "dF-F~FaA");

		states->Render();
		states->FlushUnitProxies();
		CHECK(TakeLog() == "rAfA");
	}

	TEST_CASE("a temporary state")
	{
		StateFixture states;
		auto* a = new State('A');
		states->TransferControl(a);
		TakeLog();
		a->TransferControlTemporary(new State('B'));
		CHECK(TakeLog() == "+BaB"); // A doesn't notice
		states->GetCurrentGameState().RemoveSelf();
		CHECK(TakeLog() == "dB-B~B");
		a->TransferControlTemporary(new State('B'));
		a->RemoveChild();
		CHECK(TakeLog() == "+BaBdB-B~B");
	}

	TEST_CASE("returning to a class")
	{
		StateFixture states;
		states->TransferControl(new ParkState('P'));
		states->TransferControl(new ParkState('Q'));
		states->TransferControl(new State('A'));
		TakeLog();
		// IsExactly is false for these, as they are subclasses that share the class of their base.
		CHECK(states->GetState(AGameState::m_sClass) == states->GetCurrentGameState().GetParent());
		CHECK(states->FindExistingState(AGameState::m_sClass) == states->GetCurrentGameState().GetParent());
		CHECK(states->FindExistingState(AFrontEndState::m_sClass) == nullptr);
		CHECK(states->GetState(AFrontEndState::m_sClass) == nullptr);
		states->ReturnToState(AGameState::m_sClass);
		CHECK(TakeLog() == "dA-A~AaQ");
		states->ReturnToState(AGameState::m_sClass); // it is there already
		CHECK(TakeLog().empty());
		// The exact one is looked for from the parent on.
		CHECK(states->GetCurrentGameState().ReturnToExactState(AGameState::m_sClass) == &states->GetCurrentGameState());
		CHECK(TakeLog() == "dQ-Q~QaP");

		g_oStates.createMainMenu = [] { return new MenuState('M'); };
		states->TransferControl(new State('A'));
		TakeLog();
		CHECK(states->GetBaseAppState()->ReturnToFrontEnd());
		CHECK(TakeLog() == "dA-A~A-P~P+MaM");
	}

	TEST_CASE("the front end and the park don't mix")
	{
		StateFixture states;
		states->TransferControl(new MenuState('M'));
		CHECK(g_oStates.frontEndControllers == 1);
		states->TransferControl(new MenuState('N'));
		CHECK(g_oStates.frontEndControllers == 1); // for both
		// The park's state replaces them.
		states->TransferControl(new ParkState('P'));
		CHECK(states->GetCurrentGameState().GetParent() == states->GetBaseAppState());
		CHECK(g_oStates.frontEndControllers == 0);
		CHECK(g_oStates.gameControllers == 1);
		CHECK(states->GetCurrentHUDState().GetHUD() == AGUIGameHUD::HUD_PARK);
		states->TransferControl(new MenuState('M'));
		CHECK(states->GetCurrentGameState().GetParent() == states->GetBaseAppState());
		CHECK(g_oStates.gameControllers == 0);
		CHECK(g_oStates.frontEndControllers == 1);
	}

	TEST_CASE("commands of the keys")
	{
		StateFixture states;
		AInputMap& map = states.m_oKeys.m_oMap;
		map.AddInputMapping(Commands::COMMAND_SELECT, KEY, TInputInterface::EVENT_BUTTON_DOWN);
		map.AddInputMapping(Commands::COMMAND_PLACE, KEY, TInputInterface::EVENT_BUTTON_DOWN);
		map.AddInputMapping(Commands::COMMAND_CONTEXT1, BUTTON_KEY, TInputInterface::EVENT_BUTTON_DOWN);
		auto* a = new State('A');
		states->TransferControl(new State('B'));
		states->TransferControl(a);
		TakeLog();
		const auto down = MakeEvent(KEY, TInputInterface::EVENT_BUTTON_DOWN);
		const auto up = MakeEvent(KEY, TInputInterface::EVENT_BUTTON_UP);
		const auto repeat = MakeEvent(KEY, TInputInterface::EVENT_BUTTON_REPEAT);
		CHECK_FALSE(states->ProcessInput(&down, &map));
		a->m_eUsedCommand = Commands::COMMAND_PLACE; // the second one of the key
		CHECK(states->ProcessInput(&down, &map));
		CHECK_FALSE(states->ProcessInput(&up, &map));
		CHECK(states->ProcessInput(&repeat, &map));
		CHECK(TakeLog() == "!A!A");

		// The HUD's button gives the command that it shows.
		const auto button = MakeEvent(BUTTON_KEY, TInputInterface::EVENT_BUTTON_DOWN);
		CHECK_FALSE(states->ProcessInput(&button, &map)); // none
		a->GetHUDState().SetContextCommand(AGUIGameHUD::CONTEXT_BUTTON_1, Commands::COMMAND_PLACE);
		CHECK(states->ProcessInput(&button, &map));
		CHECK(TakeLog() == "!A");
		CHECK(a->IsInput(BUTTON_KEY, Commands::COMMAND_PLACE));
		CHECK(a->IsInput(KEY, Commands::COMMAND_SELECT));
		CHECK_FALSE(a->IsInput(BUTTON_KEY, Commands::COMMAND_SELECT));
		CHECK(a->InputToCommand(KEY) == Commands::COMMAND_NOT_FOUND);

		// Closing.
		a->SetAllowExit(false);
		CHECK(HudView{a->GetHUDState()}.GetCommand(AGUIGameHUD::CONTEXT_BUTTON_1) == Commands::COMMAND_NONE);
		CHECK_FALSE(a->ProcessCommand(Commands::COMMAND_CANCEL, nullptr));
		a->SetAllowExit(true);
		CHECK(HudView{a->GetHUDState()}.GetCommand(AGUIGameHUD::CONTEXT_BUTTON_1) == Commands::COMMAND_CLOSE);
		CHECK_FALSE(a->ProcessCommand(Commands::COMMAND_BUILD, nullptr)); // not in a park
		CHECK(states->ProcessInput(&button, &map));
		CHECK(TakeLog() == "dA-A~AaB");
	}

	TEST_CASE("commands that the mission doesn't allow")
	{
		StateFixture states;
		states->TransferControl(new ParkState('P'));
		ARootState& park = states->GetCurrentGameState();
		TakeLog();
		auto& features = jpog::test::g_oFeatures;
		constexpr const char* FEATURES[] = {"Build", "Path", "AResearchDialog"};
		for (const char* feature : FEATURES)
			features.SetFeatureAllowed(Toshi::TSystem::GetCStringPool()->Get(feature), false);
		CHECK(park.ProcessCommand(Commands::COMMAND_BUILD, nullptr));
		CHECK(park.ProcessCommand(Commands::COMMAND_PATH_MODE, nullptr));
		CHECK(park.ProcessCommand(Commands::COMMAND_GOTO_RESEARCH, nullptr));
		CHECK(TakeLog().empty());
		CHECK_FALSE(park.ProcessCommand(Commands::COMMAND_OBJECTIVES, nullptr)); // no mission
		for (const char* feature : FEATURES)
			features.SetFeatureAllowed(Toshi::TSystem::GetCStringPool()->Get(feature), true);
	}

	TEST_CASE("the names of all units")
	{
		StateFixture states;
		states.m_oKeys.m_oMap.AddInputMapping(Commands::COMMAND_SELECTION_HELP, KEY,
		                                      TInputInterface::EVENT_BUTTON_DOWN);
		const AUnitSelection& selection = *AParkManager::GetUnitSelection();
		states->TransferControl(new ParkState('P'));
		const auto down = MakeEvent(KEY, TInputInterface::EVENT_BUTTON_DOWN);
		const auto up = MakeEvent(KEY, TInputInterface::EVENT_BUTTON_UP);
		const auto other = MakeEvent(BUTTON_KEY, TInputInterface::EVENT_BUTTON_DOWN);
		CHECK(states->ProcessInput(&down, &states.m_oKeys.m_oMap));
		CHECK(selection.IsCalloutEnabled());
		CHECK(AUnitIcons::GetShowInfoMode());
		CHECK_FALSE(states->ProcessInput(&other, &states.m_oKeys.m_oMap));
		CHECK(states->ProcessInput(&up, &states.m_oKeys.m_oMap));
		CHECK_FALSE(selection.IsCalloutEnabled());
		CHECK_FALSE(AUnitIcons::GetShowInfoMode());
		// Another state ends it too.
		CHECK(states->ProcessInput(&down, &states.m_oKeys.m_oMap));
		states->TransferControl(new ParkState('Q'));
		CHECK_FALSE(selection.IsCalloutEnabled());
		CHECK_FALSE(AUnitIcons::GetShowInfoMode());
	}

	TEST_CASE("messages and sounds")
	{
		StateFixture states;
		auto* a = new State('A');
		states->TransferControl(a);
		TakeLog();
		AGUIGameHUD& hud = a->GetHUDState();
		const int updates = g_oStates.hintUpdates;
		const Toshi::TLString message = Text("Hello");
		hud.SetHintMessage(message, 2.0f);
		hud.SetHintMessage(message, 100.0f); // the same: changes nothing
		CHECK(g_oStates.hintUpdates == updates + 1);
		const float end = states.m_oKernel->GetScheduler()->GetTotalTime() + 2.0f;
		CHECK(HudView{hud}.GetHintEndTime() == end);
		states->OnUpdate(0.1f);
		CHECK(hud.GetHintMessage() == message);
		hud.SetHintMessage(Toshi::TLString(), 0.0f);
		CHECK(HudView{hud}.GetHintEndTime() == 0.0f);

		auto& channels = jpog::test::g_aChannels;
		channels.clear();
		states->PlayTransitionSound(1);
		states->PlayTransitionSound(4); // too late
		states->OnUpdate(0.1f);
		REQUIRE(channels.size() == 1);
		CHECK(channels.begin()->second.sound == 1);
		channels.clear();
		states->OnUpdate(0.1f);
		CHECK(channels.empty());
	}

	TEST_CASE("a dialog of the front end")
	{
		class DialogState : public AFrontEndDialogState
		{
		public:
			DialogState() : AFrontEndDialogState("Options") {}
			using AFrontEndDialogState::SetQuitFlag;
		};
		StateFixture states;
		PGUIDialog dialog;
		std::string name;
		g_oStates.getDialog = [&](const char* wanted)
		{
			name = wanted;
			return &dialog;
		};
		auto* state = new DialogState();
		CHECK(name == "Options");
		states->TransferControl(state);
		CHECK(g_oStates.dialogs == std::vector<Toshi::TGUIWidget*>{&dialog});
		CHECK(dialog.IsVisible());
		CHECK(state->GetHUDState().GetHUD() == 0x4008);
		CHECK(HudView{state->GetHUDState()}.GetCommand(AGUIGameHUD::CONTEXT_BUTTON_1) == Commands::COMMAND_BACK);
		states->TransferControl(new State('A'));
		CHECK_FALSE(dialog.IsVisible());
		states->GetCurrentGameState().RemoveSelf();
		state->SetQuitFlag(true);
		states->TransferControl(new State('A'));
		CHECK(dialog.IsVisible());
		state->RemoveSelf();
		CHECK(g_oStates.dialogs.empty());
	}

	TEST_CASE("the lost controller")
	{
		const jpog::test::TemporaryFolder folder("jpog_lost_controller");
		StateFixture states;
		jpog::test::SetGameFolder(folder.Get());
		jpog::test::TestGui gui(folder);
		REQUIRE(gui.Load("[style]\ntype = TGUIStyle;\nname = Label;\nwidget = PGUIDialog;\nparam = {text};\n\n"
		                 "[dialog]\ntype = PGUIDialog;\nname = Dialog;\n"
		                 "widget {\ntype = PGUIDialog;\nstyle = Label;\nname = Heading;\n}\n"
		                 "widget {\ntype = PGUIDialog;\nstyle = Label;\nname = Message;\n}\n"));
		PGUIDialog& dialog = *static_cast<PGUIDialog*>(gui.GetDialog());
		g_oStates.getDialog = [&](const char*) { return &dialog; };
		g_oStates.screen = gui.m_pScreen;
		auto* park = new ParkState('P');
		states->TransferControl(park);
		TakeLog();
		park->ProcessControllerLoss(nullptr);
		CHECK(TakeLog().empty());
		ARootState& lost = states->GetCurrentGameState();
		CHECK(lost.IsExactly(ALostControllerState::m_sClass));
		CHECK(jpog::test::g_iPauses == 1);
		CHECK(g_oStates.dialogs.size() == 1);
		CHECK(lost.GetHUDState().GetHUD() == AGUIGameHUD::HUD_NONE);
		states->Render();
		CHECK(TakeLog() == "rP"); // what is below
		// Only "Start" of a controller continues.
		TestController controller;
		const TInputInterface::InputEvent key(&controller, KEY, TInputInterface::EVENT_BUTTON_DOWN);
		CHECK(lost.ProcessLostInput(&key, nullptr));
		CHECK(&states->GetCurrentGameState() == &lost);
		const TInputInterface::InputEvent start(&controller, 0x10006, TInputInterface::EVENT_BUTTON_DOWN);
		CHECK(lost.ProcessLostInput(&start, nullptr));
		CHECK(&states->GetCurrentGameState() == park);
		CHECK(g_oStates.controller == &controller);
		CHECK(dialog.GetParentWidget() == nullptr);
		CHECK(jpog::test::g_iPauses == 0);
		CHECK(g_oStates.dialogs.empty());
	}

	TEST_CASE("the parts and buttons of the HUD")
	{
		StateFixture states;
		g_oStates = {};
		AGUIGameHUD hud;
		const auto parts = [](unsigned int bits) { return static_cast<AGUIGameHUD::HUDComponents>(bits); };
		CHECK(hud.GetHUD() == AGUIGameHUD::HUD_NONE);
		hud.SetHUD(parts(5));
		hud.SetHUD(parts(5)); // no change
		CHECK(g_oStates.hudUpdates == 1);
		hud.AddToHUD(parts(2));
		hud.RemoveFromHUD(parts(1));
		CHECK(hud.GetHUD() == parts(6));
		hud.ToggleHUD(parts(3));
		CHECK(hud.GetHUD() == parts(5));

		hud.SetContextCommands(Commands::COMMAND_OK, Commands::COMMAND_CANCEL, Commands::COMMAND_NONE,
		                       Commands::COMMAND_YES);
		CHECK(g_oStates.buttonUpdates == 1);
		CHECK(HudView{hud}.GetLabel(AGUIGameHUD::CONTEXT_BUTTON_2) ==
		      Commands::GetCommandString(Commands::COMMAND_CANCEL));
		const Toshi::TLString text = Text("Own");
		hud.SetContextCommand(AGUIGameHUD::CONTEXT_BUTTON_3, text);
		CHECK(HudView{hud}.GetCommand(AGUIGameHUD::CONTEXT_BUTTON_3) == Commands::COMMAND_CUSTOM);
		hud.SetContextCommand(AGUIGameHUD::CONTEXT_BUTTON_4, Commands::COMMAND_NO, text);
		hud.SetBackgroundMatLib("picture.tml");
		const AGUIGameHUD copy = hud;
		CHECK(HudView{copy}.GetCommand(AGUIGameHUD::CONTEXT_BUTTON_4) == Commands::COMMAND_NO);
		CHECK(HudView{copy}.GetLabel(AGUIGameHUD::CONTEXT_BUTTON_4) == text);
		CHECK(copy.GetBackgroundMatLib() == "picture.tml");
		hud.ClearBackgroundPicture();
		CHECK(hud.GetBackgroundMatLib().IsEmpty());
	}
}

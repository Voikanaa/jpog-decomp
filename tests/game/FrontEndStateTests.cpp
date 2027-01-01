// The states of the front end: the pictures at the start and of the demo, the main menu, and the list of missions.

#include "game/AFrontEndDemoState.h"
#include "game/AFrontEndMainMenuState.h"
#include "game/AFrontEndScenarioState.h"
#include "game/AFrontEndSplashState.h"
#include "game/AMissionController.h"
#include "game/AMoviePlayer.h"
#include "game/AMusicManager.h"
#include "game/OptionsDialogs.h"
#include "game/ParkGui.h"
#include "game/ParticlePark.h"
#include "game/TestTerrain.h"
#include "game/WholeScene.h"
#include "pguicore/PGUIItemChangeEvent.h"
#include "pguicore/PGUIItemData.h"
#include "pguicore/PGUIListBox.h"
#include "pguicore/PGUIListItem.h"

#include <doctest/doctest.h>
#include <string>
#include <vector>

using Commands = AGUICommands;
using jpog::test::g_aMissions;
using jpog::test::g_oStates;
using jpog::test::GuiSystem;
using jpog::test::OptionsGui;
using Missions = AMissionController;
using Toshi::TGUIWidget;
using Toshi::TInputInterface;

namespace
{

constexpr const char* MENU = "FrontEndMainMenu";
constexpr const char* SCENARIO = "FrontEndScenario";

// Writes down what it is told.
class LoggedPlayer : public Toshi::AMoviePlayer
{
public:
	bool InitializeMoviePlayer() override
	{
		m_bInitialized = true;
		log += "init ";
		return true;
	}
	bool ShutdownMoviePlayer() override
	{
		m_bInitialized = false;
		log += "shutdown ";
		return true;
	}
	bool StartMovie(char* name, bool isLooping, char*, bool) override
	{
		log += std::string("start ") + name + (isLooping ? " looping " : " ");
		isPlaying = true;
		return true;
	}
	bool StopMovie() override
	{
		log += "stop ";
		isPlaying = false;
		return true;
	}
	bool IsMoviePlaying() override { return isPlaying; }
	void RenderMovie(bool isRendered) override { log += isRendered ? "show " : "hide "; }
	std::string Take() { return std::exchange(log, ""); }

	std::string log;
	bool isPlaying = false;
};

std::string MakeDialogs()
{
	for (const Toshi::TClass* used : {&PGUIListBox::m_sClass, &PGUIListItem::m_sClass})
		REQUIRE(Toshi::TClass::Find(used->GetName(), nullptr) == used);
	std::string text = GuiSystem::Style("List", "PGUIListBox") + GuiSystem::Style("Item", "PGUIListItem") +
	                   GuiSystem::Dialog("VersionHUD") + GuiSystem::Widget("PGUIDialog", "Message", "Label") +
	                   GuiSystem::Dialog(MENU) + GuiSystem::Widget("PGUIDialog", "ItemSelected", "Label");
	for (const char* name : {"NewGame", "Exercises", "Missions", "LoadGame", "Options", "SiteB", "Dinopedia", "Quit"})
		text += GuiSystem::Widget("PGUIPushButton", name, "CurrentItem");
	text += GuiSystem::Dialog(SCENARIO) + OptionsGui::List("ScenarioList") +
	        GuiSystem::Widget("PGUIPushButton", "Start", "CurrentItem");
	for (const char* name : {"Completed", "ScenarioInfo", "Tutorial", "Heading"})
		text += GuiSystem::Widget("PGUIDialog", name, "Label");
	text += GuiSystem::Dialog("AMessagePopup");
	for (const char* name : {"Heading", "Message", "ButtonBox"})
		text += GuiSystem::Widget("PGUIDialog", name, "Label");
	for (const char* name : {"Button1", "Button2", "Button3", "Button4"})
		text += GuiSystem::Widget("PGUIPushButton", name, "CurrentItem");
	return text;
}

std::map<std::string, std::string> MakeTexts()
{
	std::map<std::string, std::string> texts = {{"4106", "Quit"}, {"4190", "Really?"}};
	for (const char* name : {"Mission_Tutorial", "Mission_Advanced", "Mission_Attack", "Mission_Muster",
	                         "Mission_Safari", "Mission_Rescue", "Mission_Disabled", "Mission_Exercise_Disabled",
	                         "Mission_SelectMission", "Mission_Exercise"})
		texts[name] = name;
	return texts;
}

struct PlainPark : jpog::test::StatePark
{
	PlainPark() : folder("jpog_front_end") { jpog::test::SetGameFolder(folder.Get()); }

	jpog::test::TemporaryFolder folder;
};

struct EffectPark : jpog::test::WholeSceneClass, jpog::test::ParticlePark
{
	EffectPark()
	{
		CreateSystem();
		walls->Destroy(); // some tests unload all models
	}
};

template <class Park> struct FrontEnd : jpog::test::ParkGui<Park>
{
	using Base = jpog::test::ParkGui<Park>;

	FrontEnd() : Base(MakeDialogs(), MakeTexts())
	{
		g_oStates.moviePlayer = &player;
		g_oStates.screen = Base::m_oGui.m_pScreen;
		g_oStates.createMainMenu = [] { return new ARootState(); };
		g_oStates.createDefault = [] { return new ARootState(); };
		base = new ARootState(); // the front end can't be above a state of the park
		Base::GetState().TransferControl(base);
		g_oStates.gameControllers = 0;
	}
	~FrontEnd()
	{
		while (&Base::GetState() != base) // before the music and the movies go
			Base::GetState().RemoveSelf();
		g_oStates.moviePlayer = nullptr;
	}
	template <class State> State& Show(State* state)
	{
		Base::GetState().TransferControl(state);
		return *state;
	}
	template <class State> bool IsIn() { return Base::GetState().IsExactly(State::m_sClass); }
	std::string GetBackground() const
	{
		return jpog::HudView{Base::GetState().GetHUDState()}.GetBackgroundMatLib().GetString(0);
	}
	void Send(int doodad)
	{
		TInputInterface::InputEvent event(&device, doodad, TInputInterface::EVENT_BUTTON_DOWN);
		Base::GetState().ProcessInput(&event, nullptr);
	}

	LoggedPlayer player;
	AMusicManager music;
	jpog::test::TestController device;
	ARootState* base;
};

using PlainFrontEnd = FrontEnd<PlainPark>;
using EffectFrontEnd = FrontEnd<EffectPark>;

struct ScenarioFixture : PlainFrontEnd
{
	void Open(bool isMissionMode)
	{
		AFrontEndScenarioState::SetMissionMode(isMissionMode);
		Show(new AFrontEndScenarioState());
	}
	PGUIListBox& GetList() const { return static_cast<PGUIListBox&>(Find(SCENARIO, "ScenarioList")); }
	std::vector<std::string> GetItems() const
	{
		std::vector<std::string> names;
		for (PGUIItemData* item = GetList().GetItemData()->Begin(); item != GetList().GetItemData()->End();
		     item = item->Next())
			names.push_back(GetName(item));
		return names;
	}
	static std::string GetName(PGUIItemData* item)
	{
		return Toshi::TCString(item->GetParameterValues()[0].GetTLString().GetLocalisedString()).GetString(0);
	}
	void Choose(const char* name)
	{
		for (PGUIItemData* item = GetList().GetItemData()->Begin(); item != GetList().GetItemData()->End();
		     item = item->Next())
		{
			if (GetName(item) != name)
				continue;
			GetList().SelectItem(item);
			Toshi::PGUIItemChangeEvent event{item};
			GetList().GetItemChangeEmitter()->Throw(&event);
			return;
		}
		FAIL("no such mission");
	}
	std::string GetKind() const { return GetText(SCENARIO, "Tutorial"); }
	std::string GetInfo() const { return GetText(SCENARIO, "ScenarioInfo"); }
};

constexpr unsigned int OPEN = Missions::MISSION_ENABLED | Missions::MISSION_OPEN;
constexpr unsigned int ACTION = OPEN | Missions::MISSION_ACTION;

} // namespace

TEST_SUITE("Front end")
{
	// The states share what is over, so this is one test.
	TEST_CASE_FIXTURE(PlainFrontEnd, "the licences, the logo, the intro and the title")
	{
		auto& splash = Show(new AFrontEndSplashState());
		CHECK(GetBackground() == "Data/Matlibs/bkg_Lic_pc.tml");
		CHECK_FALSE(g_oStates.isPointerVisible);
		CHECK(player.Take() == "init ");
		CHECK(splash.OnUpdate(1.0f));
		Send(0x30001); // nothing skips the licences
		CHECK(&GetState() == &splash);
		CHECK(jpog::test::g_iInitialSounds == 0);
		for (int i = 0; i < 4; ++i)
			splash.OnUpdate(1.0f);
		CHECK(jpog::test::g_iInitialSounds == 1);
		CHECK(GetBackground() == "Data/Matlibs/bkg_Lic_pc.tml");
		splash.OnUpdate(1.0f);
		CHECK(GetBackground() == "Data/Matlibs/bkg_bink.tml");
		splash.OnUpdate(1.0f);
		CHECK(player.Take() == "");
		splash.OnUpdate(1.0f); // the logo is over after 2.5 seconds
		CHECK(player.Take() == "start Intro ");
		splash.OnUpdate(1.0f);
		CHECK(player.Take() == "show ");

		player.isPlaying = false;
		splash.OnUpdate(1.0f);
		CHECK(player.Take() == "hide ");
		CHECK(GetBackground() == "Data/Matlibs/bkg_JPLogo.tml");
		splash.OnUpdate(1.0f);
		splash.OnUpdate(1.0f);
		CHECK(&GetState() == &splash);
		splash.OnUpdate(0.5f);
		CHECK(IsIn<ARootState>());
		GetState().RemoveSelf();
		GetState().RemoveSelf();

		// Quirk: the title's time is over for the next ones too, so that they go back to the menu at once.
		auto& second = Show(new AFrontEndSplashState(false, 120.0f));
		second.OnUpdate(0.1f);
		CHECK(IsIn<ARootState>());
		GetState().RemoveSelf();
		GetState().RemoveSelf();

		// A button or a command skips the rest.
		auto& third = Show(new AFrontEndSplashState(false));
		player.isPlaying = true;
		third.OnUpdate(0.1f);
		Send(0x10001);
		CHECK(&GetState() == &third);
		player.Take();
		Send(0x1000B);
		CHECK(IsIn<ARootState>());
		CHECK(player.Take().starts_with("stop shutdown "));
		GetState().RemoveSelf();
		CHECK(&GetState() == &third);
		CHECK(third.ProcessCommand(Commands::COMMAND_START, nullptr));
		CHECK(IsIn<ARootState>());
		CHECK(g_oStates.isPointerVisible);
	}

	TEST_CASE_FIXTURE(ScenarioFixture, "the exercises")
	{
		g_aMissions = {{"None", 0},
		               {"First", OPEN | Missions::MISSION_TUTORIAL | Missions::MISSION_COMPLETE, "first.tml"},
		               {"Hidden", Missions::MISSION_OPEN},
		               {"Second", OPEN, "second.tml"},
		               {"Third", Missions::MISSION_ENABLED},
		               {"Action", ACTION}};
		folder.Write("second.tml", {});
		player.isPlaying = true;
		Open(false);
		CHECK(player.Take() == "hide stop ");
		CHECK(GetItems() == std::vector<std::string>{"First", "Second", "Third"});
		CHECK(GetText(SCENARIO, "Heading") == "Mission_Exercise");
		// The first one that isn't complete.
		CHECK(GetName(GetList().GetSelectedItem()) == "Second");
		CHECK(GetKind() == "Mission_Advanced");
		CHECK(GetInfo() == "About Second");
		CHECK_FALSE(IsVisible(SCENARIO, "Completed"));
		CHECK(GetBackground() == "second.tml");

		Choose("First");
		CHECK(GetKind() == "Mission_Tutorial");
		CHECK(IsVisible(SCENARIO, "Completed"));
		CHECK(GetBackground() == "Data/Matlibs/bkg_ParkEmgy.tml"); // its own doesn't exist
		Choose("Third");
		CHECK(GetInfo() == "Mission_Exercise_Disabled");
		Press(SCENARIO, "Start");
		CHECK(jpog::test::g_iChosenMission == -1);
		CHECK(IsIn<AFrontEndScenarioState>());
		Choose("Second");
		Press(SCENARIO, "Start");
		CHECK(jpog::test::g_iChosenMission == 3);
		CHECK(IsIn<ARootState>());
	}

	TEST_CASE_FIXTURE(ScenarioFixture, "the missions")
	{
		g_aMissions = {{"None", 0},
		               {"Exercise", OPEN},
		               {"Attack", ACTION | Missions::MISSION_ATTACK | Missions::MISSION_COMPLETE},
		               {"Muster", ACTION | Missions::MISSION_MUSTER | Missions::MISSION_COMPLETE},
		               {"Safari", ACTION | Missions::MISSION_SAFARI | Missions::MISSION_COMPLETE},
		               {"Rescue", ACTION | Missions::MISSION_RESCUE | Missions::MISSION_COMPLETE}};
		Open(true);
		CHECK(GetItems() == std::vector<std::string>{"Attack", "Muster", "Safari", "Rescue"});
		CHECK(GetText(SCENARIO, "Heading") == "Mission_SelectMission");
		CHECK(GetName(GetList().GetSelectedItem()) == "Attack");
		for (const char* name : {"Attack", "Muster", "Safari", "Rescue"})
		{
			Choose(name);
			CHECK(GetKind() == std::string("Mission_") + name);
		}
		CHECK(GetState().ProcessCommand(Commands::COMMAND_START, nullptr));
		CHECK(jpog::test::g_iChosenMission == 5);
		GetState().RemoveSelf();
		GetState().RemoveSelf();

		// Quirk: the label stays as it was for a rescue mission that is selected at first.
		Find(SCENARIO, "Tutorial").SetParameter(0, GuiSystem::Text("before"));
		g_aMissions[5].flags = ACTION | Missions::MISSION_RESCUE;
		Open(true);
		CHECK(GetName(GetList().GetSelectedItem()) == "Rescue");
		CHECK(GetKind() == "before");
	}

	TEST_CASE_FIXTURE(ScenarioFixture, "all exercises are complete, or there are none")
	{
		g_aMissions = {{"None", 0}, {"First", OPEN | Missions::MISSION_COMPLETE}};
		Open(false);
		CHECK(GetName(GetList().GetSelectedItem()) == "First"); // by the list box
		CHECK(GetInfo() == "About First");
		GetState().RemoveSelf();

		g_aMissions[1].flags = ACTION;
		Open(false);
		CHECK(GetItems().empty());
		Press(SCENARIO, "Start"); // crashes in the original
		CHECK(jpog::test::g_iChosenMission == -1);
	}
}

TEST_SUITE("Main menu" * doctest::skip(JPOG_TEST_TERRAIN == 0)) // for the cameras
{
	TEST_CASE_FIXTURE(EffectFrontEnd, "the pictures of the demo")
	{
		const auto count = [&]
		{
			auto& demo = Show(new AFrontEndDemoState());
			std::vector<float> times;
			while (&GetState() == &demo)
			{
				const std::string picture = GetBackground();
				float time = 0.0f;
				while (&GetState() == &demo && GetBackground() == picture)
				{
					demo.OnUpdate(0.5f);
					time += 0.5f;
				}
				times.push_back(time);
			}
			return times;
		};
		std::vector<float> times(11, 4.0f);
		times[0] = times[1] = 10.5f;
		CHECK(count() == times);
		CHECK(g_oStates.hasQuit);
		// Quirk: the shorter time stays.
		CHECK(count() == std::vector<float>(11, 4.0f));

		auto& demo = Show(new AFrontEndDemoState());
		CHECK(GetBackground() == "Data/Matlibs/bkg_demo1.tml");
		demo.ProcessCommand(Commands::COMMAND_SELECT, nullptr);
		CHECK(GetBackground() == "Data/Matlibs/bkg_demo2.tml");
		demo.ProcessCommand(Commands::COMMAND_CANCEL, nullptr);
		CHECK_FALSE(IsIn<AFrontEndDemoState>());
	}

	TEST_CASE_FIXTURE(EffectFrontEnd, "the movie behind the menu")
	{
		g_aMissions = {{"None", 0}, {"Last", Missions::MISSION_ENABLED}};
		auto& menu = Show(new AFrontEndMainMenuState());
		CHECK(GetBackground() == "Data/Matlibs/bkg_fe_menu.tml");
		CHECK(player.Take() == "");
		menu.OnUpdate(0.1f);
		CHECK(player.Take() == "init start JPGtloop looping ");
		menu.OnUpdate(0.1f);
		CHECK(player.Take() == "");
		CHECK_FALSE(Find(MENU, "SiteB").IsState(TGUIWidget::STATE_ENABLED));
		CHECK_FALSE(GetSystem().GetSkuDialog("VersionHUD")->IsState(TGUIWidget::STATE_VISIBLE)); // a quirk
		menu.RemoveSelf();
		CHECK(player.Take() == "shutdown ");

		g_aMissions[1].flags = OPEN;
		Show(new AFrontEndMainMenuState());
		CHECK(Find(MENU, "SiteB").IsState(TGUIWidget::STATE_ENABLED));
	}

	TEST_CASE_FIXTURE(EffectFrontEnd, "the title comes back when nobody plays")
	{
		g_aMissions = {{"None", 0}};
		auto& menu = Show(new AFrontEndMainMenuState());
		menu.OnUpdate(119.0f);
		Send(0x10001);
		menu.OnUpdate(119.0f);
		CHECK(&GetState() == &menu);
		menu.OnUpdate(2.0f);
		CHECK(IsIn<AFrontEndSplashState>());
	}

	TEST_CASE_FIXTURE(EffectFrontEnd, "the title bar shows the button with the focus")
	{
		g_aMissions = {{"None", 0}};
		Show(new AFrontEndMainMenuState());
		TGUIWidget& button = Find(MENU, "Options");
		// Only an element tells the type.
		const_cast<Toshi::TGUIStyle*>(button.GetStyle())
		    ->DeclareParameter(jpog::test::Name("text"), PPropertyValue::TYPE_TLSTRING);
		button.SetParameter(0, GuiSystem::Text("Settings"));
		Toshi::TGUIFocusChangeEvent event = {};
		event.m_pTo = &button;
		m_oGui.m_pScreen->GetFocusChangeEmitter()->Throw(&event);
		CHECK(GetText(MENU, "ItemSelected") == "Settings");
		event.m_pTo = nullptr;
		m_oGui.m_pScreen->GetFocusChangeEmitter()->Throw(&event);
		CHECK(GetText(MENU, "ItemSelected") == "");
	}

	TEST_CASE_FIXTURE(EffectFrontEnd, "the question before the game ends")
	{
		g_aMissions = {{"None", 0}};
		auto& menu = Show(new AFrontEndMainMenuState());
		Press(MENU, "Quit");
		REQUIRE(IsIn<AMessagePopupState>());
		CHECK(GetText("AMessagePopup", "Message") == "Really?");
		Press("AMessagePopup", "Button2");
		CHECK(&GetState() == &menu);
		CHECK_FALSE(g_oStates.hasQuit);
		Press(MENU, "Quit");
		Press("AMessagePopup", "Button1");
		CHECK(g_oStates.hasQuit);
	}
}

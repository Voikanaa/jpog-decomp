// The dialog with the saved games: saving, loading and deleting them.

#include "game/ADefaultState.h"
#include "game/ALoadSaveStateWin.h"
#include "game/AMusicManager.h"
#include "game/ASaveData.h"
#include "game/JeepPark.h"
#include "game/OptionsDialogs.h"
#include "game/ParkGui.h"
#include "game/SaveItem.h"
#include "game/TestParkState.h"
#include "pguicore/PGUIItemChangeEvent.h"
#include "pguicore/PGUIItemData.h"
#include "pguicore/PGUIListBox.h"
#include "pguicore/PGUIListItem.h"
#include "pguicore/PGUISliderBar.h"

#include <algorithm>
#include <chrono>
#include <doctest/doctest.h>
#include <filesystem>
#include <string>
#include <vector>

using Commands = AGUICommands;
using jpog::test::g_oPark;
using jpog::test::g_oStates;
using jpog::test::GuiSystem;
using jpog::test::OptionsGui;
using State = ALoadSaveState;
using Toshi::TCString;
using Toshi::TGUIWidget;
using Toshi::TLString;

namespace jpog::test
{

struct LoadSaveAccess
{
	// The GUI of the next test has another slider.
	static void ForgetProgress() { ALoadSaveState::s_pProgress = nullptr; }
	static unsigned int GetMode(ALoadSaveState& state) { return state.GetMode(); }
	static std::string GetSaveName(ALoadSaveState& state) { return TCString(state.CreateSaveName()).GetString(0); }
};

} // namespace jpog::test
using Access = jpog::test::LoadSaveAccess;

namespace
{

constexpr const char* DIALOG = "LoadSaveGame";
constexpr const char* POPUP = "ASaveLoadPopup";
constexpr const char* NEW = "New save";

std::string MakeDialogs()
{
	for (const Toshi::TClass* used : {&PGUIListBox::m_sClass, &PGUIListItem::m_sClass, &PGUISliderBar::m_sClass})
		REQUIRE(Toshi::TClass::Find(used->GetName(), nullptr) == used);
	std::string text = GuiSystem::Style("List", "PGUIListBox") + GuiSystem::Style("Item", "PGUIListItem") +
	                   GuiSystem::Style("Slider", "PGUISliderBar") + GuiSystem::Dialog(DIALOG) +
	                   OptionsGui::List("GameList") + OptionsGui::Slider("Stars", 5);
	for (const char* name : {"InfoPanel", "Money", "Year", "Month", "GameType", "Heading"})
		text += GuiSystem::Widget("PGUIDialog", name, "Label");
	for (const char* name : {"SelectButton", "DeleteButton"})
		text += GuiSystem::Widget("PGUIPushButton", name, "CurrentItem");
	text += GuiSystem::Dialog(POPUP) + OptionsGui::Slider("ProgressSlider", 100);
	for (const char* name : {"Heading", "Message", "ButtonBox"})
		text += GuiSystem::Widget("PGUIDialog", name, "Label");
	for (const char* name : {"Button1", "Button2", "Button3", "Button4"})
		text += GuiSystem::Widget("PGUIPushButton", name, "CurrentItem");
	return text;
}

std::map<std::string, std::string> MakeTexts()
{
	std::map<std::string, std::string> texts = {{std::to_string(jpog::TEXT_NEW_SAVE), NEW},
	                                            {"17457", "Overwrite?"},
	                                            {"17458", "Loading"},
	                                            {"17461", "Delete?"},
	                                            {"7226", "pm"},
	                                            {"7227", "am"},
	                                            {"Menu_Start_SaveGame", "Save"},
	                                            {"Menu_Start_LoadGame", "Load"},
	                                            {"Mission_ParkName", "Park"},
	                                            {"Mission_SiteBName", "Site B"},
	                                            {"FrontEndMainMenu_New_Island", "New island"}};
	for (int month = 0; month < 12; ++month)
		texts[std::to_string(7199 + month)] = "Month" + std::to_string(month + 1);
	return texts;
}

// The list of the files comes from the current directory, as in the original.
struct PlainPark : jpog::test::StatePark
{
	PlainPark() : folder("jpog_load_save"), oldDirectory(std::filesystem::current_path())
	{
		jpog::test::SetGameFolder(folder.Get());
		std::filesystem::current_path(folder.Get());
	}
	~PlainPark() { std::filesystem::current_path(oldDirectory); }

	jpog::test::TemporaryFolder folder;
	std::filesystem::path oldDirectory;
};

struct SaveFixture : jpog::test::ParkGui<PlainPark>
{
	SaveFixture() : ParkGui(MakeDialogs(), MakeTexts())
	{
		Access::ForgetProgress();
		g_oStates.screen = m_oGui.m_pScreen;
		g_oStates.createDefault = []
		{
			++created;
			return new ARootState();
		};
		created = 0;
		g_oPark = {};
		jpog::test::g_fnRootTask = [this](ASaveData&) { ++serialised; };
		base = new ARootState();
		GetState().TransferControl(base);
	}
	~SaveFixture()
	{
		while (&GetState() != base)
			GetState().RemoveSelf();
		Access::ForgetProgress();
		g_oPark = {};
		jpog::test::g_fnRootTask = nullptr;
	}

	// A file that is `age` hours old.
	void WriteSave(const char* name, int age, int money = 0, const char* mission = nullptr)
	{
		std::filesystem::create_directories(GetFolder());
		g_oPark.missionName = mission != nullptr ? jpog::test::Name(mission) : Toshi::TPCString();
		g_oPark.money = money;
		g_oPark.year = 3;
		g_oPark.month = 1;
		g_oPark.rating = 0.5f;
		{
			ASaveData data;
			REQUIRE(data.CreateNew("Data\\SaveGame", name, Toshi::TWString(""), ASaveData::SAVEFILE_BINARY));
			REQUIRE(data.Serialise());
		}
		serialised = 0;
		const std::filesystem::path path = GetFolder() / (std::string(name) + ".sav");
		REQUIRE(std::filesystem::exists(path));
		std::filesystem::last_write_time(path, std::filesystem::file_time_type::clock::now() - std::chrono::hours(age));
	}
	std::filesystem::path GetFolder() const { return folder.Get() / "Data/SaveGame"; }
	std::vector<std::string> GetFiles() const
	{
		std::vector<std::string> files;
		for (const auto& entry : std::filesystem::directory_iterator(GetFolder()))
			files.push_back(entry.path().filename().string());
		std::sort(files.begin(), files.end());
		return files;
	}

	State& Open(unsigned int mode)
	{
		State* state = State::CreateState(mode);
		GetState().TransferControl(state);
		return *state;
	}
	PGUIListBox& GetList() const { return static_cast<PGUIListBox&>(Find(DIALOG, "GameList")); }
	static std::string GetName(const PGUIItemData* item)
	{
		const TLString& name = static_cast<const jpog::SaveItem*>(item)->m_oName;
		return TCString(name.GetLocalisedString()).GetString(0);
	}
	std::vector<std::string> GetItems() const
	{
		std::vector<std::string> names;
		for (PGUIItemData* item = GetList().GetItemData()->Begin(); item != GetList().GetItemData()->End();
		     item = item->Next())
			names.push_back(GetName(item));
		return names;
	}
	void Choose(int index)
	{
		PGUIItemData* item = GetList().GetItemData()->Begin();
		while (index-- > 0)
			item = item->Next();
		GetList().SelectItem(item);
		Toshi::PGUIItemChangeEvent event{item};
		GetList().GetItemChangeEmitter()->Throw(&event);
	}
	bool IsEnabled(const char* button) const { return Find(DIALOG, button).IsState(TGUIWidget::STATE_ENABLED); }
	bool IsPopupShown() const { return GetSystem().GetSkuDialog(POPUP)->GetParentWidget() != nullptr; }

	static inline int created = 0; // default states
	int serialised = 0;
	AMusicManager music;
	ARootState* base;
};

} // namespace

TEST_SUITE("ALoadSaveState")
{
	TEST_CASE_FIXTURE(SaveFixture, "the list and what is known about a game")
	{
		WriteSave("Old", 5, 1200);
		WriteSave("Newest", 1, 777, "Mission_SiteBName");
		WriteSave("Middle", 3);
		folder.Write("Data/SaveGame/readme.txt", {});
		State& state = Open(State::MODE_LOAD);
		CHECK(GetText(DIALOG, "Heading") == "Load");
		CHECK(GetText(DIALOG, "SelectButton") == "Load");
		CHECK(GetItems() == std::vector<std::string>{"Newest", "Middle", "Old"});
		CHECK(IsVisible(DIALOG, "InfoPanel"));
		CHECK(GetText(DIALOG, "GameType") == "Site B");
		const std::string none = GetText(DIALOG, "Money"); // quirk: Site B has none
		CHECK(none.find("777") == std::string::npos);
		Choose(2);
		CHECK(GetText(DIALOG, "Money") != none);
		CHECK(GetText(DIALOG, "Year") == "3");
		CHECK(GetText(DIALOG, "GameType") == "New island");
		CHECK(static_cast<PGUISliderBar&>(Find(DIALOG, "Stars")).GetCurrentValue() == 2.5f);
		CHECK(IsEnabled("SelectButton"));
		CHECK(IsEnabled("DeleteButton"));
		CHECK_FALSE(jpog::test::g_bParkVisible);
		state.RemoveSelf();
		CHECK(jpog::test::g_bParkVisible);
		CHECK(&GetState() == base);
	}

	TEST_CASE_FIXTURE(SaveFixture, "no games")
	{
		Open(State::MODE_LOAD);
		CHECK(GetItems().empty());
		CHECK_FALSE(IsVisible(DIALOG, "InfoPanel"));
		CHECK_FALSE(IsEnabled("SelectButton"));
		CHECK_FALSE(IsEnabled("DeleteButton"));
	}

	TEST_CASE_FIXTURE(SaveFixture, "saves a new game")
	{
		State& state = Open(State::MODE_SAVE);
		CHECK(GetText(DIALOG, "Heading") == "Save");
		CHECK(GetItems() == std::vector<std::string>{NEW});
		CHECK(IsEnabled("SelectButton"));
		CHECK_FALSE(IsEnabled("DeleteButton"));
		CHECK_FALSE(IsVisible(DIALOG, "InfoPanel"));
		const std::string name = Access::GetSaveName(state);
		CAPTURE(name);
		CHECK(name.starts_with("Park - "));
		CHECK(name.find(" Month") != std::string::npos);
		CHECK((name.ends_with(" am") || name.ends_with(" pm")));
		Press(DIALOG, "SelectButton");
		CHECK(&GetState() == base);
		CHECK(serialised == 1);
		REQUIRE(GetFiles().size() == 1);
		CHECK(GetFiles()[0].starts_with("Park - "));
		CHECK(GetFiles()[0].ends_with("m.sav"));
	}

	TEST_CASE_FIXTURE(SaveFixture, "a name that exists already gets a number")
	{
		State& first = Open(State::MODE_SAVE);
		const std::string name = Access::GetSaveName(first);
		first.RemoveSelf();
		WriteSave(name.c_str(), 1);
		State& second = Open(State::MODE_SAVE);
		const std::string unique = Access::GetSaveName(second);
		// Unless the minute has just changed.
		CHECK((unique == name + " 1" || !unique.starts_with(name)));
	}

	TEST_CASE_FIXTURE(SaveFixture, "asks before it overwrites a game")
	{
		WriteSave("Old", 5);
		State& state = Open(State::MODE_SAVE);
		CHECK(GetItems() == std::vector<std::string>{NEW, "Old"});
		Choose(1);
		Press(DIALOG, "SelectButton");
		CHECK(IsPopupShown());
		CHECK(GetText(POPUP, "Message") == "Overwrite?");
		state.ProcessCommand(Commands::COMMAND_CANCEL, nullptr);
		CHECK_FALSE(IsPopupShown());
		CHECK(Access::GetMode(state) == State::MODE_SAVE);

		Press(DIALOG, "SelectButton");
		Press(POPUP, "Button2"); // no
		state.OnUpdate(0.1f);
		CHECK_FALSE(IsPopupShown());
		state.OnUpdate(0.1f);
		CHECK(Access::GetMode(state) == State::MODE_SAVE);
		CHECK(GetFiles() == std::vector<std::string>{"Old.sav"});

		Press(DIALOG, "SelectButton");
		Press(POPUP, "Button1");
		state.OnUpdate(0.1f);
		CHECK(&GetState() == &state);
		state.OnUpdate(0.1f);
		CHECK(&GetState() == base);
		REQUIRE(GetFiles().size() == 1);
		CHECK(GetFiles()[0].starts_with("Park - "));
	}

	TEST_CASE_FIXTURE(SaveFixture, "deletes a game with all its files")
	{
		WriteSave("First", 1);
		WriteSave("Second", 2);
		folder.Write("Data/SaveGame/First.s00", {});
		folder.Write("Data/SaveGame/First.s02", {});
		State& state = Open(State::MODE_LOAD);
		Press(DIALOG, "DeleteButton");
		CHECK(GetText(POPUP, "Message") == "Delete?");
		// Quirk: the key that cancels only works for the other question.
		state.ProcessCommand(Commands::COMMAND_CANCEL, nullptr);
		CHECK(IsPopupShown());
		Press(POPUP, "Button1");
		state.OnUpdate(0.1f);
		state.OnUpdate(0.1f);
		CHECK(GetFiles() == std::vector<std::string>{"Second.sav"});
		CHECK(GetItems() == std::vector<std::string>{"Second"});
		CHECK(Access::GetMode(state) == State::MODE_LOAD);
	}

	TEST_CASE_FIXTURE(SaveFixture, "loads a game in the main menu")
	{
		WriteSave("Game", 1);
		State& state = Open(State::MODE_LOAD);
		state.ProcessCommand(Commands::COMMAND_START, nullptr);
		CHECK(GetText(POPUP, "Message") == "Loading");
		CHECK(serialised == 0);
		state.OnUpdate(0.1f);
		CHECK(serialised == 1);
		CHECK(created == 1);
		CHECK_FALSE(IsPopupShown());
		CHECK(&GetState() != base);
		CHECK(GetState().GetParent() == base);
	}

	TEST_CASE_FIXTURE(SaveFixture, "a game that can't be loaded leaves the message")
	{
		WriteSave("Game", 1);
		State& state = Open(State::MODE_LOAD);
		std::filesystem::remove(GetFolder() / "Game.sav");
		Press(DIALOG, "SelectButton");
		for (int i = 0; i < 5; ++i)
			state.OnUpdate(0.1f);
		CHECK(IsPopupShown()); // a quirk
		CHECK(Access::GetMode(state) == (State::MODE_LOAD | State::MODE_POPUP | State::MODE_LOADED));
	}

	TEST_CASE_FIXTURE(SaveFixture, "loads a game in a park")
	{
		WriteSave("Game", 1);
		auto* park = new jpog::test::TestDefaultState();
		GetState().TransferControl(park);
		State& state = Open(State::MODE_LOAD | State::MODE_IN_PARK);
		Press(DIALOG, "SelectButton");
		state.OnUpdate(0.1f);
		CHECK(serialised == 1);
		CHECK(&GetState() == &state);
		state.OnUpdate(0.1f);
		CHECK(&GetState() == park);
		CHECK(created == 0);
	}

	TEST_CASE_FIXTURE(SaveFixture, "the progress")
	{
		Open(State::MODE_SAVE);
		auto& slider = static_cast<PGUISliderBar&>(Find(POPUP, "ProgressSlider"));
		g_oStates.framesDrawn = 0;
		State::StartProgress(80.0f);
		CHECK(slider.GetCurrentValue() == 0.0f);
		State::UpdateProgress(40.0f); // nothing tells how much there is to save
		CHECK(slider.GetCurrentValue() == 0.0f);
		CHECK(g_oStates.framesDrawn == 1);
		State::FinishProgress();
		CHECK(slider.GetCurrentValue() == 80.0f);
		CHECK(g_oStates.framesDrawn == 2);
	}
}

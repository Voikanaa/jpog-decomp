#include "game/AGUICommands.h"
#include "game/AInputMap.h"
#include "game/AOptions.h"
#include "game/TestParkState.h"
#include "ppropertyparser/PProperties.h"
#include "render/GameFiles.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/file/TFile.h"
#include "toshi/kernel/file/TNativeFile.h"

#include <array>
#include <doctest/doctest.h>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using Commands = AGUICommands;
using jpog::test::g_aaiCursorKeys;
using jpog::test::g_oKeyLabels;

namespace
{

constexpr int KEY_ESCAPE = 0x20005;

Toshi::TPCString Pooled(const char* text)
{
	return Toshi::TSystem::GetCStringPool()->Get(text);
}

// The game's files below a folder.
class GameFolder
{
public:
	explicit GameFolder(const std::filesystem::path& folder)
	{
		m_oManager.SetSystemPath("local");
		m_oLocal.SetPrefix(folder.string().c_str());
	}

private:
	Toshi::TFileManager m_oManager;
	Toshi::TNativeFileSystem m_oLocal{"local"}; // mounts itself
};

// A folder with key files of our own.
class KeyFiles
{
public:
	KeyFiles(const char* controls, const char* display) : m_oFolder("jpog_input_map")
	{
		const std::filesystem::path folder = m_oFolder.Get() / "Data" / "GUI";
		std::filesystem::create_directories(folder);
		std::ofstream(folder / "Controls.ini") << controls;
		std::ofstream(folder / "ControlsDisplay.ini") << display;
	}
	const std::filesystem::path& Path() const { return m_oFolder.Get(); }

private:
	jpog::test::TemporaryFolder m_oFolder;
};

std::vector<std::string> KeysOf(AInputMap& map, Commands::eSimJPCommandEnum command)
{
	std::vector<std::string> names;
	auto position = map.FindInputMapping(command);
	while (const int doodad = map.GetNextInputMapping(command, position))
		names.emplace_back(map.GetDoodadName(doodad).GetCString().GetString(0));
	return names;
}

std::vector<int> CommandsOf(AInputMap& map, const char* key)
{
	const int doodad = map.FindDoodad(Pooled(key));
	std::vector<int> commands;
	auto position = map.FindInputMapping(doodad);
	for (auto command = map.GetNextInputMapping(doodad, position); command != Commands::COMMAND_NOT_FOUND;
	     command = map.GetNextInputMapping(doodad, position))
		commands.push_back(command);
	return commands;
}

using Names = std::vector<std::string>;

} // namespace

TEST_SUITE("AInputMap")
{
	TEST_CASE("names of the commands")
	{
		const AGUICommands commands;
		CHECK(Commands::FindCommand(Pooled("OK")) == Commands::COMMAND_OK);
		CHECK(Commands::FindCommand(Pooled("ToggleHUD")) == 0x30);
		CHECK(Commands::FindCommand(Pooled("CameraTranslate")) == 0x95);
		CHECK(Commands::FindCommand(Pooled("ok")) == Commands::COMMAND_NOT_FOUND);
		CHECK(Commands::FindCommand(Toshi::TPCString()) == Commands::COMMAND_NOT_FOUND);
		CHECK(Commands::GetCommandName(Commands::COMMAND_NOT_FOUND).IsEmpty());
		CHECK(Commands::GetCommandName(Commands::COMMAND_CUSTOM).IsEmpty());
		// Every number up to the last command has a name, which finds it again.
		for (int i = 1; i <= Commands::COMMAND_CAMERA_TRANSLATE; ++i)
		{
			const auto command = static_cast<Commands::eSimJPCommandEnum>(i);
			CAPTURE(i);
			REQUIRE_FALSE(Commands::GetCommandName(command).IsEmpty());
			CHECK(Commands::FindCommand(Commands::GetCommandName(command)) == command);
		}
		CHECK(Commands::GetCommandString(Commands::COMMAND_NONE)->IsEmpty());
		CHECK(Commands::GetCommandString(Commands::COMMAND_CUSTOM)->IsEmpty());
	}

	TEST_CASE("keys from the files")
	{
		const KeyFiles files("Up = KEY_W; Up = KEY_UP; Up = KEY_I;\n"
		                     "Left = KEY_A;\n"
		                     "Select = BUTTON_1; Select = KEY_RETURN;\n"
		                     "Place = BUTTON_1;\n"
		                     "Jump = KEY_J; Build = KEY_NONE; Build = 5;\n"
		                     "Close = KEY_ESCAPE; Close = KEY_C;\n",
		                     "Close = KEY_ESCAPE;\n");
		const GameFolder folder(files.Path());
		const AGUICommands commands;
		AOptions options;
		g_oKeyLabels = {{KEY_ESCAPE, "Esc"}, {0x2002E, "Shift links"}};
		AInputMap map;
		CHECK(AInputMap::GetInputMap() == &map);

		CHECK(KeysOf(map, Commands::COMMAND_UP) == Names{"KEY_W", "KEY_UP", "KEY_I"});
		CHECK(KeysOf(map, Commands::COMMAND_BUILD).empty());
		CHECK(CommandsOf(map, "BUTTON_1") == std::vector<int>{Commands::COMMAND_SELECT, Commands::COMMAND_PLACE});
		CHECK(CommandsOf(map, "KEY_J").empty());
		const int up = map.FindDoodad(Pooled("KEY_W"));
		CHECK(map.IsInput(up, Commands::COMMAND_UP));
		CHECK_FALSE(map.IsInput(up, Commands::COMMAND_LEFT));
		// Two keys for each direction, and no more.
		CHECK(g_aaiCursorKeys[0] == std::array{up, 0, map.FindDoodad(Pooled("KEY_A")), 0});
		CHECK(g_aaiCursorKeys[1] == std::array{map.FindDoodad(Pooled("KEY_UP")), 0, 0, 0});

		// The mouse comes first, and the file for display before the other.
		CHECK(map.FindDoodad(Commands::COMMAND_SELECT) == map.FindDoodad(Pooled("BUTTON_1")));
		CHECK(map.FindDoodad(Commands::COMMAND_BUILD) == 0);
		CHECK(map.FindDisplayDoodad(Commands::COMMAND_CLOSE) == KEY_ESCAPE);
		CHECK(map.FindDisplayDoodad(Commands::COMMAND_UP) == 0);
		CHECK(*map.GetMappedName(Commands::COMMAND_CLOSE) == Toshi::TWString("Esc"));
		CHECK(map.GetMappedName(Commands::COMMAND_BUILD)->IsEmpty());
		CHECK(*map.GetDoodadLabel(map.FindDoodad(Pooled("VIRTKEY_SHIFT"))) == Toshi::TWString("Shift links"));
		CHECK(map.FindDoodad(Pooled("KEY_NONE")) == -1);
		CHECK(map.GetDoodadName(-1).IsEmpty());
		AInputMap::Commands others(10);
		CHECK_FALSE(map.Load("Data/GUI/None.ini", others));
		g_oKeyLabels.clear();
	}

	TEST_CASE("changing keys")
	{
		const KeyFiles files("Select = BUTTON_1; Place = BUTTON_1; Place = KEY_RETURN; OK = KEY_RETURN;\n", "");
		const GameFolder folder(files.Path());
		const AGUICommands commands;
		AOptions options;
		AInputMap map;
		const int enter = map.FindDoodad(Pooled("KEY_RETURN"));
		map.AddInputMapping(Commands::COMMAND_OK, enter, Toshi::TInputInterface::EVENT_BUTTON_DOWN); // has it already
		CHECK(KeysOf(map, Commands::COMMAND_OK) == Names{"KEY_RETURN"});
		map.ClearInputMapping(Commands::COMMAND_PLACE);
		CHECK(KeysOf(map, Commands::COMMAND_PLACE).empty());
		CHECK(CommandsOf(map, "BUTTON_1") == std::vector<int>{Commands::COMMAND_SELECT});
		CHECK(CommandsOf(map, "KEY_RETURN") == std::vector<int>{Commands::COMMAND_OK});
		map.AddInputMapping(Commands::COMMAND_PLACE, enter, Toshi::TInputInterface::EVENT_BUTTON_DOWN);
		CHECK(CommandsOf(map, "KEY_RETURN") == std::vector<int>{Commands::COMMAND_OK, Commands::COMMAND_PLACE});
		map.ClearInputMapping(enter);
		CHECK(CommandsOf(map, "KEY_RETURN").empty());
		CHECK(KeysOf(map, Commands::COMMAND_OK).empty());
		CHECK(KeysOf(map, Commands::COMMAND_SELECT) == Names{"BUTTON_1"});
	}

	TEST_CASE("options")
	{
		const KeyFiles files("Up = KEY_W; Down = KEY_S; Select = BUTTON_1; Select = KEY_RETURN;\n", "");
		const GameFolder folder(files.Path());
		const AGUICommands commands;
		AOptions options;
		{
			AInputMap map;
			CHECK(map.GetFlags() == 2); // the edge of the screen scrolls
			CHECK(map.GetProperty(AInputMap::PROPERTY_MOUSE_SENSITIVITY_FP).GetFloat() == 1.0f);
			CHECK(map.FindFlag(map.GetFlagName(AInputMap::FLAG_EDGE_SCROLL)) == AInputMap::FLAG_EDGE_SCROLL);
			CHECK(map.FindFlag(Pooled("OK")) == AInputMap::FLAG_NONE);
			CHECK(map.FindProperty(Pooled("StickSensitivityFP")) == AInputMap::PROPERTY_STICK_SENSITIVITY_FP);
			CHECK(map.FindProperty(map.GetFlagName(AInputMap::FLAG_EDGE_SCROLL)) == AInputMap::PROPERTY_NONE);

			map.SetFlag(AInputMap::FLAG_INVERT_MOUSE_FP);
			map.ClearFlag(AInputMap::FLAG_EDGE_SCROLL);
			map.SetProperty(AInputMap::PROPERTY_MOUSE_SENSITIVITY_FP, PPropertyValue(2.5f));
			map.ClearInputMapping(Commands::COMMAND_UP);
			map.AddInputMapping(Commands::COMMAND_UP, map.FindDoodad(Pooled("KEY_I")),
			                    Toshi::TInputInterface::EVENT_BUTTON_DOWN);
			CHECK(map.SerialiseOptions(options));
		}
		AInputMap map;
		CHECK(KeysOf(map, Commands::COMMAND_UP) == Names{"KEY_W"});
		CHECK(map.DeserialiseOptions(options));
		CHECK(map.GetFlags() == 1);
		CHECK(map.IsFlagSet(AInputMap::FLAG_INVERT_MOUSE_FP));
		CHECK(map.GetProperty(AInputMap::PROPERTY_MOUSE_SENSITIVITY_FP).GetFloat() == 2.5f);
		CHECK(map.GetProperty(AInputMap::PROPERTY_STICK_SENSITIVITY_FP).GetFloat() == 1.0f);
		CHECK(KeysOf(map, Commands::COMMAND_UP) == Names{"KEY_I"});
		CHECK(KeysOf(map, Commands::COMMAND_SELECT) == Names{"BUTTON_1", "KEY_RETURN"});
		CHECK(g_aaiCursorKeys[0] == std::array{map.FindDoodad(Pooled("KEY_I")), map.FindDoodad(Pooled("KEY_S")), 0, 0});
		CHECK(options.GetCurrentProperties()->GetPropertyCount() == 1); // back outside the group
	}

	TEST_CASE("the original's files")
	{
		const std::filesystem::path original = JPOG_ORIGINAL_DIR;
		if (!std::filesystem::exists(original / "Data" / "GUI"))
			return;
		const GameFolder folder(original);
		const AGUICommands commands;
		AOptions options;
		AInputMap map;
		CHECK(KeysOf(map, Commands::COMMAND_SELECT) == Names{"KEY_NUMPADENTER", "KEY_RETURN", "BUTTON_1"});
		CHECK(CommandsOf(map, "KEY_ESCAPE") ==
		      std::vector<int>{Commands::COMMAND_BACK, Commands::COMMAND_CLOSE, Commands::COMMAND_CANCEL});
		CHECK(map.FindDisplayDoodad(Commands::COMMAND_MAIL) == map.FindDoodad(Pooled("KEY_M")));
		CHECK(g_aaiCursorKeys[1] == std::array{map.FindDoodad(Pooled("KEY_UP")), map.FindDoodad(Pooled("KEY_DOWN")),
		                                       map.FindDoodad(Pooled("KEY_LEFT")),
		                                       map.FindDoodad(Pooled("KEY_RIGHT"))});
	}
}

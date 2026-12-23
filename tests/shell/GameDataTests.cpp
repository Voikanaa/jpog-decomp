#include "shell/GameData.h"
#include "toshi/kernel/TKernelInterface.h"

#include <doctest/doctest.h>
#include <filesystem>
#include <fstream>
#include <memory>

using namespace jpog::shell;
namespace fs = std::filesystem;

namespace
{

// A made-up game with three settings; `data` and `file` vary the case of the names.
std::string MakeGame(const fs::path& folder, const char* data = "Data", const char* file = "Constant.ini")
{
	fs::create_directories(folder / data);
	std::ofstream(folder / data / file) << "FloatConstants {\n  ParkKFee = 700;\n  ParkKSatMin = -.1;\n}\nIntConstants "
	                                       "{\n  MaxDinoPopulation = 60;\n}\n";
	return folder.string();
}

struct TemporaryFolder
{
	TemporaryFolder() : path(fs::temp_directory_path() / "jpog_game_data_test")
	{
		fs::remove_all(path);
		fs::create_directories(path);
	}
	~TemporaryFolder() { fs::remove_all(path); }

	fs::path path;
};

} // namespace

TEST_SUITE("GameData")
{
	TEST_CASE("a folder with Data/Constant.ini is a game")
	{
		const TemporaryFolder temporary;
		CHECK(HasGameData(MakeGame(temporary.path / "game")));
		CHECK(HasGameData(MakeGame(temporary.path / "other case", "DATA", "constant.INI")));
		CHECK_FALSE(HasGameData((temporary.path / "missing").string()));
		CHECK_FALSE(HasGameData(temporary.path.string()));
		CHECK_FALSE(HasGameData(""));
	}

	TEST_CASE("the chosen folder is remembered while it holds the game")
	{
		const TemporaryFolder temporary;
		const std::string user = (temporary.path / "user").string() + "/";
		const std::string first = MakeGame(temporary.path / "a folder with a longer name");
		const std::string second = MakeGame(temporary.path / "game");
		CHECK_FALSE(SaveGameFolder(user, first)); // no user folder
		CHECK(LoadGameFolder(user).empty());
		fs::create_directories(user);
		CHECK(LoadGameFolder(user).empty());
		CHECK(SaveGameFolder(user, first));
		CHECK(LoadGameFolder(user) == first);
		CHECK(SaveGameFolder(user, second));
		CHECK(LoadGameFolder(user) == second);
		fs::remove_all(second);
		CHECK(LoadGameFolder(user).empty());
	}

	TEST_CASE("the kernel opens the game's files in the chosen folder")
	{
		const TemporaryFolder temporary;
		const auto kernel = std::make_unique<Toshi::TKernelInterface>(0, nullptr, false);
		UseGameFolder((temporary.path / "missing").string());
		CHECK(CountGameSettings() == 0);
		UseGameFolder(MakeGame(temporary.path / "game"));
		CHECK(CountGameSettings() == 3);
		UseGameFolder(MakeGame(temporary.path / "other case", "DATA", "constant.INI") + "/");
		CHECK(CountGameSettings() == 3);
	}
}

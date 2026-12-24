// The automatic saves.

#include "game/AAutosaveManager.h"
#include "game/AOptions.h"
#include "game/ASaveData.h"
#include "game/TestGameKernel.h"
#include "game/TestParkState.h"
#include "render/GameFiles.h"
#include "toshi/kernel/file/TFile.h"

#include <doctest/doctest.h>
#include <filesystem>

TEST_CASE("AAutosaveManager: saves in turn")
{
	const TestGameKernel kernel;
	const jpog::test::TemporaryFolder folder("jpog_autosave");
	std::filesystem::create_directories(folder.Get() / "Data/SaveGame");
	Toshi::TFileManager::GetFileManager()->FindFileSystem("local")->SetPrefix(folder.Get().string().c_str());
	int saves = 0;
	jpog::test::g_fnRootTask = [&saves](ASaveData&) { ++saves; };
	const auto exists = [&folder](const char* name)
	{ return std::filesystem::exists(folder.Get() / "Data/SaveGame" / name); };

	AOptions options;
	options.PutOption("AutosaveFrequency", 10.0f);
	options.PutOption("AutosaveFiles", 2);
	{
		AAutosaveManager manager;
		CHECK(AAutosaveManager::GetInstance() == &manager);
		REQUIRE(manager.OnCreate());
		CHECK(manager.OnUpdate(20.0f));
		CHECK(saves == 0); // not active yet
		manager.OnActivate();
		manager.OnUpdate(10.0f);
		CHECK(saves == 0);
		manager.OnUpdate(0.5f);
		CHECK(saves == 1);
		CHECK(exists("Autosave1.sav"));
		CHECK_FALSE(exists("Autosave2.sav"));
		manager.OnUpdate(10.0f);
		CHECK(saves == 1);
		manager.OnUpdate(1.0f);
		CHECK(saves == 2);
		CHECK(exists("Autosave2.sav"));
		std::filesystem::remove(folder.Get() / "Data/SaveGame/Autosave1.sav");
		manager.OnUpdate(11.0f);
		CHECK(exists("Autosave1.sav")); // the first one again
		CHECK_FALSE(exists("Autosave3.sav"));
		manager.OnDeactivate();
		manager.OnUpdate(50.0f);
		CHECK(saves == 3);

		options.PutOption("AutosaveFrequency", 0.0f);
		options.PutOption("AutosaveFiles", 5);
		manager.SerialiseOptions(options);
	}
	CHECK(AAutosaveManager::GetInstance() == nullptr);
	int count = 0;
	CHECK(options.GetOption("AutosaveFiles", count));
	CHECK(count == 2);
	jpog::test::g_fnRootTask = nullptr;
}

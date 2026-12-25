#include "game/AMusicManager.h"
#include "game/AOptions.h"
#include "game/FmodApi.h"
#include "game/TestFmod.h"
#include "game/TestGameKernel.h"
#include "game/TestSoundManager.h"
#include "game/UnitFiles.h"

#include <doctest/doctest.h>
#include <filesystem>
#include <fstream>
#include <string>

using jpog::test::g_oStream;

namespace
{

constexpr auto QUIET = static_cast<AMusic::MUSICID>(2);
constexpr auto LOUD = static_cast<AMusic::MUSICID>(3);
constexpr auto LOOPED = static_cast<AMusic::MUSICID>(4);
constexpr auto DISABLED = static_cast<AMusic::MUSICID>(5);

struct MusicFixture
{
	MusicFixture() : folder("jpog_music")
	{
		std::filesystem::create_directories(folder.Get() / "Data/Music");
		const auto track = [](const char* name, int type, const char* volume, int priority, int flags)
		{
			return std::string("Music[") + name + "]\n{\n filename = \"" + name +
			       "\";\n type = " + std::to_string(type) + ";\n volume = " + volume +
			       ";\n priority = " + std::to_string(priority) + ";\n flags = " + std::to_string(flags) + ";\n}\n";
		};
		std::ofstream(folder.Get() / "Data/Music/Music.ini")
		    << track("AMB1", 0, "0.8", 0, 0) << track("AMB2", 0, "0.8", 0, 0)
		    << track("QUIET", 1, "0.8", 0, 0) + track("LOUD", 1, "1", 1, 0) + track("LOOP", 1, "0.8", 1, 2) +
		           track("OFF", 1, "0.8", 9, 1);
		jpog::test::SetGameFolder(folder.Get());
		g_oStream = {};
		REQUIRE(manager.OnCreate());
	}
	~MusicFixture() { manager.OnDestroy(); }

	// Until the track plays at its full volume.
	void Start(AMusic::MUSICID track, unsigned int flags = 0)
	{
		manager.PlayTrack(track, flags, 0.25f, true);
		Update(0.0f); // nothing to fade out
		Update(0.5f);
	}
	void Update(float deltaTime) { manager.OnUpdate(deltaTime); }
	static bool Plays(const char* name)
	{
		return g_oStream.file.ends_with(std::string("\\Data\\Music\\") + name + ".ogg");
	}

	jpog::test::TemporaryFolder folder;
	TestGameKernel kernel;
	AOptions options;
	AMusicManager manager;
};

} // namespace

TEST_SUITE("AMusicManager")
{
	TEST_CASE_FIXTURE(MusicFixture, "a track fades in and out")
	{
		CHECK(AMusicManager::GetInstance() == &manager);
		CHECK(manager.GetCurrentTrack() == AMusic::MUSICID_NONE);
		manager.PlayTrack(DISABLED, 0, 0.25f, true);
		Update(1.0f);
		CHECK(g_oStream.openStreams == 0);

		manager.PlayTrack(QUIET, 0, 0.25f, true);
		Update(0.0f);
		CHECK(manager.GetCurrentTrack() == QUIET);
		CHECK(Plays("QUIET"));
		CHECK(g_oStream.mode == FSOUND_HW2D);
		CHECK(g_oStream.volume == 0);
		// 0.8 * 255 = 204, half of it is 102, and 0.75 of that 76.
		Update(0.125f);
		CHECK(g_oStream.volume == 38);
		Update(0.25f);
		CHECK(g_oStream.volume == 76);
		CHECK(manager.GetTimeLeft() == 10.0f);
		manager.SetMasterVolume(0.5f);
		CHECK(g_oStream.volume == 51);
		CHECK(manager.GetMasterVolume() == 0.5f);

		// It ends a quarter of a second before the end of the file.
		Update(9.5f);
		Update(0.25f);
		CHECK(manager.GetCurrentTrack() == QUIET);
		Update(0.125f);
		CHECK(g_oStream.volume == 25);
		Update(0.125f);
		CHECK(g_oStream.openStreams == 0);
		CHECK(manager.GetCurrentTrack() == AMusic::MUSICID_NONE);
	}

	TEST_CASE_FIXTURE(MusicFixture, "more important tracks interrupt others")
	{
		Start(QUIET);
		manager.PlayTrack(LOUD, 0, 0.5f, true);
		Update(0.25f);
		CHECK(g_oStream.volume == 38);
		CHECK(manager.GetCurrentTrack() == QUIET);
		Update(0.25f);
		CHECK(manager.GetCurrentTrack() == LOUD);
		CHECK(g_oStream.openStreams == 1);
		Update(0.5f);
		CHECK(g_oStream.volume == 95); // 255 / 2 = 127, and 0.75 of that

		// The others wait for the end.
		manager.PlayTrack(LOOPED, 0, 0.5f, true);
		Update(1.0f);
		CHECK(manager.GetCurrentTrack() == LOUD);
		Update(8.75f);
		Update(0.25f);
		CHECK(manager.GetCurrentTrack() == LOOPED);
		CHECK(g_oStream.mode == (FSOUND_HW2D | FSOUND_LOOP_NORMAL));
		Update(0.5f);
		Update(10.5f); // begins again
		CHECK(manager.GetTimeLeft() == 10.0f);
		CHECK(manager.GetCurrentTrack() == LOOPED);

		manager.StopAllMusic(0.25f);
		CHECK(g_oStream.openStreams == 0);
		CHECK(g_oStream.updates == 1);
		Update(1.0f);
		CHECK(g_oStream.openStreams == 0);
	}

	TEST_CASE_FIXTURE(MusicFixture, "pausing fades too")
	{
		Start(QUIET);
		manager.PauseTrack();
		Update(0.5f);
		CHECK(g_oStream.volume == 38);
		CHECK_FALSE(g_oStream.isPaused);
		Update(0.5f);
		CHECK(g_oStream.isPaused);
		Update(1.0f);
		CHECK(manager.GetCurrentTrack() == QUIET);
		manager.ResumeTrack();
		CHECK_FALSE(g_oStream.isPaused);
		CHECK(g_oStream.volume == 0);
		Update(0.75f);
		CHECK(g_oStream.volume == 38);
	}

	TEST_CASE_FIXTURE(MusicFixture, "the ambient music goes on with silence in between")
	{
		manager.StartAmbientLoop();
		Update(119.0f);
		CHECK(g_oStream.openStreams == 0);
		Update(180.0f);
		Update(180.0f);
		CHECK(g_oStream.openStreams == 1);
		const int first = manager.GetCurrentTrack();
		CHECK((first == 0 || first == 1));
		Update(0.5f);

		// After another track the next one follows, not at once but without this one's priority.
		manager.PlayTrack(LOUD, AMusicManager::FLAG_AMBIENT_AFTER, 0.25f, true);
		Update(0.25f);
		CHECK(manager.GetCurrentTrack() == LOUD);
		Update(0.5f);
		Update(9.75f);
		Update(0.25f);
		CHECK(manager.GetCurrentTrack() == AMusic::MUSICID_NONE);
		Update(180.0f);
		Update(180.0f);
		CHECK(manager.GetCurrentTrack() == 1 - first);
	}

	TEST_CASE_FIXTURE(MusicFixture, "FMOD isn't always ready")
	{
		CHECK(manager.IsReadyForMovie());
		g_oStream.canPlay = false;
		manager.PlayTrack(QUIET, 0, 0.25f, true);
		Update(0.0f);
		CHECK_FALSE(manager.IsReadyForMovie());
		Update(1.0f);
		CHECK_FALSE(manager.IsReadyForMovie());
		g_oStream.canPlay = true;
		Update(1.0f);
		CHECK(manager.IsReadyForMovie());
		CHECK(manager.GetCurrentTrack() == QUIET);
	}

	TEST_CASE_FIXTURE(MusicFixture, "the options have the volume")
	{
		options.PutOption("MusicVolume", 0.25f);
		CHECK(manager.DeserialiseOptions(options));
		CHECK(manager.GetMasterVolume() == 0.25f);
		manager.SetMasterVolume(1.0f);
		CHECK(manager.SerialiseOptions(options));
		float volume = 0.0f;
		options.GetOption("MusicVolume", volume);
		CHECK(volume == 1.0f);
	}
}

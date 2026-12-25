// ASoundManager on a fake FMOD. This is a program of its own, as the other tests have a simpler ASoundManager.

#include "game/AMusicManager.h"
#include "game/AOptions.h"
#include "game/ASoundManager.h"
#include "game/FakeFmod.h"
#include "game/GameKernel.h"
#include "game/ParkState.h"
#include "game/TestGameKernel.h"
#include "game/UnitFiles.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TRandom.h"

#include <doctest/doctest.h>
#include <filesystem>
#include <fstream>
#include <string>

using jpog::test::FakeChannel;
using jpog::test::FakeFmod;
using jpog::test::g_oFmod;
using Toshi::TVector3;

namespace
{

Toshi::TRandom s_oRandom;

enum : int // the places in Sound.ini
{
	CLICK,
	ROAR,
	HUM = ROAR + 3,
	RAIN,
	FIRST,
	SECOND,
	URGENT,
	CROWD,
	CROWD_SHARED
};

const char* const SOUNDS = R"(
Sound[SFX_CLICK] { filename = "CLICK"; directory = "GUI"; volume = .5; mindist = 1; maxdist = 2; priority = 0; flags = 200; maxplaying = 2; samples = 0; }
Sound[SFX_ROAR1] { filename = "ROAR1"; directory = "Dino"; volume = 1.0; mindist = 10; maxdist = 50; priority = 3; flags = 0; maxplaying = 0; samples = 3; }
Sound[SFX_ROAR2] { filename = "ROAR2"; directory = "Dino"; volume = 1.0; mindist = 10; maxdist = 50; priority = 3; flags = 0; maxplaying = 0; samples = 0; }
Sound[SFX_ROAR3] { filename = "ROAR3"; directory = "Dino"; volume = 1.0; mindist = 10; maxdist = 50; priority = 3; flags = 0; maxplaying = 0; samples = 0; }
Sound[SFX_HUM] { filename = "HUM_LONG"; directory = "World"; volume = .8; mindist = 5; maxdist = 20; priority = 1; flags = 1; maxplaying = 0; samples = 0; }
Sound[SFX_RAIN] { filename = "RAIN"; directory = "World"; volume = .4; mindist = 5; maxdist = 20; priority = 1; flags = 203; maxplaying = 0; samples = 0; }
Sound[VO_FIRST] { filename = "BAA_FIRST"; directory = "Voice"; volume = .1; mindist = 5; maxdist = 20; priority = 5; flags = 266; maxplaying = 0; samples = 0; }
Sound[VO_SECOND] { filename = "BAB_SECOND"; directory = "Voice"; volume = .1; mindist = 5; maxdist = 20; priority = 5; flags = 266; maxplaying = 0; samples = 0; }
Sound[VO_URGENT] { filename = "BAC_URGENT"; directory = "Voice"; volume = .1; mindist = 5; maxdist = 20; priority = 9; flags = 266; maxplaying = 0; samples = 0; }
Sound[SFX_CROWD] { filename = "CROWD"; directory = "People"; volume = 1.0; mindist = 5; maxdist = 20; priority = 1; flags = 0; maxplaying = 0; samples = 0; }
Sound[SFX_CROWD1] { filename = "CROWD_SH1"; directory = "People"; volume = 1.0; mindist = 5; maxdist = 20; priority = 1; flags = 0; maxplaying = 0; samples = 0; }
)";

struct SoundFixture
{
	SoundFixture() : folder("jpog_sound")
	{
		jpog::test::SetGameFolder(folder.Get());
		g_oFmod.channels.clear();
		g_oFmod.streams.clear();
		g_oFmod.samples.clear();
		g_oFmod.canPlay = true;
		std::filesystem::create_directories(folder.Get() / "Data/Music");
		std::ofstream(folder.Get() / "Data/Music/Music.ini") << "\n";
		for (const char* file :
		     {"GUI/Click.wav", "GUI/unknown.wav", "Dino/steg/Roar1.wav", "Dino/steg/Roar2.wav", "Dino/steg/Roar3.wav",
		      "World/Generic/Hum_Long.wav", "People/People01/Crowd.wav", "People/People01/Crowd_sh1.wav"})
		{
			const std::filesystem::path path = folder.Get() / "Data/Sound" / file;
			std::filesystem::create_directories(path.parent_path());
			std::ofstream(path) << "x";
		}
		std::ofstream(folder.Get() / "Data/Sound/Sound.ini") << SOUNDS;
		sounds = static_cast<ASoundManager*>(kernel->GetScheduler()->CreateTask(ASoundManager::m_sClass, nullptr));
		REQUIRE(sounds->Create());
		sounds->SetLocale();
	}
	~SoundFixture()
	{
		ASoundManager::SetSFXVolume(1.0f);
		ASoundManager::SetVoiceVolume(0.5f);
		sounds->StopVoice();
		kernel->GetScheduler()->DestroyTask(*sounds);
	}
	void LoadAll() const
	{
		sounds->LoadSection(ASample::CLASS_GUI, "");
		sounds->LoadSection(ASample::CLASS_DINO, "steg");
		sounds->LoadSection(ASample::CLASS_WORLD, "Generic");
		sounds->LoadSection(ASample::CLASS_PEOPLE, "People01");
	}

	jpog::test::TemporaryFolder folder;
	TestGameKernel kernel;
	AOptions options;
	ASoundManager* sounds;
};

const TVector3 NEAR_PLACE(3.0f, 4.0f, 0.0f);
const TVector3 FAR_PLACE(100.0f, 0.0f, 0.0f);

} // namespace

void* jpog::GetGameWindow()
{
	return nullptr;
}

Toshi::TRandom& jpog::GetGameRandom()
{
	return s_oRandom;
}

TEST_SUITE("ASoundManager")
{
	TEST_CASE("names and sections")
	{
		SoundFixture fixture;
		CHECK(ASoundManager::GetInstance() == fixture.sounds);
		CHECK(g_oFmod.isRunning);
		CHECK(ASoundManager::FindSampleByEnumName("SFX_HUM") == HUM);
		CHECK(ASoundManager::FindSampleByEnumName("SFX_NOTHING") == -1);
		CHECK(ASoundManager::FindSampleByFilename("ROAR2") == ROAR + 1);
		CHECK(ASoundManager::IsLoopingSample(HUM));
		CHECK_FALSE(ASoundManager::IsLoopingSample(ROAR));
		CHECK_FALSE(ASoundManager::IsLoopingSample(-1));
		CHECK(fixture.sounds->GetSampleName(static_cast<ASound::SFXID>(RAIN)).GetCString() == "RAIN");
		CHECK(fixture.sounds->GetMinDistance(static_cast<ASound::SFXID>(HUM)) == 5.0f);

		CHECK(fixture.sounds->PlaySound(CLICK) == -1); // not loaded
		fixture.LoadAll();
		REQUIRE(g_oFmod.samples.size() == 6); // the crowd's are the same
		const FSOUND_SAMPLE& click = *ASoundManager::GetSample(CLICK)->m_pSample;
		CHECK(click.file.ends_with("\\Data\\Sound\\GUI\\CLICK.wav"));
		CHECK(click.mode == 0x80130);
		CHECK(click.volume == 127);
		CHECK(click.maxPlaying == 2);
		const FSOUND_SAMPLE& roar = *ASoundManager::GetSample(ROAR)->m_pSample;
		CHECK(roar.file.ends_with("\\Data\\Sound\\Dino\\steg\\ROAR1.wav"));
		CHECK(roar.mode == 0x1130);
		CHECK(roar.priority == 3);
		CHECK(roar.minDistance == 10.0f);
		CHECK(roar.maxDistance == 10000.0f);
		CHECK(ASoundManager::GetSample(HUM)->m_pSample->mode == 0x1132);
		CHECK(ASoundManager::GetSample(CROWD)->m_pSample == ASoundManager::GetSample(CROWD_SHARED)->m_pSample);

		fixture.LoadAll(); // nothing new
		CHECK(g_oFmod.samples.size() == 6);
		CHECK(fixture.sounds->UnLoadInGameSections()); // does nothing, as in the original
		ASoundManager::GetSample(ROAR)->Unload();
		CHECK(roar.isFree);
		CHECK_FALSE(click.isFree);
		CHECK(ASoundManager::GetSample(ROAR)->Play(0) == -1);
	}

	TEST_CASE("the first sections")
	{
		SoundFixture fixture;
		CHECK(fixture.sounds->LoadInitialSections());
		CHECK(ASoundManager::GetSample(CLICK)->m_pSample != nullptr);
		CHECK(ASoundManager::GetSample(HUM)->m_pSample != nullptr);
		CHECK(ASoundManager::GetSample(ROAR)->m_pSample == nullptr);
	}

	TEST_CASE("a channel")
	{
		SoundFixture fixture;
		fixture.LoadAll();
		ASoundManager& sounds = *fixture.sounds;
		const int channel = sounds.PlaySound(CLICK, 0, 0.5f);
		REQUIRE(channel > 0xFFF);
		const FakeChannel& fake = g_oFmod.Channel(channel);
		CHECK_FALSE(fake.isPaused);
		CHECK(fake.volume == 63); // 127 / 2
		CHECK(sounds.GetSound(channel) == CLICK);
		CHECK(sounds.GetSampleNameFromChannel(channel).GetCString() == "CLICK");
		sounds.SetVolume(channel, 4.0f);
		CHECK(fake.volume == 255);
		CHECK(sounds.GetVolume(channel) == 1.0f);
		CHECK(sounds.SetPitch(channel, 1.5f));
		CHECK(fake.frequency == 33075);
		CHECK(sounds.GetPitch(channel) == 1.5f);
		CHECK(sounds.SetPan(channel, -1.0f));
		CHECK(fake.pan == 0);
		CHECK(sounds.GetPan(channel) == -1.0f);
		sounds.SetPan(channel, 1.0f);
		CHECK(fake.pan == 255);
		// The GUI's sounds can't be paused.
		sounds.SetPaused(channel, true);
		CHECK_FALSE(sounds.GetPaused(channel));

		CHECK(sounds.StopSound(channel));
		CHECK(g_oFmod.channels.empty());
		CHECK(sounds.GetSound(channel) == -1);
		CHECK_FALSE(sounds.SetPosition(channel, NEAR_PLACE));
		CHECK(sounds.SetVolume(-1, 1.0f));
		CHECK_FALSE(sounds.SetPitch(-1, 1.0f));
		CHECK(sounds.GetVolume(-1) == 0.0f);
		g_oFmod.canPlay = false;
		CHECK(sounds.PlaySound(CLICK) == -1);
		CHECK(sounds.PlaySound(-1) == -1);
	}

	TEST_CASE("sounds in the park")
	{
		SoundFixture fixture;
		fixture.LoadAll();
		ASoundManager& sounds = *fixture.sounds;
		sounds.SetListenerPosition(TVector3(0.0f, 1.0f, 2.0f));
		sounds.SetListenerVelocity(TVector3(3.0f, 4.0f, 5.0f));
		sounds.SetListenerOrientation(TVector3(1.0f, 0.5f, 0.0f), TVector3(0.0f, -1.0f, 0.0f));
		sounds.OnUpdate(0.1f);
		CHECK(g_oFmod.listener ==
		      std::vector<float>{0.0f, -1.0f, 2.0f, 3.0f, -4.0f, 5.0f, 1.0f, -0.5f, 0.0f, 0.0f, 1.0f, 0.0f});

		CHECK(sounds.PlaySound3D(ROAR + 1, FAR_PLACE) == -1);
		CHECK(sounds.PlaySound3D(HUM, FAR_PLACE) != -1); // it may come nearer
		const int channel = sounds.PlaySound3D(ROAR + 1, NEAR_PLACE, ASoundManager::FLAG_START_PAUSED, 1.0f);
		REQUIRE(channel != -1);
		CHECK(sounds.GetPaused(channel));
		CHECK(g_oFmod.Channel(channel).position == std::vector<float>{3.0f, -4.0f, 0.0f});
		CHECK(sounds.SetVelocity(channel, TVector3(1.0f, 1.0f, 1.0f)));
		CHECK(g_oFmod.Channel(channel).velocity == std::vector<float>{1.0f, -1.0f, 1.0f});
		sounds.SetPaused(channel, false);
		CHECK_FALSE(sounds.GetPaused(channel));

		// One of three.
		bool aHeard[3] = {};
		for (int i = 0; i < 30; ++i)
		{
			const int roar = sounds.PlaySound3D(ROAR, NEAR_PLACE);
			REQUIRE(sounds.GetSound(roar) >= ROAR);
			REQUIRE(sounds.GetSound(roar) < ROAR + 3);
			aHeard[sounds.GetSound(roar) - ROAR] = true;
			sounds.StopSound(roar);
		}
		CHECK((aHeard[0] && aHeard[1] && aHeard[2]));

		sounds.StopSounds(ASample::CLASS_DINO);
		CHECK(g_oFmod.Find("ROAR2.wav") == -1);
		CHECK(g_oFmod.Find("HUM_LONG.wav") != -1);
		sounds.StopAllSounds();
		CHECK(g_oFmod.channels.empty());
	}

	TEST_CASE("streams")
	{
		SoundFixture fixture;
		const int channel = fixture.sounds->PlaySound(RAIN);
		REQUIRE(channel != -1);
		const FSOUND_STREAM& stream = *g_oFmod.streams.back();
		CHECK(stream.file.ends_with("\\Data\\Sound\\World\\RAIN.wav"));
		CHECK(stream.mode == 0x80002);
		CHECK(g_oFmod.Channel(channel).volume == 102); // .4
		fixture.sounds->StopSound(channel);
		CHECK(stream.isClosed);
	}

	TEST_CASE("pausing")
	{
		SoundFixture fixture;
		fixture.LoadAll();
		ASoundManager& sounds = *fixture.sounds;
		const int hum = sounds.PlaySound3D(HUM, NEAR_PLACE);
		const int roar = sounds.PlaySound3D(ROAR + 1, NEAR_PLACE, ASoundManager::FLAG_START_PAUSED, 1.0f);
		const int voice = sounds.PlaySound(FIRST);
		ASoundManager::Pause(true);
		ASoundManager::Pause(true);
		CHECK(ASoundManager::IsPaused());
		CHECK(sounds.GetPaused(hum));
		CHECK(sounds.GetSound(voice) == -1);
		CHECK(sounds.PlaySound(SECOND) == -1);
		CHECK_FALSE(sounds.GetPaused(sounds.PlaySound(CLICK)));
		const int crowd = sounds.PlaySound3D(CROWD, NEAR_PLACE);
		CHECK(sounds.GetPaused(crowd));
		CHECK_FALSE(sounds.SetPitch(hum, 1.0f));

		ASoundManager::UnPause(true);
		CHECK(sounds.GetPaused(hum));
		ASoundManager::UnPause(true);
		CHECK_FALSE(sounds.GetPaused(hum));
		CHECK_FALSE(sounds.GetPaused(crowd));
		CHECK(sounds.GetPaused(roar)); // its owner's choice
		ASoundManager::Pause(false);
		ASoundManager::Pause(false);
		ASoundManager::ResetPause();
		CHECK_FALSE(ASoundManager::IsPaused());
		CHECK_FALSE(sounds.GetPaused(hum));
	}

	TEST_CASE("voices")
	{
		SoundFixture fixture;
		ASoundManager& sounds = *fixture.sounds;
		const int first = sounds.PlaySound(FIRST, ASoundManager::FLAG_INTERRUPT, 1.0f);
		REQUIRE(first != -1);
		CHECK(g_oFmod.streams.back()->file.ends_with("\\Data\\Sound\\Voice\\BA\\A\\BAA_FIRST.wav"));
		CHECK(g_oFmod.Channel(first).volume == 127); // of the voices, not of the file
		CHECK(sounds.PlaySound(FIRST) == -1);
		// The next has to wait for its turn, but gets the channel of the first.
		CHECK(sounds.PlaySound(SECOND) == first);
		CHECK(g_oFmod.Find("SECOND.wav") == -1);
		CHECK(sounds.GetSound(first) == SECOND);
		// A more important one doesn't.
		const int urgent = sounds.PlaySound(URGENT);
		CHECK(g_oFmod.Find("URGENT.wav") == urgent);
		CHECK(g_oFmod.CountOpenStreams() == 1);
		CHECK(sounds.IsReadyForMovie());

		g_oFmod.streams.back()->onEnd(g_oFmod.streams.back().get(), nullptr, 0, nullptr);
		CHECK_FALSE(sounds.IsReadyForMovie()); // the stream is still open
		sounds.OnUpdate(0.1f);
		CHECK(g_oFmod.CountOpenStreams() == 0);
		CHECK(sounds.IsReadyForMovie());
		CHECK(sounds.PlaySound(FIRST) == -1); // too soon
		CHECK(sounds.PlaySound(FIRST, ASoundManager::FLAG_INTERRUPT, 1.0f) != -1);
		sounds.StopVoice();
		CHECK(g_oFmod.CountOpenStreams() == 0);

		// A voice without a channel starts later.
		g_oFmod.canPlay = false;
		CHECK(sounds.PlaySound(SECOND, ASoundManager::FLAG_INTERRUPT, 1.0f) == -1);
		CHECK_FALSE(sounds.IsReadyForMovie());
		g_oFmod.canPlay = true;
		sounds.OnUpdate(0.1f);
		CHECK(g_oFmod.Find("SECOND.wav") != -1);
	}

	TEST_CASE("volumes and options")
	{
		SoundFixture fixture;
		fixture.LoadAll();
		ASoundManager& sounds = *fixture.sounds;
		const int click = sounds.PlaySound(CLICK);
		const int hum = sounds.PlaySound3D(HUM, NEAR_PLACE);
		ASoundManager::SetSFXVolume(0.5f);
		CHECK(g_oFmod.Channel(click).volume == 63);
		CHECK(g_oFmod.Channel(hum).volume == 204);
		ASoundManager::SetAmbientVolume(0.5f);
		CHECK(g_oFmod.Channel(hum).volume == 102);
		CHECK(ASoundManager::GetSFXVolume() == 0.5f);

		sounds.SetPanSeparation(0.0f);
		CHECK(g_oFmod.speakerMode == 2);
		sounds.SetPanSeparation(0.25f);
		CHECK(g_oFmod.speakerMode == 4);
		CHECK(g_oFmod.panSeparation == 0.25f);
		CHECK(sounds.SerialiseOptions(fixture.options));
		ASoundManager::SetSFXVolume(1.0f);
		ASoundManager::SetAmbientVolume(1.0f);
		sounds.SetPanSeparation(1.0f);
		CHECK(sounds.DeserialiseOptions(fixture.options));
		CHECK(ASoundManager::GetSFXVolume() == 0.5f);
		CHECK(ASoundManager::GetAmbientVolume() == 0.5f);
		CHECK(sounds.GetPanSeparation() == 0.25f);
		ASoundManager::SetAmbientVolume(1.0f);
	}
}

// AWeatherManager with its light, rain, lightning and sky. A program of its own, as the other tests replace the
// weather.

#include "game/ACamera.h"
#include "game/AMusicManager.h"
#include "game/ASky.h"
#include "game/AWeatherManager.h"
#include "game/FrameTime.h"
#include "game/OriginalSaves.h"
#include "game/ParticlePark.h"
#include "game/SaveFixture.h"
#include "game/TestSoundManager.h"
#include "game/TestWeatherLink.h"
#include "simjpterrain/APerlinNoise.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TPlane.h"
#include "toshi/lineshader/TLineShader.h"
#include "toshi/render/TAtmosphere.h"
#include "toshi/render/TCameraObject.h"
#include "toshi/render/TScene.h"
#include "toshi/render/TSun.h"

#include <algorithm>
#include <doctest/doctest.h>
#include <filesystem>
#include <string>

using doctest::Approx;
using jpog::test::FakeSysMesh;
using jpog::test::g_aChannels;
using jpog::test::g_aEvents;
using jpog::test::g_aTreeDensities;
using jpog::test::g_oLook;
using Toshi::TVector3;
using Weather = AWeatherManager;

namespace
{

constexpr int THUNDER = 0x2EA;
constexpr int WARNING = 0x21B;
constexpr int GROUPS_LOW = 8; // of ten drops, in light rain with the least detail

const std::string CONSTANTS = "FloatConstants { WorldCamMinPitch = -52; WorldCamMaxPitch = -5; "
                              "WorldCamMinDistance = 12; WorldCamMaxDistance = 100; WeatherTimeBetweenThunder = 2.0; "
                              "WeatherChanceOfLightningHittingFence = 0.0; "
                              "WeatherChanceOfLightningHittingStructure = 0.0; "
                              "WeatherChanceOfLightningHittingDino = 0.0; "
                              "WeatherLightningElecFenceMultiplier = 1.0; "
                              "WeatherLightningFenceDamage = 300.0; "
                              "WeatherLightningBuildingDamage = 50.0; "
                              "WeatherChanceOfLightningWithThunder = ";
const std::string MORE_CONSTANTS = "; }\nIntConstants { TreeDensityGainedInLightRain = 10; "
                                   "TreeDensityGainedInHeavyRain = 10; TreeDensityLostInHeatwave = 10; "
                                   "TreeDensityUpdate = 2; TornadoBorderStartRange = 5; }\n";

// A setting whose numbers all follow from `value`.
std::string MakeSetting(int value)
{
	const std::string number = std::to_string(value);
	const std::string colour = "{" + number + ", " + std::to_string(value + 1) + ", " + std::to_string(value + 2) + "}";
	const std::string light = "{0." + number + ", 0." + number + ", 0." + number + "}";
	return "setting { deepoceancolour = " + colour + "; pc_fogcolour = " + colour + "; pc_fognear = 0." + number +
	       "; pc_fogfar = 0.9; clouds { numclouds = 3; } pc_scatlight = {0." + number +
	       ", 0.2, 0.3, 0.4, 0.5, 60.0, 70.0, 0.8, 0.1, 0.9, 1, 2, 3, 4, 5, 6, 0.1, 0.2, 0.3, 0.5}; lights { "
	       "pc_ambient = " +
	       light + "; pc_sun = {0.5, 0.5, 0.5}; pc_shadow = 0.25; } sky { pc_fronttop = " + colour +
	       "; pc_frontbot = {255, 0, 0}; pc_backtop = {0, 255, 0}; pc_backbot = {0, 0, 255}; } }\n";
}

std::string MakeWeather(const char* name, int value, int percent)
{
	return std::string(name) + " { drylength = 100.0; wetlength = 100.0; dryprobability = " + std::to_string(percent) +
	       "; wetprobability = " + std::to_string(percent) + "; minwindspeedKPH = 40.0; maxwindspeedKPH = 40.0;\n" +
	       MakeSetting(value) + "}\n";
}

std::string MakeWeathers()
{
	return "pc_structurescale = 0.5;\npc_dinoscale = 1.0;\npc_treescale = 2.0;\n" + MakeWeather("normal", 10, 100) +
	       MakeWeather("lightrain", 20, 0) + MakeWeather("heavyrain", 30, 0) + MakeWeather("tornado", 40, 0) +
	       MakeWeather("heatwave", 50, 0);
}

// The renderer finds these by name, so the linker would drop them.
struct RendererClasses
{
	RendererClasses() { REQUIRE(Toshi::TClass::Find("TLineShaderHAL", nullptr) == &Toshi::TLineShaderHAL::m_sClass); }
};

struct WeatherPark : RendererClasses, jpog::test::ParticlePark
{
	explicit WeatherPark(const std::string& lightningChance = "0.0", const std::string& weathers = MakeWeathers())
	{
		folder.Write("Data/Constant.ini", jpog::test::ToBytes(CONSTANTS + lightningChance + MORE_CONSTANTS));
		AConstants::Initialise();
		folder.Write("Data/Rain.ppm", jpog::test::ToBytes("P6\n1 1\n255\n\x01\x02\x03"));
		folder.Write("Data/Weather.ini", jpog::test::ToBytes(weathers));
		folder.Write("Data/Units/Tornado.ini",
		             jpog::test::ToBytes("Unit { Name = Tornado; TClass = TestWall; FootprintX = 1; FootprintY = 1; }\n"
		                                 "Animations { Model = tower; }\n"));
		g_oLook = {};
		jpog::test::g_pParkContext = &context;
		jpog::test::g_oRandom.SetSeed(1);
		jpog::test::FakeTextureFactory::s_bHasFiles = true;
		g_aEvents.clear();
		g_aTreeDensities.clear();
		g_aChannels.clear();
		jpog::test::g_aShown.clear();
		BuildingFixture::park.time.Create();
		weather = Create();
		jpog::test::ParkManagerAccess::SetWeatherManager(weather);
	}
	~WeatherPark()
	{
		jpog::test::ParkManagerAccess::SetWeatherManager(nullptr);
		Destroy(weather);
		jpog::test::FakeTextureFactory::s_bHasFiles = false;
		jpog::test::g_pParkContext = nullptr;
	}

	static Weather* Create()
	{
		auto* created = static_cast<Weather*>(GetScheduler().CreateTask(Weather::m_sClass, nullptr));
		REQUIRE(created->Create());
		return created;
	}
	static void Destroy(Weather* destroyed)
	{
		GetScheduler().DestroyTask(*destroyed);
		GetScheduler().Update();
	}
	struct Updater : Weather // to reach its protected function
	{
		using Weather::OnUpdate;
	};
	void Update(float deltaTime) { (weather->*(&Updater::OnUpdate))(deltaTime); }
	void FinishFade()
	{
		Update(11.5f);
		Update(0.0f);
	}
	static int CountSounds(int sound)
	{
		return static_cast<int>(std::count_if(g_aChannels.begin(), g_aChannels.end(),
		                                      [&](const auto& channel) { return channel.second.sound == sound; }));
	}

	AMusicManager music;
	Weather* weather;
};

} // namespace

TEST_SUITE("AWeatherManager")
{
	TEST_CASE("the first weather")
	{
		WeatherPark park;
		Weather& weather = *park.weather;
		CHECK(weather.GetCurrentWeather() == Weather::WEATHER_NORMAL);
		CHECK(weather.GetNextWeather() == Weather::WEATHER_NORMAL);
		CHECK_FALSE(weather.IsRaining());
		CHECK(weather.GetNextTemperature() == 23.5f);
		CHECK(weather.GetCurrentTemperature() >= 28.0f);
		CHECK(weather.GetCurrentTemperature() <= 34.0f);
		CHECK(weather.GetWindStrengthInKPH() == 40.0f);
		CHECK(weather.GetWindStrengthInMPH() == Approx(24.856f));
		CHECK(weather.GetWindStrengthAsMag() == Approx(0.8f));

		// Its light, ocean and sky
		CHECK(g_oLook.ambient.x == Approx(0.1f));
		CHECK(g_oLook.sun.x == Approx(0.5f));
		CHECK(g_oLook.background[0] == 10);
		CHECK(g_oLook.background[2] == 12);
		CHECK(g_oLook.scattering.sunTheta == Approx(1.0471976f));
		CHECK(g_oLook.waterRoughness == 0.1875f);
		CHECK(g_oLook.grassScale == 1.0f);
		CHECK(park.context.GetAtmosphere().GetNear() == Approx(0.1f));
		CHECK(park.context.GetSun().GetBiasInterp() == Approx(0.5f));
		CHECK(weather.GetSky().GetSkyRadius() == Approx(325.12344f));
		CHECK(jpog::test::g_fButterflies == 1.0f);

		TVector3 colour;
		weather.GetLightAmbientStructures(Weather::WEATHER_TORNADO, colour);
		CHECK(colour.x == Approx(0.2f));
		weather.GetLightAmbientDinosaurs(Weather::WEATHER_TORNADO, colour);
		CHECK(colour.x == Approx(0.4f));
	}

	TEST_CASE("without its file")
	{
		WeatherPark park("0.0", "");
		CHECK(park.weather->GetCurrentWeather() == Weather::WEATHER_NORMAL);
		TVector3 colour(1.0f, 1.0f, 1.0f);
		park.weather->GetLightAmbient(Weather::WEATHER_HEAT, colour);
		CHECK(colour.x == 0.0f);
	}

	TEST_CASE("one weather fades into the next one")
	{
		WeatherPark park;
		Weather& weather = *park.weather;
		weather.SetWeather(Weather::WEATHER_LIGHT_RAIN);
		CHECK(weather.GetCurrentWeather() == Weather::WEATHER_LIGHT_RAIN);
		CHECK(weather.GetPreviousWeather() == Weather::WEATHER_NORMAL);
		CHECK(jpog::test::g_iAmbientWeather == Weather::WEATHER_LIGHT_RAIN);
		CHECK(weather.IsRaining());
		CHECK(weather.GetWeatherInterp() == 0.0f);
		CHECK(weather.GetDinoRageTimeModifier() == 0.5f);
		CHECK(weather.GetCleanerSpeedModifier() == Approx(0.85f));
		CHECK(jpog::test::g_fButterflies == 0.0f);

		// The fade takes 5 seconds.
		park.Update(2.5f);
		CHECK(weather.GetWeatherInterp() == Approx(0.5f));
		CHECK(weather.GetRainMag() == Approx(0.5f));
		CHECK(g_oLook.ambient.x == Approx(0.15f));
		CHECK(g_oLook.scattering.betaMie == Approx(0.15f));
		CHECK(g_oLook.background[0] == 15);
		CHECK(g_oLook.dropletFrequency == Approx(0.15f));
		park.FinishFade();
		CHECK(weather.GetWeatherInterp() == 1.0f);
		CHECK(weather.GetRainMag() == 1.0f);
		CHECK(g_oLook.ambient.x == Approx(0.2f));
		CHECK(weather.GetPreviousWeather() == Weather::WEATHER_LIGHT_RAIN);

		// After its length the next one comes.
		park.Update(100.0f);
		CHECK(weather.GetCurrentWeather() == Weather::WEATHER_NORMAL);
		CHECK(g_oLook.dropletFrequency == 0.0f);
	}

	TEST_CASE("a heatwave")
	{
		WeatherPark park;
		Weather& weather = *park.weather;
		weather.SetWeather(Weather::WEATHER_HEAT);
		CHECK(weather.GetVisitorThirstModifier() == 10.0f);
		CHECK(weather.GetDinoThirstModifier() == 2.0f);
		park.FinishFade();
		CHECK(g_oLook.grassScale == 0.5f);
		CHECK(g_oLook.waterHeight == Approx(0.6f));

		// One tree less every tenth of its length; only every second time it shows.
		g_aTreeDensities.clear();
		for (int i = 0; i < 2; ++i)
			park.Update(10.5f);
		REQUIRE(g_aTreeDensities.size() == 2);
		CHECK(g_aTreeDensities[0].change == -1);
		CHECK(g_aTreeDensities[0].isShown != g_aTreeDensities[1].isShown);
	}

	TEST_CASE("a tornado")
	{
		WeatherPark park;
		Weather& weather = *park.weather;
		CHECK(weather.GetTornadoPos().x == 0.0f);
		weather.OverrideNextWeather(Weather::WEATHER_TORNADO);
		park.Update(50.0f);
		CHECK(jpog::test::g_aShown == std::vector<std::string>{"movie 9"});
		park.Update(60.0f);
		CHECK(weather.GetCurrentWeather() == Weather::WEATHER_TORNADO);
		CHECK(g_aEvents == std::vector<int>{jpog::test::EVENT_TORNADO_POPUP});
		CHECK(park.CountSounds(WARNING) == 1);
		const TVector3 place = weather.GetTornadoPos();
		const float edge = std::min({place.x, place.z, 128.0f - place.x, 128.0f - place.z});
		CHECK(edge <= 6.0f);
		CHECK(place.x + place.z > 0.0f);

		// It goes when the next weather has faded in.
		weather.SetWeather(Weather::WEATHER_NORMAL);
		park.FinishFade();
		CHECK(weather.GetTornadoPos().x == 0.0f);
		CHECK(weather.GetTornadoPos().z == 0.0f);
	}

	TEST_CASE("the weather can be locked")
	{
		WeatherPark park;
		park.weather->LockCurrentWeatherType(true);
		park.weather->OverrideNextWeather(Weather::WEATHER_HEAT);
		park.Update(200.0f);
		CHECK(park.weather->GetCurrentWeather() == Weather::WEATHER_NORMAL);
		CHECK(park.weather->GetNextWeather() == Weather::WEATHER_NORMAL);
	}

	TEST_CASE("cheats")
	{
		WeatherPark park;
		Weather& weather = *park.weather;
		weather.SetCheat(Weather::CHEAT_HEAT);
		CHECK(weather.GetCurrentWeather() == Weather::WEATHER_HEAT);
		CHECK(weather.GetNextNextWeather() == Weather::WEATHER_HEAT);
		weather.SetCheat(Weather::CHEAT_RAIN);
		CHECK(weather.GetCurrentWeather() == Weather::WEATHER_LIGHT_RAIN);
		for (int i = 0; i < 4; ++i)
		{
			weather.SetWeather(weather.GetNextWeather());
			CHECK(weather.GetNextNextWeather() != Weather::WEATHER_NORMAL);
			CHECK(weather.GetNextNextWeather() != Weather::WEATHER_HEAT);
		}
		weather.SetCheat(Weather::CHEAT_SUNNY);
		CHECK(weather.GetCurrentWeather() == Weather::WEATHER_NORMAL);

		weather.SetWeather(Weather::WEATHER_TORNADO);
		weather.SetCheat(Weather::CHEAT_NO_TORNADO);
		CHECK(weather.GetCurrentWeather() == Weather::WEATHER_NORMAL);
	}

	TEST_CASE("the season chooses the weather")
	{
		WeatherPark park;
		for (const auto kind : {Weather::WEATHER_NORMAL, Weather::WEATHER_HEAT})
			for (const auto season : {Weather::SEASON_DRY, Weather::SEASON_WET})
				park.weather->SetWeatherProbability(kind, season, kind == Weather::WEATHER_HEAT ? 101 : 0);
		park.Update(150.0f);
		CHECK(park.weather->GetNextNextWeather() == Weather::WEATHER_HEAT);
		CHECK(park.weather->GetCurWeatherMonth() == park.weather->GetNextWeatherMonth());
	}

	TEST_CASE("thunder and lightning")
	{
		WeatherPark park("1.0");
		Weather& weather = *park.weather;
		weather.SetWeather(Weather::WEATHER_HEAVY_RAIN);
		CHECK(weather.GetHelicopterSpeedModifier() == 0.5f);
		park.FinishFade();
		g_aChannels.clear();

		// It strikes near what the camera looks at, and everything gets brighter.
		for (int i = 0; i < 70 && park.CountSounds(THUNDER) == 0; ++i)
			park.Update(0.1f);
		CHECK(park.CountSounds(THUNDER) == 1);
		CHECK(g_oLook.ambient.x > 0.3f);

		// Lightning is a strip with its branch.
		FakeSysMesh::s_apRendered.clear();
		weather.RenderLightning(park.planes[0]);
		REQUIRE(FakeSysMesh::s_apRendered.size() >= 2);
		const FakeSysMesh& strip = *FakeSysMesh::s_apRendered.front();
		CHECK(strip.m_uiNumVertices == strip.m_uiNumIndices);
		CHECK(strip.m_aVertices[0].y <= strip.m_aVertices[2].y);

		weather.SetWeather(Weather::WEATHER_NORMAL);
		park.FinishFade();
		FakeSysMesh::s_apRendered.clear();
		weather.RenderLightning(park.planes[0]);
		CHECK(FakeSysMesh::s_apRendered.empty());
	}

	TEST_CASE("lightning strikes a fence")
	{
		WeatherPark park("1.0");
		REQUIRE(park.Build(28.0f, 28.0f, 76.0f, 28.0f));
		park.weather->SetWeather(Weather::WEATHER_HEAVY_RAIN);
		park.FinishFade();
		const auto isHurt = [&]
		{
			for (int x = 32; x < 76; x += 8)
				if (park.WallAt(x, 28).GetHealth() < 1000.0f)
					return true;
			return false;
		};
		for (int i = 0; i < 400 && !isHurt(); ++i)
			park.Update(0.1f);
		CHECK(isHurt());
	}

	TEST_CASE("thunder without lightning")
	{
		WeatherPark park;
		park.weather->CreateThunderFlash();
		CHECK(park.CountSounds(THUNDER) == 1);
		park.weather->UpdateLightning(0.05f);
		CHECK(g_oLook.ambient.x >= 0.1f);
		FakeSysMesh::s_apRendered.clear();
		park.weather->RenderLightning(park.planes[0]);
		CHECK(FakeSysMesh::s_apRendered.empty());
	}

	TEST_CASE("the rain")
	{
		WeatherPark park;
		Weather& weather = *park.weather;
		const auto render = [&](float deltaTime)
		{
			jpog::test::SetFrameTime(park.GetScheduler(), deltaTime);
			FakeSysMesh::s_apRendered.clear();
			weather.Render(park.planes[0], nullptr);
			return static_cast<int>(FakeSysMesh::s_apRendered.size());
		};
		auto& scene =
		    *static_cast<Toshi::TScene*>(park.renderer.GetSystemResource(Toshi::TRenderInterface::SYSRESOURCE_SCENE));
		Toshi::TCameraObject* view = scene.CreateCamera("view", nullptr);
		scene.SetCurrentCamera(view);
		CHECK(render(0.1f) == 0);
		weather.SetWeather(Weather::WEATHER_LIGHT_RAIN);
		park.FinishFade();
		int most = 0;
		for (int i = 0; i < 100; ++i)
			most = std::max(most, render(0.02f));
		CHECK(most > 0);
		CHECK(most <= GROUPS_LOW);
		const FakeSysMesh& drops = *FakeSysMesh::s_apRendered.front();
		CHECK(drops.m_uiNumVertices == 40);
		CHECK(drops.m_uiNumIndices == 60);
		CHECK(drops.m_aVertices[2].y == Approx(drops.m_aVertices[0].y + 9.0f));

		// It falls, but not while the game is paused.
		const float y = drops.m_aVertices[0].y;
		weather.SetAestheticsPaused(true);
		render(0.02f);
		CHECK(std::any_of(FakeSysMesh::s_apRendered.begin(), FakeSysMesh::s_apRendered.end(),
		                  [&](const FakeSysMesh* mesh) { return mesh->m_aVertices[0].y == y; }));
		scene.SetCurrentCamera(nullptr);
	}

	TEST_CASE("the wind")
	{
		WeatherPark park;
		Weather& weather = *park.weather;
		const TVector3 before = weather.GetWindDir();
		CHECK(before.Magnitude() == Approx(1.0f));
		CHECK(g_oLook.grassWind.x == before.x);
		const float calm = weather.GetWindMagAtPos(10.0f, 20.0f);
		CHECK(calm >= 0.0f);
		CHECK(calm <= 1.0f);
		CHECK(weather.GetWindStrengthAtPosKPH(10.0f, 20.0f) == Approx(calm * 40.0f));
		park.Update(0.3f);
		CHECK(Toshi::TMath::Abs(g_oLook.waterWind.x) + Toshi::TMath::Abs(g_oLook.waterWind.y) > 0.0f);
	}

	TEST_CASE("the light for developers")
	{
		WeatherPark park;
		park.folder.Write("Light.ini", jpog::test::ToBytes("Ambient = {0.25, 0.5, 2.0};\nDiffuse = {0.75, 0.5, "
		                                                   "0.25};\nScales = {1.0, 1.0, 1.0};\n"));
		park.weather->LoadAmbientAndDiffuse();
		CHECK(g_oLook.ambient.x == 0.25f);
		CHECK(g_oLook.ambient.z == 1.0f);
		CHECK(g_oLook.sun.x == 0.75f);
	}

	TEST_CASE("the change is announced")
	{
		WeatherPark park;
		struct Listener
		{
			Weather::AWeatherChangedEvent last{};
			int count = 0;
			static bool TSTDCALL OnChange(Listener* listener, Weather*, Weather::AWeatherChangedEvent* event)
			{
				listener->last = *event;
				++listener->count;
				return true;
			}
		} listener;
		Toshi::TListener<Listener, Weather, Weather::AWeatherChangedEvent> connection;
		connection.Connect(&park.weather->GetWeatherChangeEmitter(), &listener, &Listener::OnChange, 0);
		park.weather->SetWeather(Weather::WEATHER_HEAT);
		CHECK(listener.count == 1);
		CHECK(listener.last.m_eWeather == Weather::WEATHER_HEAT);
		CHECK(listener.last.m_fTemperature == park.weather->GetCurrentTemperature());
	}

	TEST_CASE("saving and loading")
	{
		WeatherPark park;
		park.weather->SetWeather(Weather::WEATHER_HEAT);
		park.Update(2.0f);
		Weather* other = WeatherPark::Create();
		const std::string text = jpog::test::CheckSaved(*park.weather, *other);
		CHECK(text.find("CurWeatherType = 4") != std::string::npos);
		CHECK(other->GetCurrentWeather() == Weather::WEATHER_HEAT);
		CHECK(other->GetCurrentTemperature() == Approx(park.weather->GetCurrentTemperature()));
		WeatherPark::Destroy(other);
	}

	TEST_CASE("the original's saves")
	{
		if (!std::filesystem::exists(std::filesystem::path(JPOG_ORIGINAL_DIR) / "Data/Missions/Islands"))
			return;
		// Loading begins the weather again, which chooses the length of the fade and finishes it.
		WeatherPark park;
		CHECK(jpog::test::CheckOriginalSaves(
		          "AWeatherManager", [&](ASaveData& data) { park.weather->Deserialise(data); }, [&](ASaveData& data)
		          { park.weather->Serialise(data); }, "(CurFadeIn|CurFadeOut|EndOfFade) = .*") > 0);
	}
}

TEST_SUITE("ASky")
{
	TEST_CASE("good hardware blends two pictures")
	{
		WeatherPark park;
		const auto getName = [](int index)
		{
			const auto* texture = static_cast<const jpog::test::FakeTexture*>(g_oLook.skyTextures[index]);
			return texture == nullptr ? std::string() : std::string(texture->m_aData.begin(), texture->m_aData.end());
		};
		CHECK(getName(0) == "Data/skynorm_16.dds");
		CHECK(getName(1).empty());
		park.weather->SetWeather(Weather::WEATHER_HEAT);
		CHECK(getName(0) == "Data/skynorm_16.dds");
		CHECK(getName(4) == "Data/skyheat_16.dds");
		park.Update(2.5f);
		park.weather->RenderSky();
		CHECK(g_oLook.firstSky == Weather::WEATHER_HEAT);
		CHECK(g_oLook.secondSky == Weather::WEATHER_NORMAL);
		CHECK(g_oLook.skyShare > 0.4f);
		CHECK(g_oLook.skyShare < 0.6f);
		park.Update(3.0f);
		CHECK(g_oLook.secondSky == Weather::WEATHER_HEAT);
		CHECK(g_oLook.skyShare == 0.0f);

		// The pictures that aren't needed any more go.
		park.weather->SetWeather(Weather::WEATHER_TORNADO);
		CHECK(getName(0).empty());
		CHECK(getName(3) == "Data/skytorn_16.dds");
	}

	TEST_CASE("the rest has four colours")
	{
		WeatherPark park;
		g_oLook.hasSkyTextures = false;
		ASky sky;
		const TVector3 black(0.0f, 0.0f, 0.0f);
		const TVector3 white(1.0f, 1.0f, 1.0f);
		const TVector3 red(1.0f, 0.0f, 0.0f);
		sky.FadeToNewColour(0.0f, black, white, red, black, Weather::WEATHER_NORMAL);
		CHECK(g_oLook.skyColours[1].x == 1.0f); // front top
		CHECK(g_oLook.skyColours[3].x == 1.0f); // back bottom
		CHECK(g_oLook.skyColours[3].y == 0.0f);
		CHECK(sky.GetBackBotColour().x == 1.0f);
		CHECK(sky.GetBackTopColour().x == 0.0f);

		sky.FadeToNewColour(4.0f, white, white, black, black, Weather::WEATHER_HEAT);
		sky.Update(1.0f);
		sky.Render();
		CHECK(g_oLook.skyColours[0].x == Approx(0.25f));
		CHECK(g_oLook.skyColours[3].x == Approx(0.75f));
		CHECK(sky.GetFrontBotColour().x == 0.0f);
		sky.Update(3.0f);
		CHECK(sky.GetFrontBotColour().x == 1.0f);
		CHECK(sky.GetFrontTopColour().x == 1.0f);
		CHECK(sky.GetClouds() == nullptr);
	}
}

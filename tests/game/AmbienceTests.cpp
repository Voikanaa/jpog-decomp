// The environment manager and the ambient sounds. A program of its own, as jpog_tests has doubles of them
// (TestAmbience.cpp).
#include "game/AAmbientSoundManager.h"
#include "game/AButterflyParticles.h"
#include "game/AEnvironmentManager.h"
#include "game/AFishParticles.h"
#include "game/AFlyingModelParticles.h"
#include "game/ALandModelParticles.h"
#include "game/ARoadPoint.h"
#include "game/ASwarmParticles.h"
#include "game/ParticlePark.h"
#include "game/TestParkManagers.h"
#include "game/TestRoads.h"
#include "game/TestSoundManager.h"
#include "toshi/lineshader/TLineShader.h"

#include <doctest/doctest.h>
#include <filesystem>
#include <memory>
#include <string>
#include <typeinfo>
#include <vector>

using doctest::Approx;
using jpog::test::FakeSysMesh;
using jpog::test::g_aChannels;
using Toshi::TVector3;
using Sounds = AAmbientSoundManager;

#if JPOG_TEST_TERRAIN

namespace
{

const unsigned int TREE = ASimJPTerrain::s_uiPaleoTree;
const unsigned int WATER = ASimJPTerrain::s_uiWater;

// The renderer finds these by name, so the linker would drop them.
struct RendererClasses
{
	RendererClasses() { REQUIRE(Toshi::TClass::Find("TLineShaderHAL", nullptr) == &Toshi::TLineShaderHAL::m_sClass); }
};

// 128x128 metres, which are 2x2 blocks.
struct AmbiencePark : RendererClasses, jpog::test::ParticlePark
{
	AmbiencePark()
	{
		// As in the game, which creates it when the detail is set already: one effect of each kind. Creating it with
		// another detail gives no fish.
		AParticleSystem::SetDetail(AParticleSystem::PARTICLEDETAIL_LOW);
		system = static_cast<AParticleSystem*>(GetScheduler().CreateTask(AParticleSystem::m_sClass, nullptr));
		REQUIRE(system->Create());
		REQUIRE(system->CreateModels());
		jpog::test::g_oRandom.SetSeed(1);
		jpog::test::g_eWeather = AWeatherManager::WEATHER_NORMAL;
		jpog::test::g_fWind = 0.0f;
		g_aChannels.clear();
	}
	~AmbiencePark()
	{
		jpog::test::ParkManagerAccess::SetTerrain(&terrain->Get()); // TestRoads removes it
		jpog::test::g_eWeather = AWeatherManager::WEATHER_NORMAL;
		jpog::test::g_fWind = 0.0f;
		g_aChannels.clear();
	}

	// The one effect of a kind, whether it plays or not.
	template <class T> const T& Find()
	{
		const T* found = nullptr;
		for (const auto& particles : jpog::test::ParticleSystemAccess::GetAll(*system))
		{
			const AParticles& effect = *particles;
			if (typeid(effect) == typeid(T))
				found = static_cast<const T*>(&effect);
		}
		REQUIRE(found != nullptr);
		return *found;
	}
	int CountFreeModels(AParticleSystem::MESH mesh)
	{
		return jpog::test::ParticleSystemAccess::CountFreeModels(*system, mesh);
	}
	static std::vector<AParticleSystem::Vertex> GetCorners() // of what was drawn
	{
		std::vector<AParticleSystem::Vertex> corners;
		for (const FakeSysMesh* mesh : FakeSysMesh::s_apRendered)
		{
			const auto* vertices = reinterpret_cast<const AParticleSystem::Vertex*>(mesh->m_aVertices.data());
			corners.insert(corners.end(), vertices, vertices + mesh->m_uiNumVertices);
		}
		return corners;
	}

	// Cells of 8x8 metres, from a corner in metres.
	void Fill(unsigned int left, unsigned int top, unsigned int cellsX, unsigned int cellsZ, unsigned int content)
	{
		for (unsigned int z = 0; z < cellsZ; ++z)
			for (unsigned int x = 0; x < cellsX; ++x)
				terrain->Get().SetUIFlags(left + x * 8, top + z * 8, content);
	}
};

// Most in the first place of the grid is ocean, in the second trees, in the third barren and in the fourth high.
struct SoundPark : AmbiencePark
{
	SoundPark()
	{
		const std::string ocean = "Ocean { NumSounds = 1; Sound[0] { Name = SFX_ONCE; Chance = 100; } }\n";
		const std::string trees = "LandTree { NumSounds = 2; Sound[0] { Name = SFX_NONE; Chance = 100; } "
		                          "Sound[1] { Name = SFX_LOOP; Chance = 0; } }\n";
		const std::string file = "AmbientSounds { GridWidth = 2; GridHeight = 2; LandTreeMinPercentTree = 0.3;\n"
		                         "Normal { " +
		                         ocean + trees + "}\nLightRain { " + ocean + trees + "}\nHeavyRain { }\n}\n";
		folder.Write("Data/AmbSound.ini", jpog::test::ToBytes(file));
		Fill(0, 0, 8, 8, WATER);
		Fill(64, 0, 8, 8, TREE);
		REQUIRE(sounds.Create());
	}
	int Count(int sound) const
	{
		int count = 0;
		for (const auto& [channel, playing] : g_aChannels)
			count += playing.sound == sound ? 1 : 0;
		return count;
	}
	const jpog::test::TestSound& Find(int sound) const
	{
		for (const auto& [channel, playing] : g_aChannels)
			if (playing.sound == sound)
				return playing;
		FAIL("doesn't play");
		return g_aChannels.begin()->second;
	}

	Sounds sounds;
};

} // namespace

TEST_CASE("AEnvironmentManager: the score of the landscape")
{
	AmbiencePark park;
	park.Fill(0, 0, 8, 4, TREE);
	park.Fill(64, 0, 8, 8, WATER);
	AEnvironmentManager environment;
	REQUIRE(environment.Create());
	CHECK(environment.GetTerrainScore(0, 0) == 0.5f);
	CHECK(environment.GetTerrainScore(63, 63) == 0.5f); // the same block
	CHECK(environment.GetTerrainScore(64, 0) == Approx(0.9f).epsilon(0.001));
	CHECK(environment.GetTerrainScore(0, 64) == 0.0f);

	environment.AddToTerrainScore(0, 64, 2.0f);
	CHECK(environment.GetTerrainScore(0, 64) == 200.0f / 16384.0f);
	environment.AddToTerrainScore(0, 64, 64, 128, 1.0f); // only one block
	CHECK(environment.GetTerrainScore(0, 64) == 300.0f / 16384.0f);
	CHECK(environment.GetTerrainScore(64, 64) == 0.0f);
	environment.AddToTerrainScore(70, 70, 80, 80, -1.0f); // smaller than a block
	CHECK(environment.GetTerrainScore(64, 64) == -100.0f / 16384.0f);
	environment.AddToTerrainScore(64, 64, 500, 500, -1.0f); // over the edge
	CHECK(environment.GetTerrainScore(64, 64) == -200.0f / 16384.0f);
	environment.RecomputeTerrainScore(0, 0, 128, 128);
	CHECK(environment.GetTerrainScore(0, 64) == 0.0f);
	CHECK(environment.GetTerrainScore(64, 64) == 0.0f);
	CHECK(environment.Destroy());
}

TEST_CASE("AEnvironmentManager: buildings and excrement")
{
	AmbiencePark park;
	AEnvironmentManager environment;
	REQUIRE(environment.Create());
	// Its 32x16 metres are half in the first block and half in the second.
	AnimatedBuilding& building = park.CreateBuilding("Flags { UnitFlags = 8232; }\nUnitSpecific { TerScore = 2.0; }\n",
	                                                 TVector3(0.0f, 0.0f, 1.0f), TVector3(64.0f, 0.0f, 32.0f));
	const float width = building.GetHalfFootPrint().x / 8.0f;
	const float depth = building.GetHalfFootPrint().y / 4.0f;
	environment.RecomputeTerrainScore(0, 0);
	environment.RecomputeTerrainScore(64, 0);
	CHECK(environment.GetTerrainScore(0, 0) == width * depth * 2.0f / 64.0f);
	CHECK(environment.GetTerrainScore(64, 0) == width * depth * 2.0f / 64.0f);

	// Anything can be excrement. It only counts where it is.
	environment.AddExcretement(&building);
	environment.RecomputeTerrainScore(0, 0, 128, 64);
	CHECK(environment.GetTerrainScore(0, 0) == width * depth * 2.0f / 64.0f);
	CHECK(environment.GetTerrainScore(64, 0) == (width * depth * 2.0f + 10.0f) / 64.0f);
	environment.RemoveExcretement(nullptr);
	environment.RemoveExcretement(&building);
	environment.RecomputeTerrainScore(64, 0);
	CHECK(environment.GetTerrainScore(64, 0) == width * depth * 2.0f / 64.0f);

	environment.AddExcretement(&building);
	park.manager->DestroyAllUnits();
	environment.RecomputeTerrainScore(64, 0);
	CHECK(environment.GetTerrainScore(64, 0) == 0.0f);
}

TEST_CASE("AEnvironmentManager: butterflies and fish")
{
	AmbiencePark park;
	park.Fill(0, 0, 8, 8, TREE);
	park.Fill(64, 0, 8, 8, WATER);
	park.terrain->SetCliff(64, -5.0f);
	const auto& butterflies = park.Find<AButterflyParticles>();
	const auto& fish = park.Find<AFishParticles>();
	AEnvironmentManager environment;
	Toshi::TTerrainSection tree;
	tree.SetPos(1, 1);
	Toshi::TTerrainSection* trees = nullptr;
	tree.InsertInList(&trees);
	environment.Render(trees); // not created yet
	REQUIRE(environment.Create());
	environment.Render(nullptr);
	CHECK(butterflies.GetNumParticles() == 0);
	environment.Render(trees);
	CHECK(butterflies.GetNumParticles() == 30);
	CHECK(butterflies.GetPosition() == TVector3(32.0f, -1.0f, 32.0f));

	Toshi::TTerrainSection water;
	water.SetPos(4, 0);
	Toshi::TTerrainSection* waters = nullptr;
	water.InsertInList(&waters);
	environment.Render(waters);
	CHECK(fish.GetNumParticles() == 8); // of 10: 0.6 / 0.7
	CHECK(fish.GetPosition().x == 96.0f);
	CHECK(fish.GetPosition().z == 32.0f);

	// A heatwave chases them away.
	environment.SetGlobalButterflyMag(0.0f, 2.0f);
	environment.Update(1.0f);
	CHECK(butterflies.GetNumParticles() == 15);
	environment.Update(1.0f);
	CHECK(butterflies.GetNumParticles() == 0);

	// They stop when the camera looks elsewhere.
	environment.SetGlobalButterflyMag(1.0f, 0.0f);
	environment.Update(0.1f);
	CHECK(butterflies.GetNumParticles() == 30);
	park.planes[0].Set(1.0f, 0.0f, 0.0f, 80.0f); // only from there
	park.system->Render(park.planes, 1);
	environment.Render(waters);
	CHECK(butterflies.GetNumParticles() == 0);
	CHECK(fish.GetNumParticles() == 8);
}

TEST_CASE("AEnvironmentManager: birds fly up in good weather")
{
	AmbiencePark park;
	const auto& birds = park.Find<AFlyingModelParticles>();
	AEnvironmentManager environment;
	REQUIRE(environment.Create());
	environment.Update(29.0f); // at least 30 seconds
	CHECK(birds.GetNumParticles() == 0);
	jpog::test::g_eWeather = AWeatherManager::WEATHER_TORNADO;
	environment.Update(32.0f);
	CHECK(birds.GetNumParticles() == 0);
	jpog::test::g_eWeather = AWeatherManager::WEATHER_HEAT;
	environment.Update(0.1f);
	CHECK(birds.GetNumParticles() >= 9);
	CHECK(birds.GetNumParticles() <= 15);
	TVector3 distance = birds.GetPosition();
	distance.Subtract(park.cameras->GetActiveCamera()->GetFocalPoint());
	CHECK(distance.Magnitude() == Approx(50.0f).epsilon(0.01));
}

TEST_CASE("ASwarmParticles: insects stay around their place")
{
	AmbiencePark park;
	ASwarmParticles* swarm = park.system->CreateSwarmParticles(TVector3(50.0f, -3.0f, 60.0f), 1.0f);
	REQUIRE(swarm != nullptr);
	CHECK(park.system->CreateSwarmParticles(TVector3(0.0f, 0.0f, 0.0f), 1.0f) == nullptr); // there is only one
	CHECK(swarm->GetNumParticles() == 15);
	park.Render(); // it only moves while it can be seen
	for (int i = 0; i < 300; ++i)
		CHECK(swarm->Update(0.1f));
	park.Render();
	REQUIRE(FakeSysMesh::s_apRendered.size() == 1);
	const auto corners = park.GetCorners();
	REQUIRE(swarm->GetNumVisibleParticles() > 5); // fewer the farther away they are
	REQUIRE(corners.size() == static_cast<std::size_t>(swarm->GetNumVisibleParticles()) * 4);
	for (const auto& corner : corners)
	{
		CHECK(corner.uiColour == 0xFF000000u);
		CHECK(std::abs(static_cast<double>(corner.vPosition.x) - 50.0) < 60.0);
		CHECK(corner.vPosition.y < -4.0f);
		CHECK(corner.vPosition.y > -14.0f);
	}
}

TEST_CASE("AButterflyParticles: four triangles each")
{
	AmbiencePark park;
	AButterflyParticles* butterflies = park.system->CreateButterflyParticles(TVector3(50.0f, -3.0f, 60.0f));
	REQUIRE(butterflies != nullptr);
	CHECK(butterflies->GetNumParticles() == 15);
	park.Render();
	CHECK(butterflies->Update(0.1f));
	park.Render();
	const auto corners = park.GetCorners();
	REQUIRE(butterflies->GetNumVisibleParticles() > 5);
	REQUIRE(corners.size() == static_cast<std::size_t>(butterflies->GetNumVisibleParticles()) * 6);
	CHECK(FakeSysMesh::s_apRendered[0]->m_uiNumIndices == corners.size() / 6 * 8);
	for (std::size_t i = 0; i < corners.size(); i += 6)
	{
		// The wings are as long and as wide on both sides.
		const auto get = [&](std::size_t corner) { return corners[i + corner].vPosition; };
		CHECK(TVector3::DistanceSq(get(0), get(1)) == Approx(0.09f).epsilon(0.001));
		CHECK(TVector3::DistanceSq(get(2), get(3)) == Approx(0.09f).epsilon(0.001));
		CHECK(TVector3::DistanceSq(get(0), get(2)) == Approx(TVector3::DistanceSq(get(2), get(4))).epsilon(0.01));
		CHECK(get(0).y == Approx(get(5).y));
		CHECK(corners[i].uiColour == 0xFFFFFFFFu);
	}
	CHECK(corners[0].fU == 0.05f);
	CHECK(corners[6].fV == 1.0f);
}

TEST_CASE("AFlyingModelParticles: birds fly away")
{
	AmbiencePark park;
	AFlyingModelParticles* birds = park.system->CreateBirds(TVector3(50.0f, -10.0f, 60.0f), TVector3::VEC_POSX, 0.5f,
	                                                        AParticleSystem::MESH_BIRD, true);
	REQUIRE(birds != nullptr);
	CHECK(birds->GetNumParticles() == 7);
	CHECK(park.CountFreeModels(AParticleSystem::MESH_BIRD) == 8);
	birds->SetNumVisibleParticles(5);
	CHECK(birds->Update(0.1f));
	CHECK(park.CountFreeModels(AParticleSystem::MESH_BIRD) == 3);
	const TVector3 start = birds->GetPosition();
	CHECK(birds->Update(1.0f));
	CHECK(birds->GetPosition().x > start.x + 1.0f);
	CHECK(birds->GetPosition().y == start.y);

	birds->SetNumVisibleParticles(3); // a flock keeps its models
	CHECK(park.CountFreeModels(AParticleSystem::MESH_BIRD) == 3);
	park.planes[0].Set(-1.0f, 0.0f, 0.0f, 1000.0f); // nothing can be seen
	park.system->Render(park.planes, 1);
	CHECK_FALSE(birds->Update(5.0f));
	CHECK(park.CountFreeModels(AParticleSystem::MESH_BIRD) == 8);
}

TEST_CASE("AFishParticles: fish stay in the water")
{
	AmbiencePark park;
	park.terrain->SetCliff(0, -5.0f);
	AFishParticles* fish = park.system->CreateFish(TVector3(64.0f, 5.0f, 64.0f), 1.0f, AParticleSystem::MESH_FISH);
	REQUIRE(fish != nullptr);
	CHECK(fish->GetNumParticles() == 10);
	fish->SetNumVisibleParticles(10);
	CHECK(fish->Update(0.0f));
	CHECK(park.CountFreeModels(AParticleSystem::MESH_FISH) == 0); // there are 0 at this detail
	CHECK(fish->GetNumVisibleParticles() == 0);
}

TEST_CASE("ALandModelParticles: rats cross a road")
{
	AmbiencePark park;
	jpog::test::TestRoads roads(park.park, park.folder);
	roads.Build(12.0f, 28.0f, 52.0f, 28.0f);
	roads.terrain.SetCliff(0, 2.0f);
	ARoadPoint* road = roads.At(28, 28);
	REQUIRE(road != nullptr);
	ALandModelParticles* rats = park.system->CreateRatParticles(road, 4);
	REQUIRE(rats != nullptr);
	CHECK(rats->GetPosition() == TVector3(28.0f, 0.0f, 28.0f));
	CHECK(rats->IsVisible());
	CHECK(rats->Update(0.5f));
	bool isOnRoad = true;
	for (int i = 0; i < 100 && isOnRoad; ++i)
		isOnRoad = rats->Update(0.1f);
	CHECK_FALSE(isOnRoad); // they have left it

	park.system->StopParticles(rats);
	CHECK(rats->GetNumParticles() == 0);
	rats = park.system->CreateRatParticles(road, 4);
	roads.terrain.Get().SetUIFlags(24, 24, 0);
	CHECK_FALSE(rats->Update(0.1f)); // the road is gone
	CHECK(rats->Update(0.1f));       // and they run on
}

TEST_CASE("AAmbientSoundManager: without its file")
{
	AmbiencePark park;
	Sounds sounds;
	CHECK_FALSE(sounds.Create());
	park.folder.Write("Data/AmbSound.ini", jpog::test::ToBytes("Other { }\n"));
	CHECK_FALSE(sounds.Create());
}

TEST_CASE("AAmbientSoundManager: the weather changes")
{
	constexpr int WIND = 0x2F4;
	constexpr int RAIN = 0x2E2;
	constexpr int RAIN_WIND = 0x2E1;
	SoundPark park;
	Sounds& sounds = park.sounds;
	sounds.Update(1.0f);
	CHECK(g_aChannels.empty());

	sounds.SetNewWeather(Sounds::SOUNDWEATHER_NORMAL, 4.0f);
	sounds.Update(1.0f);
	CHECK(g_aChannels.empty()); // still the time of the weather before
	sounds.Update(1.0f);
	CHECK(g_aChannels.size() == 4);
	CHECK(park.Find(1).position == TVector3(32.0f, 0.0f, 32.0f)); // the ocean
	CHECK(park.Find(1).volume == 1.0f);
	CHECK_FALSE(park.Find(1).isPaused);
	CHECK(park.Find(2).position == TVector3(96.0f, 0.0f, 32.0f)); // instead of the one that doesn't exist
	CHECK(park.Find(2).volume == 0.0f);
	sounds.Update(0.5f);
	CHECK(park.Find(2).volume == 0.25f);
	CHECK(park.Find(WIND).volume == 0.25f);
	sounds.Update(1.5f);
	CHECK(park.Find(2).volume == 1.0f);

	// The ocean goes on.
	const int ocean = g_aChannels.begin()->first;
	REQUIRE(g_aChannels.at(ocean).sound == 1);
	jpog::test::g_fWind = 1.0f;
	sounds.SetNewWeather(Sounds::SOUNDWEATHER_LIGHT_RAIN, 4.0f);
	sounds.SetNewWeather(Sounds::SOUNDWEATHER_LIGHT_RAIN, 9.0f); // no change
	sounds.Update(1.0f);
	CHECK(park.Find(WIND).volume == 0.5f);
	CHECK(park.Find(2).volume == 0.5f);
	CHECK(g_aChannels.at(ocean).volume == 1.0f);
	sounds.Update(1.0f);
	CHECK(park.Count(WIND) == 0);
	CHECK(park.Count(1) == 1);
	CHECK(park.Count(2) == 1);
	CHECK(g_aChannels.count(ocean) == 1);
	sounds.Update(2.0f);
	sounds.Update(0.0f);
	CHECK(park.Find(RAIN).volume == Approx(0.9f));
	CHECK(park.Find(RAIN_WIND).volume == Approx(1.0f));
	CHECK(park.Find(RAIN_WIND).pitch == Approx(1.0f));

	sounds.PauseAll();
	jpog::test::g_fWind = 0.0f;
	sounds.Update(1.0f);
	CHECK(park.Find(RAIN).isPaused);
	CHECK(park.Find(1).isPaused);
	CHECK(park.Find(RAIN).volume == Approx(0.9f));
	sounds.UnPauseAll();
	sounds.Update(1.0f);
	CHECK_FALSE(park.Find(RAIN).isPaused);
	CHECK(park.Find(RAIN).volume == Approx(0.2f));

	sounds.SetNewWeather(Sounds::SOUNDWEATHER_HEAVY_RAIN, 0.0f);
	sounds.Update(0.1f);
	sounds.Update(0.1f);
	sounds.Update(0.1f);
	CHECK(park.Count(2) == 0);
	CHECK(park.Find(0x2F7).pitch == Approx(0.9f));
	CHECK(park.Find(0x2F7).volume == Approx(0.8f));
	CHECK(park.Find(0x2F6).volume == Approx(0.2f));
	CHECK(sounds.Destroy());
	CHECK(park.Count(1) == 0);
}

TEST_CASE("AAmbientSoundManager: the game's file")
{
	const std::filesystem::path file = std::filesystem::path(JPOG_ORIGINAL_DIR) / "Data/AmbSound.ini";
	if (!std::filesystem::exists(file))
		return;
	AmbiencePark park;
	std::filesystem::copy_file(file, park.folder.Get() / "Data/AmbSound.ini");
	Sounds sounds;
	CHECK(sounds.Create());
	sounds.SetNewWeather(Sounds::SOUNDWEATHER_TORNADO, 1.0f);
	sounds.Update(1.0f);
	sounds.Update(1.0f);
	sounds.Update(1.0f);
	CHECK(sounds.Destroy());
}

#endif

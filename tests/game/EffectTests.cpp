// Effects that need the terrain, the weather or roads. Part of ambience_tests, as jpog_tests has doubles of some.
#include "game/AButterflyParticles.h"
#include "game/ACloudParticles.h"
#include "game/ADebrisParticles.h"
#include "game/AElectricFenceParticles.h"
#include "game/AFireDisasterParticles.h"
#include "game/AFishParticles.h"
#include "game/AFlyingModelParticles.h"
#include "game/ALandModelParticles.h"
#include "game/AMistParticles.h"
#include "game/APuffCloudParticles.h"
#include "game/ARoadPoint.h"
#include "game/ASwarmParticles.h"
#include "game/ATornadoParticles.h"
#include "game/AmbiencePark.h"
#include "game/TestRoads.h"

#include <cmath>
#include <doctest/doctest.h>

#if JPOG_TEST_TERRAIN

using doctest::Approx;
using jpog::test::AmbiencePark;
using jpog::test::FakeSysMesh;
using Toshi::TVector3;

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

TEST_CASE("AFlyingModelParticles: birds circle around a place")
{
	AmbiencePark park;
	AFlyingModelParticles* birds = park.system->CreateBirds(TVector3(50.0f, -10.0f, 60.0f), TVector3::VEC_POSX, 0.5f,
	                                                        AParticleSystem::MESH_BIRD, false);
	REQUIRE(birds != nullptr);
	CHECK(birds->GetFadeFactor() == Approx(1.0f / 12100.0f));
	birds->SetFarDistance(1000.0f);
	CHECK(birds->GetFadeFactor() == Approx(0.000001f));
	birds->SetIsCircling(true);
	park.planes[0].Set(-1.0f, 0.0f, 0.0f, 1000.0f); // nothing can be seen
	park.system->Render(park.planes, 1);
	for (int i = 0; i < 300; ++i)
		CHECK(birds->Update(0.1f)); // and still they don't stop
	CHECK(birds->GetPosition() == TVector3(50.0f, -10.0f, 60.0f));
}

TEST_CASE("AElectricFenceParticles: two pictures for each wire")
{
	AmbiencePark park;
	const TVector3 position(50.0f, -1.0f, 60.0f);
	int size = 0;
	SUBCASE("low")
	{
		size = 0;
	}
	SUBCASE("medium")
	{
		size = 1;
	}
	SUBCASE("high")
	{
		size = 2;
	}
	const bool isAlongZ = size % 2 == 1;
	constexpr std::size_t WIRES[] = {3, 6, 7};
	AElectricFenceParticles* fence = park.system->CreateElectricFenceParticles(
	    position, static_cast<AParticleSystem::ELECTRICFENCE>(size), isAlongZ);
	REQUIRE(fence != nullptr);
	CHECK(fence->GetNumParticles() == static_cast<int>(WIRES[size]));
	CHECK(fence->GetMinNumParticles() == WIRES[size] / 2);
	CHECK(fence->Update(0.0f));
	park.Render();
	const auto corners = park.GetCorners();
	REQUIRE(corners.size() == static_cast<std::size_t>(fence->GetNumVisibleParticles()) * 8);
	for (const auto& corner : corners)
	{
		const float along = isAlongZ ? corner.vPosition.z - 60.0f : corner.vPosition.x - 50.0f;
		CHECK(std::abs(static_cast<double>(along)) == Approx(5.0));
		CHECK(corner.vPosition.y < -2.5f); // above the ground
		CHECK(corner.uiColour == 0x3FFFFFFFu);
	}
	// The pictures cross in the wire.
	CHECK(TVector3::DistanceSq(corners[0].vPosition, corners[1].vPosition) == Approx(0.64f));
	CHECK(TVector3::DistanceSq(corners[0].vPosition, corners[4].vPosition) == Approx(0.32f));
	park.system->StopParticles(fence);
	CHECK(fence->GetNumParticles() == 0);
}

TEST_CASE("AMistParticles: comes up and drifts away")
{
	AmbiencePark park;
	jpog::test::g_fWind = 1.0f; // along z
	AMistParticles* mist = park.system->CreateMistParticles(TVector3(50.0f, -2.0f, 60.0f), 1.0f, 0.5f, 0.0f);
	REQUIRE(mist != nullptr);
	CHECK(mist->GetNumParticles() == 20);
	CHECK(mist->Update(1.0f));
	park.Render();
	auto corners = park.GetCorners();
	REQUIRE(corners.size() >= 8);
	CHECK(corners[0].uiColour == 0); // none has started
	CHECK(mist->Update(1.0f));
	park.Render();
	corners = park.GetCorners();
	CHECK((corners[0].uiColour >> 24) > 0u);
	CHECK(((corners[0].uiColour >> 16) & 0xFF) == 190u);
	CHECK(((corners[0].uiColour >> 8) & 0xFF) == 95u);
	CHECK((corners[0].uiColour & 0xFF) == 0u);
	CHECK(corners[0].vPosition.z > 60.0f - 1.3f);
	CHECK(corners[4].uiColour == 0); // the next starts later
	int seconds = 2;
	while (mist->Update(1.0f) && seconds < 1000)
		++seconds;
	CHECK(seconds > 140); // 120 for each, and the last starts later
	CHECK(seconds < 170);
}

TEST_CASE("ACloudParticles: a ring that turns")
{
	AmbiencePark park;
	ACloudParticles* clouds = park.system->CreateClouds(TVector3(50.0f, 0.0f, 60.0f), 300.0f, 100.0f);
	REQUIRE(clouds != nullptr);
	CHECK(clouds->IsBeforeScene());
	CHECK(clouds->GetNumParticles() == 100);
	CHECK(clouds->Update(0.1f));
	park.Render();
	FakeSysMesh::s_apRendered.clear();
	park.system->PreSceneRender(park.planes, 0);
	CHECK(!park.GetCorners().empty());
	CHECK(clouds->GetPosition() == park.cameras->GetActiveCamera()->GetFocalPoint());

	clouds->Change(40, Toshi::TVector4(0.5f, 0.5f, 0.5f, 1.0f), 1.0f, 2.0f, 2.0f);
	CHECK(clouds->Update(1.0f));
	CHECK(clouds->GetNumParticles() == 100); // they disappear slowly
	CHECK(clouds->Update(1.5f));
	CHECK(clouds->GetNumParticles() == 40);
	clouds->Change(60, Toshi::TVector4(1.0f, 1.0f, 1.0f, 1.0f), 1.0f, 2.0f, 1.0f);
	CHECK(clouds->GetNumParticles() == 60);
	CHECK(clouds->Update(0.5f));
	park.system->StopParticles(clouds);
	CHECK(clouds->GetNumParticles() == 0);
}

TEST_CASE("APuffCloudParticles: drift over a place")
{
	AmbiencePark park;
	const TVector3 centre(64.0f, -60.0f, 64.0f);
	APuffCloudParticles* clouds = park.system->CreatePuffCloudParticles(centre, 1.0f, false);
	REQUIRE(clouds != nullptr);
	CHECK(clouds->GetNumParticles() == 150);
	for (int i = 0; i < 1000; ++i)
		CHECK(clouds->Update(0.1f));
	park.Render();
	const auto corners = park.GetCorners();
	REQUIRE(corners.size() >= 4);
	for (std::size_t i = 0; i < corners.size(); i += 4)
	{
		// They come back when they are too far away.
		TVector3 middle = corners[i].vPosition;
		middle.Add(corners[i + 3].vPosition);
		middle.Multiply(0.5f);
		CHECK(TVector3::DistanceSq(middle, centre) < 130.0f * 130.0f);
		CHECK((corners[i].uiColour >> 24) <= 102u); // 0.4
	}
}

TEST_CASE("APuffCloudParticles: around a camera that is high")
{
	AmbiencePark park;
	APuffCloudParticles* clouds = park.system->CreatePuffCloudParticles(TVector3(0.0f, -60.0f, 0.0f), 1.0f, true);
	REQUIRE(clouds != nullptr);
	CHECK(clouds->GetNumParticles() == 80);
	CHECK(clouds->Update(0.1f));
	const TVector3 camera = park.cameras->GetActiveCamera()->GetPosition();
	FakeSysMesh::s_apRendered.clear();
	clouds->SetNumVisibleParticles(80);
	clouds->Render();
	const bool isHigh = camera.y < -40.0f;
	CHECK(clouds->GetPosition().x == (isHigh ? camera.x : 0.0f));
	CHECK(FakeSysMesh::s_apRendered.empty() == !isHigh);
}

TEST_CASE("AFireDisasterParticles: a ring that spreads")
{
	AmbiencePark park;
	park.terrain->SetCliff(0, 5.0f);
	AFireDisasterParticles* fire = park.system->CreateFireDisaster(TVector3(64.0f, -8.0f, 64.0f));
	REQUIRE(fire != nullptr);
	CHECK(fire->Update(1.0f));
	CHECK(fire->GetNumParticles() == 1500);
	park.Render(); // finds the fires that can be seen
	CHECK(fire->Update(1.0f));
	park.Render();
	const auto corners = park.GetCorners();
	REQUIRE(corners.size() >= 4);
	for (const auto& corner : corners)
	{
		const double x = static_cast<double>(corner.vPosition.x) - 64.0;
		const double z = static_cast<double>(corner.vPosition.z) - 64.0;
		CHECK(x * x + z * z < 20.0 * 20.0);
	}
	CHECK_FALSE(fire->Update(60.0f));
}

TEST_CASE("ADebrisParticles: the pieces of a wall fall and fade")
{
	AmbiencePark park;
	const auto mesh04 = static_cast<AParticleSystem::MESH>(5);
	const auto mesh05 = static_cast<AParticleSystem::MESH>(6);
	REQUIRE(park.system->GetMeshName(mesh04) == "object04");
	const int free04 = park.CountFreeModels(mesh04);
	const int free05 = park.CountFreeModels(mesh05);
	const TVector3 position(60.0f, -5.0f, 60.0f);
	ADebrisParticles* debris = park.system->CreateDebris(position, TVector3(0.5f, 0.0f, 0.5f), TVector3::VEC_POSZ,
	                                                     static_cast<AParticleSystem::DEBRIS>(1), position, 20.0f);
	REQUIRE(debris != nullptr);
	CHECK(debris->GetNumParticles() == 2); // the bones with the names of pieces
	park.Render();
	CHECK(park.CountFreeModels(mesh04) == free04 - 1);
	CHECK(park.CountFreeModels(mesh05) == free05 - 1);
	int seconds = 0;
	while (debris->Update(0.05f) && seconds < 1000)
		++seconds;
	CHECK(seconds >= 199); // ten seconds
	CHECK(seconds <= 201);
	CHECK(debris->GetPosition() == position);
}

TEST_CASE("ADebrisParticles: a blast that doesn't reach the wall")
{
	AmbiencePark park;
	// Without a speed the pieces hang in the air, and make no dust.
	ADebrisParticles* debris =
	    park.system->CreateDebris(TVector3(60.0f, -5.0f, 60.0f), TVector3::VEC_POSX, TVector3::VEC_POSZ,
	                              static_cast<AParticleSystem::DEBRIS>(0), TVector3(0.0f, 0.0f, 0.0f), 2.0f);
	REQUIRE(debris != nullptr);
	for (int i = 0; i < 90; ++i)
		CHECK(debris->Update(0.1f));
	CHECK_FALSE(debris->Update(1.5f));
}

namespace
{

class FarRenderContext : public jpog::test::FakeRenderContext
{
public:
	explicit FarRenderContext(Toshi::TRenderInterface& renderer, float distance) : FakeRenderContext(renderer)
	{
		m_aViewPlanes[5].Set(0.0f, 0.0f, 1.0f, distance);
	}
};

} // namespace

TEST_CASE("ATornadoParticles: follows its unit, turns and fades")
{
	AmbiencePark park;
	AnimatedBuilding& unit =
	    park.CreateBuilding("Flags { UnitFlags = 8232; }\n", TVector3(0.0f, 0.0f, 1.0f), TVector3(64.0f, 0.0f, 32.0f));
	ATornadoParticles* tornado = park.system->CreateTornadoParticles(&unit);
	REQUIRE(tornado != nullptr);
	CHECK(tornado->GetOwner() == &unit);
	CHECK(tornado->GetNumParticles() == 50);
	CHECK(tornado->GetMinNumParticles() == 50);
	CHECK(tornado->GetPosition() == unit.GetSteer().GetPosition());
	REQUIRE(jpog::test::g_aChannels.size() == 1);
	const auto getVolume = [] { return jpog::test::g_aChannels.begin()->second.volume; };
	CHECK(getVolume() == 0.0f);

	tornado->FadeIn(2.0f);
	CHECK(tornado->Update(1.0f));
	CHECK(getVolume() == 0.5f);
	CHECK(tornado->Update(1.5f));
	CHECK(getVolume() == 1.0f);

	FarRenderContext context(park.renderer, 200.0f);
	park.renderer.SetCurrentRenderContext(&context);
	park.Render();
	const auto corners = park.GetCorners();
	REQUIRE(corners.size() == 50 * 4 + 18 * 8);
	const auto getSide = [&](int slice)
	{ return TVector3::DistanceSq(corners[slice * 4].vPosition, corners[slice * 4 + 1].vPosition); };
	CHECK(getSide(0) == Approx(6.0 * 6.0)); // twice the radius, which is 1 to 10, and wider at the ground
	CHECK(getSide(25) == Approx(11.0 * 11.0));
	for (int slice = 0; slice < 50; ++slice)
		CHECK(corners[slice * 4].vPosition.y == Approx(tornado->GetPosition().y - static_cast<float>(slice)));
	for (int wall = 0; wall < 18; ++wall)
	{
		const auto* corner = &corners[200 + wall * 8];
		CHECK(corner[1].vPosition.y == Approx(wall * -30.0 / 18.0));
		CHECK(corner[0].vPosition.y == Approx(wall * -30.0 / 18.0 - 5.0));
		CHECK(corner[7].fU == 1.0f);
		CHECK(corner[7].fV == 1.0f);
		const int slice = wall * 5 / 3;
		CHECK((corner[0].uiColour & 0xFFFFFF) == (corners[slice * 4].uiColour & 0xFFFFFF));
	}

	// Too far away to be seen.
	FarRenderContext nearContext(park.renderer, 10.0f);
	park.renderer.SetCurrentRenderContext(&nearContext);
	park.Render();
	CHECK(park.GetCorners().empty());
	park.renderer.SetCurrentRenderContext(&park.context);

	tornado->FadeOut(1.0f);
	CHECK(tornado->Update(0.5f));
	CHECK(getVolume() == 0.5f);
	CHECK_FALSE(tornado->HasFadedOut());
	CHECK_FALSE(tornado->Update(1.0f));
	CHECK(tornado->HasFadedOut());
	CHECK(jpog::test::g_aChannels.empty());
}

#endif

#include "game/ABlockPath.h"
#include "game/ALensFlareGroupParticles.h"
#include "game/ARoadIntersection.h"
#include "game/ARoadNetwork.h"
#include "game/ARoadPath.h"
#include "game/ARoadPoint.h"
#include "game/ARoadSegment.h"
#include "game/AVisitorTemptation.h"
#include "game/Ground.h"
#include "game/RoadPark.h"
#include "game/SaveFixture.h"
#include "game/TestVisitors.h"
#include "toshi/terrain/TTerrainDecalMesh.h"

#include <doctest/doctest.h>
#include <vector>

using jpog::test::RoadPark;
using Toshi::TVector2;
using Toshi::TVector3;

namespace
{

unsigned int GetExits(RoadPark& park, unsigned int sectionX, unsigned int sectionZ)
{
	return park.GetTerrain().GetSection(sectionX, sectionZ)->GetDecalMesh().GetExitMask();
}

unsigned int GetBlocks(RoadPark& park, unsigned int sectionX, unsigned int sectionZ)
{
	return park.GetTerrain().GetSection(sectionX, sectionZ)->GetDecalMesh().GetBlockMask();
}

} // namespace

TEST_SUITE("ARoadNetwork")
{
	TEST_CASE("a road and a crossing")
	{
		RoadPark park("jpog_roads");
		jpog::test::g_aFloatingTexts.clear();
		park.Build(1.0f, 7.0f, 30.0f, 2.0f);
		CHECK(park.network->GetRoadCount() == 4);
		CHECK(jpog::test::g_aFloatingTexts.size() == 4); // what each one costs
		CHECK(ARoadNetwork::GetUnitTypeForRoad()->GetNumUnits() == 4);
		for (int x = 4; x < 32; x += 8)
			CHECK(park.GetContent(x, 4) == ASimJPTerrain::s_uiRoad);
		REQUIRE(park.At(4, 4));
		CHECK(park.At(4, 4)->GetNumSegments() == 1);
		CHECK(park.At(12, 4)->GetNumSegments() == 2);
		CHECK_FALSE(park.At(12, 4)->IsIntersection());
		CHECK(park.At(12, 4)->IsConnected(park.At(20, 4)));
		CHECK_FALSE(park.At(12, 4)->IsConnected(park.At(28, 4)));
		// The first cell goes on to +X (1), the others to -X (4), too.
		CHECK(GetBlocks(park, 0, 0) == 3);
		CHECK(GetExits(park, 0, 0) == 0x51);
		CHECK(GetExits(park, 1, 0) == 0x45);

		park.Build(12.0f, 12.0f, 12.0f, 12.0f);
		ARoadPoint& crossing = *park.At(12, 4);
		CHECK(crossing.IsIntersection());
		CHECK(crossing.GetNumRoadNeighbours() == 3);
		CHECK(crossing.DoesConnectionExist(ARoadPoint::CONNECTION_POS_Z));
		CHECK_FALSE(crossing.DoesConnectionExist(ARoadPoint::CONNECTION_NEG_Z));
		CHECK(GetExits(park, 0, 0) == 0x8071);

		CHECK(park.network->GetClosestRoadPoint(TVector3(14.0f, 0.0f, 7.0f), 10.0f) == &crossing);
		CHECK(park.network->GetClosestRoadPoint(TVector3(14.0f, 0.0f, 7.0f), 3.0f) == nullptr);
		CHECK(park.network->GetClosestRoadPoint(TVector3(60.0f, 0.0f, 60.0f), 10.0f) == nullptr);
		CHECK(park.network->GetClosestRoadPoint(TVector3(60.0f, 0.0f, 4.0f), 100.0f) == park.At(28, 4));
	}

	TEST_CASE("points without a neighbour go away")
	{
		RoadPark park("jpog_roads");
		park.Build(4.0f, 4.0f, 28.0f, 4.0f);
		park.network->DestroyRoadPoint(TVector2(12.0f, 4.0f));
		CHECK(park.network->GetRoadCount() == 2);
		CHECK_FALSE(park.At(4, 4));
		CHECK(park.At(20, 4)->GetNumSegments() == 1);
		CHECK(park.GetContent(12, 4) == 0);
		CHECK(GetBlocks(park, 0, 0) == 0);
		CHECK(ARoadNetwork::GetUnitTypeForRoad()->GetNumUnits() == 2);
		park.network->SafeDestroyRoads();
		CHECK(park.network->GetRoadCount() == 0);
		CHECK(GetExits(park, 1, 0) == 0);
	}

	TEST_CASE("no more points than allowed")
	{
		RoadPark park("jpog_roads");
		park.Build(4.0f, 4.0f, 60.0f, 4.0f);
		park.Build(4.0f, 20.0f, 60.0f, 20.0f);
		park.Build(4.0f, 36.0f, 60.0f, 36.0f);
		CHECK(park.network->GetRoadCount() == 20);
		CHECK_FALSE(ARoadNetwork::AreUnderRoadLimit());
		park.Build(4.0f, 52.0f, 4.0f, 52.0f);
		CHECK_FALSE(park.At(4, 52));
	}

	TEST_CASE("choosing a way")
	{
		RoadPark park("jpog_roads");
		park.Build(4.0f, 4.0f, 28.0f, 4.0f);
		ARoadPoint& point = *park.At(12, 4);
		ARoadSegment* back = point.GetSegmentForRoadPoint(park.At(4, 4));
		ARoadSegment* on = point.GetSegmentForRoadPoint(park.At(20, 4));
		REQUIRE(back);
		REQUIRE(on);
		CHECK(point.GetOtherSegment(*back) == on);
		CHECK(point.GetRandomSegment(park.At(4, 4)) == on);
		CHECK(point.GetRandomNonFullSegment(back, false) == on);
		for (int i = 0; i < ARoadSegment::MAX_USERS; ++i)
			on->IncrementUserCount();
		CHECK(point.GetRandomNonFullSegment(back, false) == back);
		CHECK(point.GetRandomNonFullSegment(back, true) == nullptr); // all are clean
		park.At(4, 4)->MakeDirty();
		CHECK(point.GetRandomNonFullSegment(nullptr, true) == back);
		// Both ends count them: 2 * n * n / (n + n).
		CHECK(park.network->GetRoadDensityScore() == static_cast<float>(ARoadSegment::MAX_USERS));
		for (int i = 0; i < ARoadSegment::MAX_USERS; ++i)
			on->DecrementUserCount();
	}

	TEST_CASE("things at the road")
	{
		RoadPark park("jpog_roads");
		park.Build(4.0f, 4.0f, 28.0f, 4.0f);
		// Lamps stand at the straight pieces.
		REQUIRE(park.At(12, 4)->GetAddonType());
		CHECK(park.At(12, 4)->GetAddonType()->GetModelName() == jpog::test::Pooled("Lamp"));
		CHECK(park.At(12, 4)->GetAddonType()->GetParticleType() == 9);
		CHECK(park.At(4, 4)->GetAddonIndex() == -1);

		TVector3 position;
		TVector3 direction;
		park.At(12, 4)->DetermineCurrentAddonActualPosition(position, direction);
		CHECK(position == TVector3(15.0f, 0.0f, 1.0f));
		CHECK(direction.x == doctest::Approx(0.0f));
		CHECK(direction.z == doctest::Approx(1.0f));

		const int bin = park.network->GetBinRoadAddonIndex();
		const int bench = park.network->GetBenchRoadAddonIndex();
		REQUIRE(bin == 0);
		REQUIRE(bench == 1);
		park.At(20, 4)->SetAddonPiece(bin, nullptr);
		CHECK(park.network->GetRoadAddonType(bin)->GetUnitFactoryType()->GetNumUnits() == 1);
		CHECK(park.At(20, 4)->GetAddonIndex() == bin);
		// At the end of the road, on the side without one.
		park.At(4, 4)->SetAddonPiece(bench, nullptr);
		park.At(4, 4)->DetermineCurrentAddonActualPosition(position, direction);
		CHECK(position == TVector3(1.0f, 0.0f, 4.0f));
		CHECK(direction.x == doctest::Approx(1.0f));
		CHECK(direction.z == doctest::Approx(0.0f));

		// A crossing has no lamp, but what the player has put there stays.
		park.Build(12.0f, 12.0f, 12.0f, 12.0f);
		park.Build(20.0f, 12.0f, 20.0f, 12.0f);
		CHECK(park.At(12, 4)->GetAddonIndex() == -1);
		CHECK(park.At(20, 4)->GetAddonIndex() == bin);
		park.At(20, 4)->ClearAddonPiece();
		CHECK(park.network->GetRoadAddonType(bin)->GetUnitFactoryType()->GetNumUnits() == 0);
		CHECK_FALSE(park.At(20, 4)->GetAddonObject());

		CHECK(ALensFlareGroupParticles::FindType("WT2CRS90") == 5);
		CHECK(ALensFlareGroupParticles::FindType("bin") == ALensFlareGroupParticles::NUM_TYPES);
	}

	TEST_CASE("only what is seen has a model")
	{
		RoadPark park("jpog_roads");
		park.Build(4.0f, 4.0f, 28.0f, 4.0f);
		const auto render = [&park](unsigned int sectionX)
		{
			Toshi::TTerrainSection* sections = nullptr;
			park.GetTerrain().GetSection(sectionX, 0)->InsertInList(&sections);
			park.network->Render(nullptr, 0, sections);
		};
		render(0);
		CHECK(park.At(12, 4)->GetAddonObject()->IsVisibile());
		CHECK_FALSE(park.At(20, 4)->GetAddonObject()->IsVisibile());
		render(1);
		CHECK_FALSE(park.At(12, 4)->GetAddonObject()->IsVisibile());
		CHECK(park.At(20, 4)->GetAddonObject()->IsVisibile());
	}

	TEST_CASE("dirt")
	{
		RoadPark park("jpog_roads");
		park.Build(4.0f, 4.0f, 28.0f, 4.0f);
		jpog::test::g_oCleaners.Set(0, -4); // the visitors need four more than there are
		park.network->Update(1.0f);
		CHECK(park.At(4, 4)->IsClean()); // nobody walks there
		for (int x = 4; x < 28; x += 8)
		{
			ARoadSegment* segment = park.At(x, 4)->GetSegmentForRoadPoint(park.At(x + 8, 4));
			segment->IncrementUserCount();
			segment->IncrementUserCount();
		}
		park.At(28, 4)->SetAddonPiece(park.network->GetBinRoadAddonIndex(), nullptr);
		park.network->Update(9.0f);
		CHECK(park.At(4, 4)->IsClean());
		park.network->Update(2.0f);
		CHECK(park.At(4, 4)->IsDirty());
		CHECK(park.At(12, 4)->IsDirty());
		CHECK(park.At(20, 4)->IsClean()); // next to the bin
		CHECK(park.At(28, 4)->IsClean());
		CHECK(GetBlocks(park, 0, 0) == 0x33);

		park.At(4, 4)->MakeClean();
		CHECK(park.At(4, 4)->HasJustBeenCleaned());
		CHECK(GetBlocks(park, 0, 0) == 0x23);
		park.network->Update(11.0f);
		CHECK(park.At(4, 4)->IsClean()); // for one round
		CHECK_FALSE(park.At(4, 4)->HasJustBeenCleaned());
		park.network->Update(11.0f);
		CHECK(park.At(4, 4)->IsDirty());
		for (int x = 4; x < 28; x += 8)
			park.At(x, 4)->GetSegmentForRoadPoint(park.At(x + 8, 4))->EjectAllUsers();
	}

	TEST_CASE("roads are saved with the terrain")
	{
		RoadPark park("jpog_roads");
		park.Build(4.0f, 4.0f, 28.0f, 4.0f);
		park.Build(12.0f, 12.0f, 12.0f, 12.0f);
		park.At(4, 4)->MakeDirty();
		park.At(4, 4)->SetAddonPiece(park.network->GetBenchRoadAddonIndex(), nullptr);
		park.At(20, 4)->SetAddonPiece(park.network->GetBinRoadAddonIndex(), nullptr);
		park.At(28, 4)->MakeDirty();

		park.network->PreSerialise();
		std::vector<unsigned int> cells;
		for (unsigned int i = 0; i < 64; ++i)
			cells.push_back(park.GetContent(i % 8 * 8, i / 8 * 8));
		CHECK(std::vector<unsigned int>(cells.begin(), cells.begin() + 5) ==
		      std::vector<unsigned int>{ASimJPTerrain::s_uiDirtyRoadWithBench, ASimJPTerrain::s_uiRoad,
		                                ASimJPTerrain::s_uiRoadWithBin, ASimJPTerrain::s_uiDirtyRoad,
		                                ASimJPTerrain::s_uiWater}); // the ground is as low as the water
		{
			const jpog::test::TemporaryFolder folder("jpog_save_roads");
			jpog::test::SaveText(folder, [&](ASaveData& data) { CHECK(park.network->Serialise(data)); });
			CHECK(park.GetContent(4, 4) == ASimJPTerrain::s_uiRoad);
			park.network->DestroyRoads();
			for (unsigned int i = 0; i < 64; ++i)
				park.GetTerrain().SetUIFlags(i % 8 * 8, i / 8 * 8, cells[i]);
			jpog::test::g_aFloatingTexts.clear();
			jpog::test::LoadText(folder, [&](ASaveData& data) { CHECK(park.network->Deserialise(data)); });
			CHECK(jpog::test::g_aFloatingTexts.empty());
		}
		park.network->PostDeserialise();
		CHECK(park.network->GetRoadCount() == 5);
		CHECK(park.GetContent(28, 4) == ASimJPTerrain::s_uiRoad);
		CHECK(park.At(12, 4)->GetNumSegments() == 3);
		CHECK(park.At(4, 4)->IsDirty());
		CHECK(park.At(4, 4)->GetAddonIndex() == park.network->GetBenchRoadAddonIndex());
		CHECK(park.At(20, 4)->IsClean());
		CHECK(park.At(20, 4)->GetAddonIndex() == park.network->GetBinRoadAddonIndex());
		CHECK(park.At(28, 4)->IsDirty());
	}

	TEST_CASE("the shortest way along the roads")
	{
		RoadPark park("jpog_roads");
		// A square with 3 x 3 cells and a road that leads away from it.
		park.Build(4.0f, 4.0f, 20.0f, 4.0f);
		park.Build(4.0f, 20.0f, 20.0f, 20.0f);
		park.Build(4.0f, 4.0f, 4.0f, 20.0f);
		park.Build(20.0f, 4.0f, 20.0f, 20.0f);
		park.Build(28.0f, 20.0f, 36.0f, 20.0f);
		park.Build(52.0f, 52.0f, 52.0f, 52.0f);
		REQUIRE(park.network->GetRoadCount() == 11);

		ARoadPath path;
		REQUIRE(path.Initialise(*park.At(12, 4), *park.At(36, 20)));
		CHECK(path.GetLastRoadPoint() == park.At(36, 20));
		CHECK(path.DoesContainRoadPoint(park.At(20, 12)));
		CHECK_FALSE(path.DoesContainRoadPoint(park.At(4, 12)));

		ARoadPath loaded;
		const std::string text = jpog::test::CheckSaved(path, loaded);
		CHECK(text.find("PathSize = 6") != std::string::npos);
		std::vector<TVector3> places;
		do
			places.push_back(loaded.GetCurrent(TVector3::VEC_ZERO));
		while (!loaded.Pop());
		CHECK(places == std::vector<TVector3>{TVector3(12.0f, 0.0f, 4.0f), TVector3(20.0f, 0.0f, 4.0f),
		                                      TVector3(20.0f, 0.0f, 12.0f), TVector3(20.0f, 0.0f, 20.0f),
		                                      TVector3(28.0f, 0.0f, 20.0f), TVector3(36.0f, 0.0f, 20.0f)});
		ARoadPath none;
		CHECK_FALSE(none.Initialise(*park.At(4, 4), *park.At(52, 52)));
		CHECK_FALSE(none.Initialise(*park.At(4, 4), 0));
	}

	TEST_CASE("the way of a new road")
	{
		RoadPark park("jpog_roads");
		const auto getPath = [](ABlockPath& path)
		{
			std::vector<TVector2> places;
			do
				places.push_back(path.GetCurrent());
			while (!path.Pop());
			return places;
		};
		const TVector2 start(1.0f, 1.0f);
		const TVector2 end(28.0f, 4.0f);
		{
			ABlockPath path;
			REQUIRE(path.Initialise(start, end, 1.8f));
			CHECK_FALSE(path.IsLast());
			CHECK(getPath(path) == std::vector<TVector2>{TVector2(28.0f, 4.0f), TVector2(20.0f, 4.0f),
			                                             TVector2(12.0f, 4.0f), TVector2(4.0f, 4.0f)});
			CHECK(path.IsLast());
			CHECK_FALSE(path.Initialise(start, start, 1.8f));
		}
		park.GetTerrain().SetUIFlags(12, 4, ASimJPTerrain::s_uiBuilding);
		{
			ABlockPath path;
			REQUIRE(path.Initialise(start, end, 1.8f));
			const std::vector<TVector2> places = getPath(path);
			CHECK(places.size() == 6);
			CHECK(places[4] == TVector2(4.0f, 12.0f));
			CHECK_FALSE(path.Initialise(start, end, 1.0f)); // too long
			CHECK_FALSE(path.Initialise(TVector2(12.0f, 4.0f), end, 1.8f));
		}
		park.GetTerrain().SetUIFlags(12, 4, 0);
		park.roads->terrain.SetCliff(16, 10.0f);
		ABlockPath path;
		CHECK_FALSE(path.Initialise(start, end, 1.8f));
		CHECK(path.Initialise(start, TVector2(4.0f, 28.0f), 1.8f));
	}

	TEST_CASE("roads lead to buildings")
	{
		RoadPark park("jpog_roads");
		park.Build(4.0f, 4.0f, 4.0f, 60.0f);
		park.Build(4.0f, 28.0f, 12.0f, 28.0f);
		constexpr auto WASTE = AVisitorTemptation::TYPE_WASTE;
		ARoadPoint& crossing = *park.At(4, 28);
		REQUIRE(crossing.GetTemptation());

		AnimatedBuilding& building = park.CreateBuilding(
		    "Building { Capacity = 3; NumExits = 1; Exit[0] { PosX = 4; PosY = 0; }\nNumComponents = 1;\n"
		    "Component[0] { Type = AVisWasteComponent; }\nNumInteriorNetworks = 1;\n"
		    "Network[0] { Name = vis; NumPaths = 1; Path[0] { FromExit = 0; Invisible = 1; } } }\n",
		    TVector3(0.0f, 0.0f, 1.0f), TVector3(40.0f, 0.0f, 24.0f));
		REQUIRE(park.At(20, 28)); // the building has made it
		ARoadPoint& door = *park.At(20, 28);
		CHECK(door.IsConnected(park.At(12, 28)));
		CHECK(door.IsIntersection());
		CHECK(door.GetNumBuildings() == 1);
		CHECK(door.IsLinkedToBuilding(building.GetUID()));
		CHECK(door.DoesConnectionExist(ARoadPoint::CONNECTION_POS_X)); // to the building
		CHECK(building.GetFirstRoadPoint() == &door);

		building.UpdateBuildingTemptations();
		const int value = building.GetTemptation().GetValue(WASTE);
		REQUIRE(value == 255);
		CHECK(crossing.GetTemptation()->GetValue(WASTE) == 0);
		door.SafeDirtyTemptation();
		park.network->Update(2.0f);
		CHECK(door.GetTemptation()->GetValue(WASTE) == value - 1);
		CHECK(crossing.GetTemptation()->GetValue(WASTE) == value - 3); // two segments away
		AVisitorTemptationRef buildings[8];
		AVisitorTemptationRef roads[8];
		int numBuildings = 0;
		int numRoads = 0;
		door.GetDecisionTemptations(buildings, numBuildings, roads, numRoads);
		REQUIRE(numBuildings == 1);
		REQUIRE(numRoads == 1);
		CHECK(buildings[0].GetBuilding() == &building);
		CHECK(roads[0].GetRoadPoint() == &crossing);
		CHECK(roads[0].GetDistance() == 2);

		park.manager->DestroyAllUnits();
		CHECK(door.GetNumBuildings() == 0);
		CHECK_FALSE(door.IsIntersection());
		park.network->Update(2.0f);
		CHECK(crossing.GetTemptation()->GetValue(WASTE) == 0);
		CHECK(door.RemoveSegments()); // nothing is left
		CHECK_FALSE(park.At(20, 28));
	}

	TEST_CASE("the lights of a thing at the road")
	{
		RoadPark park("jpog_roads");
		park.Build(4.0f, 4.0f, 28.0f, 4.0f);
		ARoadPoint& point = *park.At(12, 4);
		point.GetAddonObject()->GetTransformObject()->SetParent(jpog::test::g_apSceneLights[4]);
		point.SetSelectionNone();
		CHECK(point.GetAddonObject()->GetTransformObject()->Parent() == jpog::test::g_apSceneLights[0]);

		// With a picture on the ground.
		for (int i = 0; i < 2; ++i)
		{
			point.SetSelectionInvalid();
			CHECK(point.GetAddonObject()->GetTransformObject()->Parent() ==
			      jpog::test::g_apSceneLights[jpog::LIGHTS_INVALID]);
		}
		point.SetSelectionNone();
		CHECK(point.GetAddonObject()->GetTransformObject()->Parent() == jpog::test::g_apSceneLights[0]);

		point.SetToSafariPoint();
		CHECK(park.GetContent(12, 4) == ASimJPTerrain::s_uiSafariPoint);
	}
}

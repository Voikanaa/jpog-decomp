// What AParkManager does to the terrain. ParkManagerTests.cpp has the park as a task.

#include "game/ARoadPoint.h"
#include "game/OriginalIsland.h"
#include "game/RoadPark.h"
#include "game/SaveFixture.h"

#include <doctest/doctest.h>
#include <filesystem>

#if JPOG_TEST_TERRAIN

using jpog::test::ParkManagerAccess;

TEST_SUITE("AParkManager")
{
	TEST_CASE("the developers' roads fill the rows of the terrain")
	{
		jpog::test::RoadPark park("jpog_debug_roads");
		CHECK(park.park.PlaceRoads());
		// 20 points are allowed. The last cell of each row stays free.
		CHECK(park.GetContent(0, 0) == ASimJPTerrain::s_uiRoad);
		CHECK(park.GetContent(6 * 8, 0) == ASimJPTerrain::s_uiRoad);
		CHECK(park.GetContent(7 * 8, 0) == 0);
		CHECK(park.GetContent(5 * 8, 2 * 8) == ASimJPTerrain::s_uiRoad);
		CHECK(park.GetContent(6 * 8, 2 * 8) == 0);
		CHECK_FALSE(ARoadNetwork::AreUnderRoadLimit());
	}

	TEST_CASE("the terrain of the original's islands is saved as it was")
	{
		namespace fs = std::filesystem;
		if (!fs::exists(jpog::test::ORIGINAL_ISLANDS))
			return;
		for (const char* name : {"DinoOri", "DngrIsld", "JuraClsc"})
		{
			CAPTURE(name);
			ParkManagerAccess park;
			const fs::path save = jpog::test::ORIGINAL_ISLANDS / name;
			const auto island = jpog::test::LoadIsland(save, [](unsigned int) { return true; });
			ParkManagerAccess::SetTerrain(&island->Get());
			const jpog::test::TemporaryFolder folder("jpog_save_terrain");
			jpog::test::SaveText(folder, [&](ASaveData& data) { CHECK(park.SaveTerrain(data)); });
			const auto original = [&](const char* extension)
			{ return jpog::test::ReadFile(fs::path(save).replace_extension(extension)); };
			const auto saved = [&](const char* extension)
			{ return jpog::test::ReadFile((folder.Get() / "test").replace_extension(extension)); };
			CHECK(saved(".s00") == original(".s00"));
			const auto cells = saved(".s01");
			CHECK(cells == original(".s01"));

			// Into an island with nothing on it.
			const auto empty = jpog::test::LoadIsland(save, [](unsigned int) { return false; });
			ParkManagerAccess::SetTerrain(&empty->Get());
			jpog::test::g_aRefreshed.clear();
			jpog::test::LoadText(folder, [&](ASaveData& data) { CHECK(park.LoadTerrain(data)); });
			CHECK(jpog::test::g_aRefreshed.size() == 1);
			jpog::test::SaveText(folder, [&](ASaveData& data) { CHECK(park.SaveTerrain(data)); });
			CHECK(saved(".s01") == cells);
			ParkManagerAccess::SetTerrain(nullptr);
		}
	}
}

#endif

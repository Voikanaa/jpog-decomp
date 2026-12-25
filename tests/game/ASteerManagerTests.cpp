#include "game/ASteerLines.h"
#include "game/ASteerManager.h"
#include "game/TestParkManagers.h"
#include "game/TestTerrain.h"
#include "game/UnitFiles.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/strings/TCString.h"

#include <cstdlib>
#include <doctest/doctest.h>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>

using jpog::test::ParkManagerAccess;
using Toshi::TNodeList;
using Toshi::TVector2;
using Toshi::TVector3;

namespace
{

constexpr unsigned int SMALL = 0; // units with a radius of 4, which is a cell
constexpr unsigned int LARGE = 1; // 6

// An island of 16x16 cells of 4x4 or larger. What stands there has blocks of 2x2 cells.
struct Island
{
	explicit Island(unsigned int sections = 4)
	    : folder("jpog_steer_manager"), files(folder.Get()), terrain(sections),
	      manager(std::make_unique<ASteerManager>())
	{
		ParkManagerAccess::SetTerrain(&terrain.Get());
		REQUIRE(manager->OnCreate());
	}
	~Island()
	{
		manager.reset();
		ParkManagerAccess::SetTerrain(nullptr);
	}

	void Build(unsigned int blockX, unsigned int blockZ, unsigned int content)
	{
		terrain.Get().SetUIFlags(blockX * 8, blockZ * 8, content);
	}
	unsigned char At(int x, int z, unsigned int level = SMALL) { return manager->GetBytePassability(x, z, level); }

	jpog::test::TemporaryFolder folder;
	jpog::test::LocalFiles files;
	ParkManagerAccess park;
	jpog::test::TestTerrain terrain;
	std::unique_ptr<ASteerManager> manager;
};

// The ways have to be given back before the manager is deleted.
struct Way
{
	explicit Way(ASteerManager& steerManager) : manager(steerManager) {}
	~Way() { manager.DiscardPath(&elements); }

	bool Contains(int x, int z) const
	{
		for (const APathElement* element = elements.Begin(); element != elements.End(); element = element->Next())
			if (element->m_sX == x && element->m_sZ == z)
				return true;
		return false;
	}

	ASteerManager& manager;
	TNodeList<APathElement> elements;
};

} // namespace

TEST_SUITE("ASteerManager" * doctest::skip(JPOG_TEST_TERRAIN == 0))
{
	TEST_CASE("lines push a circle")
	{
		const ASteerLine wall = {TVector2(0.0f, 10.0f), TVector2(20.0f, 10.0f), false};
		TVector2 push(0.0f, 0.0f);
		CHECK(jpog::PushFromLines(&wall, 1, 1, TVector2(10.0f, 7.0f), 4.0f, push) == 1);
		CHECK(push.x == 0.0f);
		CHECK(push.y == -1.0f);
		push.Set(0.0f, 0.0f);
		CHECK(jpog::PushFromLines(&wall, 1, 1, TVector2(10.0f, 13.0f), 4.0f, push) == 1);
		CHECK(push.y == 1.0f);
		push.Set(0.0f, 0.0f);
		CHECK(jpog::PushFromLines(&wall, 1, 1, TVector2(10.0f, 14.0f), 4.0f, push) == 0); // touches it
		// 3 past the end, a circle of 5 reaches 4 to the side.
		CHECK(jpog::PushFromLines(&wall, 1, 1, TVector2(23.0f, 8.0f), 5.0f, push) == 1);
		CHECK(push.y == doctest::Approx(-2.0f));
		CHECK(jpog::PushFromLines(&wall, 1, 1, TVector2(26.0f, 10.5f), 5.0f, push) == 0);

		// A point pushes in the direction in which it is further away.
		const ASteerLine points[2] = {{TVector2(0.0f, 0.0f), TVector2(0.0f, 0.0f), true},
		                              {TVector2(0.0f, 0.0f), TVector2(0.0f, 0.0f), true}};
		push.Set(0.0f, 0.0f);
		CHECK(jpog::PushFromLines(points, 2, 1, TVector2(2.0f, 0.0f), 3.0f, push) == 1);
		CHECK(push.x == 1.0f);
		CHECK(push.y == 0.0f);
	}

	TEST_CASE("the map of the island")
	{
		Island island;
		ASteerManager& manager = *island.manager;
		CHECK(manager.GetLandSizeX() == 16);
		CHECK(manager.GetLandSizeZ() == 16);
		CHECK(manager.GetLandScale() == 4.0f);
		CHECK(manager.GetOOLandScale() == 0.25f);

		island.Build(3, 3, ASimJPTerrain::s_uiBuilding); // the cells 6 and 7
		REQUIRE(manager.Initialise());
		CHECK(island.At(0, 8) == 0xFD); // the edge of the island
		CHECK(island.At(8, 15) == 0xFD);
		CHECK(island.At(6, 6) == 0xFF);
		CHECK(island.At(7, 7) == 0xFF);
		CHECK(island.At(10, 10) == 0);
		CHECK_FALSE(manager.IsPassable(6, 7, SMALL));
		CHECK(manager.IsPassable(10, 10, SMALL));
		CHECK_FALSE(manager.IsPassable(-1, 5, SMALL));
		CHECK_FALSE(manager.IsPassable(5, 16, SMALL));
		TVector2 inside(27.9f, 24.1f);
		CHECK_FALSE(manager.IsPassable(inside, SMALL));

		// Next to the building, a unit fits only at the other side of the cell.
		TVector2 place;
		manager.PFToPos_Offset(place, SMALL, 10, 10);
		CHECK(place.x == 42.0f);
		CHECK(place.y == 42.0f);
		CHECK(island.At(5, 6) == 0);
		manager.PFToPos_Offset(place, SMALL, 5, 6);
		CHECK(place.x == 20.0f);
		CHECK(place.y == 28.0f); // the corner pushes it to this side too, by as many steps
		// At the corner it has to go three of the 14 steps of a cell in both directions.
		manager.PFToPos_Offset(place, SMALL, 5, 5);
		CHECK(place.x == doctest::Approx((5.0f + 4.0f / 14.0f) * 4.0f));
		CHECK(place.y == place.x);
		// A large one would have to leave the cell.
		CHECK(island.At(5, 6, LARGE) == 0xFC);
		CHECK_FALSE(manager.IsPassable(5, 6, LARGE));
		CHECK(manager.IsPassable(4, 6, LARGE));

		int x = 0;
		int z = 0;
		TVector2 position(21.0f, 43.9f);
		manager.PosToPF(x, z, position, SMALL);
		CHECK(x == 5);
		CHECK(z == 10);
		manager.PFToPos(position, SMALL, x, z);
		CHECK(position.x == 22.0f);
		CHECK(position.y == 42.0f);

		CHECK(manager.GetBytePassabilityRaw(6 * 16 + 6, SMALL) == 0xFF);
		CHECK(manager.GetPassabilityRaw(8 * 16, SMALL) == doctest::Approx(253.0f / 254.0f));
		CHECK(manager.GetPassability(1.0f, 32.0f, SMALL) == 253.0f * 0.75f); // between the edge and a free cell
		CHECK(manager.GetPassability(24.0f, 24.0f, SMALL) == 0.0f);          // a building doesn't count
	}

	TEST_CASE("changes of the map")
	{
		Island island;
		ASteerManager& manager = *island.manager;
		REQUIRE(manager.Initialise());
		CHECK(manager.IsPassable(6, 6, SMALL));
		island.Build(3, 3, ASimJPTerrain::s_uiFence);
		manager.UpdatePathfinding(31, 31, 24, 24, false); // in any order
		CHECK(island.At(6, 6) == 0xFD);
		island.Build(3, 3, 0);
		manager.UpdatePathfinding(24, 24, 31, 31, false);
		CHECK(island.At(6, 6) == 0);
		CHECK(island.At(5, 6, LARGE) == 0);
	}

	TEST_CASE("gaps between buildings")
	{
		Island island;
		ASteerManager& manager = *island.manager;
		island.Build(1, 3, ASimJPTerrain::s_uiBuilding);
		island.Build(3, 3, ASimJPTerrain::s_uiBuilding); // 8 wide, as wide as a small unit
		REQUIRE(manager.Initialise());
		CHECK(manager.IsPassable(4, 6, SMALL));
		CHECK(manager.IsPassable(5, 6, SMALL));
		CHECK_FALSE(manager.IsPassable(4, 6, LARGE));
		CHECK_FALSE(manager.IsPassable(5, 6, LARGE));
		TVector2 left;
		TVector2 right;
		manager.PFToPos_Offset(left, SMALL, 4, 6);
		manager.PFToPos_Offset(right, SMALL, 5, 6);
		CHECK(left.x == 20.0f); // both in the middle
		CHECK(right.x == 20.0f);
	}

	TEST_CASE("the way around a wall")
	{
		Island island;
		ASteerManager& manager = *island.manager;
		for (unsigned int block = 0; block < 6; ++block)
			island.Build(3, block, ASimJPTerrain::s_uiBuilding); // open from cell 12 on
		REQUIRE(manager.Initialise());
		TVector2 start(14.0f, 18.0f); // cell 3, 4
		TVector2 end(46.0f, 18.0f);   // cell 11, 4
		Way way(manager);
		const auto check = [&]
		{
			REQUIRE_FALSE(way.elements.IsEmpty());
			const APathElement* last = nullptr;
			bool isAround = false;
			for (const APathElement* element = way.elements.Begin(); element != way.elements.End();
			     element = element->Next())
			{
				CHECK(manager.IsPassable(element->m_sX, element->m_sZ, SMALL));
				isAround |= element->m_sX == 6 && element->m_sZ >= 12;
				if (last)
				{
					CHECK(std::abs(element->m_sX - last->m_sX) <= 1);
					CHECK(std::abs(element->m_sZ - last->m_sZ) <= 1);
				}
				last = element;
			}
			CHECK(isAround);
			CHECK_FALSE(way.Contains(3, 4)); // without the start and the end
			CHECK_FALSE(way.Contains(11, 4));
			CHECK(std::abs(last->m_sX - 11) <= 1);
			CHECK(std::abs(last->m_sZ - 4) <= 1);
		};

		SUBCASE("for a unit that turns at once")
		{
			REQUIRE(manager.AStar(&way.elements, &start, &end, 1000, SMALL, 0.0f));
			check();
		}
		SUBCASE("for one that needs time to turn")
		{
			TVector2 facing(0.0f, 1.0f);
			unsigned int length = 0;
			REQUIRE(manager.AStar(&way.elements, &start, &end, 1000, SMALL, facing, 1.0f, 1.0f, length));
			check();
			CHECK(length >= static_cast<unsigned int>(way.elements.Count()));
		}
		SUBCASE("only its beginning")
		{
			REQUIRE(manager.AStar(&way.elements, &start, &end, 3, SMALL, 0.0f));
			CHECK(way.elements.Count() == 3);
		}
		SUBCASE("none")
		{
			for (unsigned int block = 6; block < 8; ++block)
				island.Build(3, block, ASimJPTerrain::s_uiBuilding);
			manager.UpdatePathfinding(24, 48, 31, 63, false);
			CHECK_FALSE(manager.AStar(&way.elements, &start, &end, 1000, SMALL, 0.0f));
			CHECK(way.elements.IsEmpty());
		}
		SUBCASE("to where it is")
		{
			CHECK(manager.AStar(&way.elements, &start, &start, 1000, SMALL, 0.0f));
			CHECK(way.elements.IsEmpty());
		}
	}

	TEST_CASE("a unit goes on in its direction")
	{
		Island island;
		ASteerManager& manager = *island.manager;
		REQUIRE(manager.Initialise());
		TVector2 start(34.0f, 34.0f);
		TVector2 end(34.0f, 14.0f); // behind it
		TVector2 facing(0.0f, 1.0f);
		unsigned int length = 0;
		Way straight(manager);
		REQUIRE(manager.AStar(&straight.elements, &start, &end, 1000, SMALL, facing, 0.0f, 0.0f, length));
		CHECK(straight.elements.Count() == 4);
		CHECK(length == 5);
		CHECK(straight.Contains(8, 7));
		Way curve(manager);
		REQUIRE(manager.AStar(&curve.elements, &start, &end, 1000, SMALL, facing, 100.0f, 0.0f, length));
		CHECK_FALSE(curve.Contains(8, 7)); // turning back there would cost the most
		CHECK(curve.elements.Count() > 4);
	}

	TEST_CASE("the ways use the same elements again")
	{
		Island island;
		ASteerManager& manager = *island.manager;
		REQUIRE(manager.Initialise());
		TVector2 start(14.0f, 14.0f);
		TVector2 end(46.0f, 46.0f);
		for (int i = 0; i < 100; ++i) // there are 1100
		{
			Way way(manager);
			REQUIRE(manager.AStar(&way.elements, &start, &end, 1000, SMALL, 0.0f));
			REQUIRE(way.elements.Count() == 7);
		}
	}

	TEST_CASE("out of a building")
	{
		Island island;
		ASteerManager& manager = *island.manager;
		island.Build(3, 3, ASimJPTerrain::s_uiBuilding);
		REQUIRE(manager.Initialise());
		TVector2 position(31.0f, 26.0f); // cell 7, 6
		Way way(manager);
		REQUIRE(manager.BredthFirst(&way.elements, &position, 5, SMALL));
		REQUIRE(way.elements.Count() == 1);
		CHECK(way.elements.Begin()->m_sX == 8);
		CHECK(way.elements.Begin()->m_sZ == 6);
		CHECK_FALSE(manager.BredthFirst(&way.elements, &position, 0, SMALL));
	}

	TEST_CASE("random places")
	{
		Island island(8); // only places with enough room around them are used
		ASteerManager& manager = *island.manager;
		TVector2 point;
		REQUIRE(manager.Initialise());
		for (int i = 0; i < 50; ++i)
		{
			REQUIRE(manager.GetRandomPoint(point, SMALL, false));
			CHECK(manager.IsPassable(point, SMALL));
			REQUIRE(manager.GetRandomRangePoint(point, TVector3(64.0f, 0.0f, 64.0f), 6.0f, SMALL, false));
			CHECK(std::abs(point.x - 64.0f) <= 10.0f);
			CHECK(std::abs(point.y - 64.0f) <= 10.0f);
		}
		CHECK_FALSE(manager.GetRandomPoint(point, SMALL, true)); // no water
		CHECK_FALSE(manager.GetRandomRangePoint(point, TVector3(64.0f, 0.0f, 64.0f), 6.0f, SMALL, true));
	}

	TEST_CASE("a picture of the map")
	{
		Island island;
		ASteerManager& manager = *island.manager;
		REQUIRE(manager.Initialise());
		CHECK(manager.GetDebugColor(0xFF) == 0xFFFF0000);
		CHECK(manager.GetDebugColor(0xFB) == 0xFFFFFF00);
		CHECK(manager.GetDebugColor(0xFA) == 0xFF00FF00);
		CHECK(manager.GetDebugColor(0xF9) == 0xFF00FF80);
		CHECK(manager.GetDebugColor(0xF0) == 0xFFFF8040);
		CHECK(manager.GetDebugColor(0xEF) == 0xFF0000FF);
		CHECK(manager.GetDebugColor(0x12) == 0xFF121212);
		manager.SaveRegionsAsPPM(Toshi::TCString("local:map.ppm"), SMALL);
		std::ifstream file(island.folder.Get() / "map.ppm", std::ios::binary);
		const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
		CHECK(text.size() == 13 + 16 * 16 * 3);
		CHECK(text.substr(0, 13) == "P6\n16 16\n255\n");
		CHECK(text.substr(13, 3) == std::string("\xFF\0\0", 3));
	}
}

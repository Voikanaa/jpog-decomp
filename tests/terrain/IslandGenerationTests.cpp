// The island generator without the original: terrain/TerrainComparison compares all of SimJPTerrain.dll with it.
#include "render/GameFiles.h"
#include "simjpterrain/APerlinNoise.h"
#include "simjpterrain/ASimJPHeightFieldGeneration.h"
#include "toshi/kernel/strings/TCString.h"

#include <algorithm>
#include <doctest/doctest.h>
#include <vector>

using namespace jpog::test;
using Field = ASimJPHeightFieldGeneration;

namespace
{

std::vector<float> GetHeights(Field& field)
{
	std::vector<float> heights;
	for (int x = 0; x < field.GetWidth(); ++x)
	{
		for (int y = 0; y < field.GetHeight(); ++y)
			heights.push_back(field.GetData(x, y));
	}
	return heights;
}

std::vector<float> CreateIsland(unsigned int seed, int rivers)
{
	Field island(256, 256);
	island.CreateEntireIsland(seed, 0.4f, 0.39f, 1.5f, 2.8f, 8, 80, 11, rivers, 2, 0.4f, 0.55f, 0.3f);
	return GetHeights(island);
}

} // namespace

TEST_SUITE("island generation")
{
	TEST_CASE("the seed decides what an island looks like")
	{
		const std::vector<float> island = CreateIsland(1, 3);
		CHECK(island == CreateIsland(1, 3));
		CHECK(island != CreateIsland(2, 3));
		for (const float height : island)
			REQUIRE((height > -100.0f && height < 100.0f)); // and not NaN
	}

	TEST_CASE("islands are surrounded by the sea")
	{
		for (unsigned int seed = 1; seed < 6; ++seed)
		{
			const std::vector<float> island = CreateIsland(seed, static_cast<int>(seed));
			const auto land = std::count_if(island.begin(), island.end(), [](float height) { return height > 0.0f; });
			CHECK(land > 256 * 256 / 10);
			CHECK(land < 256 * 256 * 9 / 10);
			CHECK(island.front() < 0.0f);
			CHECK(island.back() < 0.0f);
		}
	}

	TEST_CASE("noise repeats itself and stays small")
	{
		APerlinNoise first(5);
		std::vector<float> values;
		for (int i = 0; i < 200; ++i)
			values.push_back(first.noise1(static_cast<float>(i) * 0.37f));
		APerlinNoise second(5);
		for (int i = 0; i < 200; ++i)
		{
			const float value = second.noise1(static_cast<float>(i) * 0.37f);
			CHECK(value == values[static_cast<std::size_t>(i)]);
			CHECK((value >= -1.0f && value <= 1.0f));
		}
		CHECK(first.noise1(3.0f) == 0.0f); // at the grid points
	}

	TEST_CASE("heights survive being saved")
	{
		const TemporaryFolder folder("jpog_island");
		const LocalFiles files(folder.Get());
		Field field(20, 12);
		for (int x = 0; x < 20; ++x)
		{
			for (int y = 0; y < 12; ++y)
				field.SetData(x, y, static_cast<float>(x * 12 + y) / 255.0f);
		}
		field.SaveAsFullQuality("local:full.hm");
		Field loaded(20, 12);
		REQUIRE(loaded.LoadFullQuality("local:full.hm"));
		CHECK(GetHeights(loaded) == GetHeights(field));
		Field tooLarge(20, 13);
		CHECK_FALSE(tooLarge.LoadFullQuality("local:full.hm"));
		CHECK_FALSE(loaded.LoadFullQuality("local:missing.hm"));
	}

	TEST_CASE("copies have their own heights")
	{
		Field field(8, 8);
		field.SetAllZero();
		Field copy(field);
		copy.SetData(3, 4, 1.0f);
		CHECK(field.GetData(3, 4) == 0.0f);
		field = copy;
		CHECK(field.GetData(3, 4) == 1.0f);
	}
}

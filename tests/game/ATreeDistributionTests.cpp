// Where trees grow, with a small file and the game's.

#include "game/ATreeDistribution.h"
#include "game/TestGameKernel.h"
#include "render/GameFiles.h"
#include "support/OriginalModule.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/strings/TCString.h"

#include <doctest/doctest.h>
#include <filesystem>
#include <set>
#include <string>

using Toshi::TCString;
using Toshi::TVector3;

namespace
{

TCString Path(const std::filesystem::path& file)
{
	return TCString(("abs:" + file.generic_string()).c_str());
}

std::string Point(const char* position, const char* densities, const char* radius = "1.0")
{
	const std::string name = "\tP ";
	return name + "Radius=" + radius + "\r\n" + name + "MinSep=-4.0\r\n" + name + "MinRadial=2.0\r\n" + name +
	       "Pos=" + position + "\r\n" + name + "NoOfDensitys=" + densities;
}

} // namespace

TEST_CASE("ATreeDistribution: points by their squares")
{
	const TestGameKernel kernel;
	const jpog::test::TemporaryFolder folder("jpog_trees");
	const std::string text =
	    "[Distribution]\r\nBubbles=3\r\nAesBubbles=2\r\nTotalNoOFRadii=3\r\n" +
	    Point("20.5 1.25", "2\r\nP Density0=12\r\nP Density1=3\r\nP Radius0=1.5\r\nP Radius1=2.25\r\n") +
	    Point("3.0 2.0", "1\r\nP Density0=7\r\nP Radius0=9.75\r\n") + Point("21.0 7.5", "0\r\n") +
	    Point("127.5 127.5", "0\r\n", "0.5") + Point("0.0 9.0", "0\r\n", "6.25");
	folder.Write("trees.ini", jpog::test::Bytes(text.begin(), text.end()));
	ATreeDistribution trees;
	CHECK_FALSE(trees.Create(Path(folder.Get() / "missing.ini")));
	REQUIRE(trees.Create(Path(folder.Get() / "trees.ini")));
	CHECK(trees.GetNumberOfType1Points() == 3);
	CHECK(trees.GetNumberOfType2Points() == 2);

	const ATreeDistribution::AType1Trees* tree = trees.GetType1PointFromUISquare(0, 0);
	REQUIRE(tree != nullptr);
	CHECK(tree->m_fX == 3.0f);
	CHECK(tree->m_usDensityCount == 1);
	CHECK(tree->m_psDensities[0] == 7);
	CHECK(tree->m_pfRadii[0] == 9.75f);
	CHECK(trees.GetNextType1PointFromUISquare() == nullptr);

	CHECK(trees.GetType1PointFromUISquare(1, 0) == nullptr);
	tree = trees.GetType1PointFromUISquare(18, 32); // the same as (2, 0), two regions further down
	REQUIRE(tree != nullptr);
	CHECK(tree->m_fZ == 1.25f);
	CHECK(tree->m_psDensities[0] == 12);
	CHECK(tree->m_psDensities[1] == 3);
	CHECK(tree->m_pfRadii[1] == 2.25f);
	TVector3 position(0.0f, 5.0f, 0.0f);
	trees.GetCurType1Pos(position);
	CHECK(position.x == 148.5f);
	CHECK(position.y == 5.0f);
	CHECK(position.z == 257.25f);
	CHECK(trees.GetNextType1PointFromUISquare() != nullptr);
	CHECK(trees.GetNextType1PointFromUISquare() == nullptr);

	const ATreeDistribution::AType2Trees* other = trees.GetType2PointFromUISquare(0, 1);
	REQUIRE(other != nullptr);
	CHECK(other->m_usIndex == 4);
	CHECK(other->m_fRadius == 6.25f);
	other = trees.GetType2PointInRegion(120, 120, 127, 127);
	REQUIRE(other != nullptr);
	CHECK(other->m_usIndex == 3);
	trees.GetCurType2Pos(position);
	CHECK(position.z == 127.5f);
	CHECK(trees.GetNextType2PointInRegion() == nullptr);

	// The empty second square gives the first point of the third, which comes again.
	CHECK(trees.GetType1PointInRegion(0, 0, 23, 7)->m_fX == 3.0f);
	CHECK(trees.GetNextType1PointInRegion()->m_fX == 20.5f);
	CHECK(trees.GetNextType1PointInRegion()->m_fX == 20.5f);
	CHECK(trees.GetNextType1PointInRegion()->m_fX == 21.0f);
	CHECK(trees.GetNextType1PointInRegion() == nullptr);
}

TEST_CASE("ATreeDistribution: numbers in the file")
{
	const TestGameKernel kernel;
	ATreeDistribution trees;
	char integer[] = "467\r";
	char position[] = "57.455788";
	CHECK(trees.ToInt(integer) == 467);
	CHECK(trees.ToFloat(position) == doctest::Approx(57.455788f));
}

#if JPOG_HAS_ORIGINAL_MODULES

TEST_CASE("ATreeDistribution: the game's trees")
{
	const std::filesystem::path file = jpog::test::OriginalModuleDirectory() / "Data/TreeDist.ini";
	if (!std::filesystem::exists(file))
	{
		MESSAGE("skipped: no original game");
		return;
	}
	const TestGameKernel kernel;
	ATreeDistribution trees;
	REQUIRE(trees.Create(Path(file)));
	CHECK(trees.GetNumberOfType1Points() == 467);
	CHECK(trees.GetNumberOfType2Points() == 1);
	std::set<const void*> found;
	for (unsigned int z = 0; z < 16; ++z)
	{
		for (unsigned int x = 0; x < 16; ++x)
		{
			const auto isInside = [x, z](float px, float pz)
			{ return static_cast<unsigned int>(px) / 8 == x && static_cast<unsigned int>(pz) / 8 == z; };
			for (const auto* tree = trees.GetType1PointFromUISquare(x, z); tree != nullptr;
			     tree = trees.GetNextType1PointFromUISquare())
			{
				CHECK(isInside(tree->m_fX, tree->m_fZ));
				CHECK(tree->m_usDensityCount >= 1);
				found.insert(tree);
			}
			for (const auto* tree = trees.GetType2PointFromUISquare(x, z); tree != nullptr;
			     tree = trees.GetNextType2PointFromUISquare())
			{
				CHECK(isInside(tree->m_fX, tree->m_fZ));
				CHECK(tree->m_fRadius > 0.0f);
				found.insert(tree);
			}
		}
	}
	CHECK(found.size() == 468); // the file has 5467, but its header names fewer
}

#endif

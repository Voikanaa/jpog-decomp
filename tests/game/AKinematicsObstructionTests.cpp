// What units walk around inside buildings.

#include "game/AKinematicsObstruction.h"
#include "game/AUnitFactory.h"
#include "game/TestGameKernel.h"
#include "game/UnitFiles.h"
#include "support/OriginalModule.h"

#include <cmath>
#include <doctest/doctest.h>

using jpog::test::Pooled;
using Toshi::TVector3;

namespace
{

constexpr char FOUNTAIN[] = R"(Good {
	NumObstructions = 2;
	Obstruction[0] {
		Type = AKinematicsObstructionCircle;
		Position = { 2.0, 0.0, 0.0 };
		HardRadius = 1.0;
		SoftRadius = 3.0;
	}
	Obstruction[1] {
		Type = AKinematicsObstructionCircle;
		Position = { 100.0, 0.0, 0.0 };
		HardRadius = 1.0;
		SoftRadius = 2.0;
	}
}
NoRadius {
	NumObstructions = 1;
	Obstruction[0] { Type = AKinematicsObstructionCircle; Position = { 2.0, 0.0, 0.0 }; HardRadius = 1.0; }
}
NoType { NumObstructions = 1; Obstruction[0] { HardRadius = 1.0; } }
WrongType { NumObstructions = 1; Obstruction[0] { Type = AUnitStaticData; } }
Abstract { NumObstructions = 1; Obstruction[0] { Type = AKinematicsObstruction; } }
TooFew { NumObstructions = 1; }
Empty { NumObstructions = 0; }
)";

void CheckNear(const TVector3& value, float x, float y, float z)
{
	CHECK(value.x == doctest::Approx(x));
	CHECK(value.y == doctest::Approx(y));
	CHECK(value.z == doctest::Approx(z));
}

} // namespace

TEST_CASE("AKinematicsObstructionArray: reads and affects units")
{
	const TestGameKernel kernel;
	const jpog::test::TemporaryFolder folder("jpog_obstructions");
	jpog::test::SetGameFolder(folder.Get());
	jpog::test::WriteUnit(folder, "fountain.ini", FOUNTAIN);
	AUnitFactory factory;
	AUnitFactoryUnitType* type = factory.GetUnitType(Pooled("fountain"));
	REQUIRE(type != nullptr);

	const TVector3 building(10.0f, 5.0f, 20.0f);
	const TVector3 east(1.0f, 0.0f, 0.0f);
	AKinematicsObstructionArray obstructions;
	CHECK_FALSE(obstructions.Initialise(building, east, nullptr));
	for (const char* name : {"NoRadius", "NoType", "WrongType", "Abstract", "TooFew"})
	{
		INFO(name);
		REQUIRE(type->GetSubSection(name) != nullptr);
		CHECK_FALSE(obstructions.Initialise(building, east, type->GetSubSection(name)));
		CHECK(obstructions.Size() == 0);
	}
	CHECK(obstructions.Initialise(building, east, type->GetSubSection("Empty")));
	CHECK(obstructions.Size() == 0);
	CHECK(obstructions.Initialise(building, east, type->GetSubSection("Good")));
	CHECK(obstructions.Initialise(building, east, type->GetSubSection("Good"))); // replaces them
	CHECK(obstructions.Size() == 2);
	CHECK(obstructions[0]->IsExactly(AKinematicsObstructionCircle::m_sClass));

	// The first is around (12, 20).
	CHECK(obstructions.GetEarlyStopRadius(TVector3(14.0f, 5.0f, 20.0f)) == 3.0f);
	CHECK(obstructions.GetEarlyStopRadius(TVector3(15.5f, 5.0f, 20.0f)) == 0.0f);
	CHECK(obstructions.GetEarlyStopRadius(TVector3(110.0f, 5.0f, 20.0f)) == 2.0f);

	const TVector3 before(0.0f, 0.0f, 0.0f);
	SUBCASE("outside, or on its way out")
	{
		TVector3 position(16.0f, 7.0f, 20.0f);
		TVector3 direction(-1.0f, 0.0f, 0.0f);
		obstructions.AffectUnit(before, position, direction);
		CheckNear(position, 16.0f, 7.0f, 20.0f);
		CheckNear(direction, -1.0f, 0.0f, 0.0f);
		position = TVector3(14.0f, 7.0f, 20.0f);
		direction = TVector3(1.0f, 0.0f, 0.0f);
		obstructions.AffectUnit(before, position, direction);
		CheckNear(direction, 1.0f, 0.0f, 0.0f);
	}
	SUBCASE("half way in")
	{
		// Half of its direction (-0.8, 0.6), and half along the circle on the side it goes to, (0, 1).
		TVector3 position(14.0f, 7.0f, 20.0f);
		TVector3 direction(-0.8f, 0.0f, 0.6f);
		obstructions.AffectUnit(before, position, direction);
		CheckNear(position, 14.0f, 7.0f, 20.0f);
		const float length = std::sqrt(0.4f * 0.4f + 0.8f * 0.8f);
		CheckNear(direction, -0.4f / length, 0.0f, 0.8f / length);
		direction = TVector3(-0.8f, 0.0f, -0.6f);
		obstructions.AffectUnit(before, position, direction);
		CheckNear(direction, -0.4f / length, 0.0f, -0.8f / length);
	}
	SUBCASE("too far in")
	{
		TVector3 position(12.5f, 7.0f, 20.0f);
		TVector3 direction(-0.8f, 0.0f, 0.6f);
		obstructions.AffectUnit(before, position, direction);
		CheckNear(position, 13.0f, 12.0f - 5.0f, 20.0f);
		CheckNear(direction, 0.0f, 0.0f, 1.0f);
	}
	SUBCASE("in the middle")
	{
		TVector3 position(12.0f, 7.0f, 20.0f);
		TVector3 direction(0.0f, 0.5f, 2.0f);
		obstructions.AffectUnit(before, position, direction);
		CheckNear(position, 12.0f, 7.0f, 21.0f);
		CheckNear(direction, 0.0f, 0.5f, 2.0f); // it goes out that way
	}
	SUBCASE("they turn with the building")
	{
		CHECK(obstructions.Initialise(building, TVector3(0.0f, 0.0f, 1.0f), type->GetSubSection("Good")));
		CHECK(obstructions.GetEarlyStopRadius(TVector3(10.0f, 5.0f, 24.0f)) == 3.0f);
		CHECK(obstructions.GetEarlyStopRadius(TVector3(14.0f, 5.0f, 20.0f)) == 0.0f);
	}
}

#if JPOG_HAS_ORIGINAL_MODULES

TEST_CASE("AKinematicsObstructionArray: the game's fountain")
{
	const std::filesystem::path game = jpog::test::OriginalModuleDirectory();
	if (!std::filesystem::exists(game / "Data/Units"))
	{
		MESSAGE("skipped: no original game");
		return;
	}
	const TestGameKernel kernel;
	jpog::test::SetGameFolder(game);
	AUnitFactory factory;
	AUnitFactoryUnitType* fountain = factory.GetUnitType(Pooled("fountn"));
	REQUIRE(fountain != nullptr);
	AKinematicsObstructionArray obstructions;
	CHECK(obstructions.Initialise(TVector3(0.0f, 0.0f, 0.0f), TVector3(1.0f, 0.0f, 0.0f),
	                              fountain->GetSubSection("Obstructions")));
	CHECK(obstructions.Size() == 5);
	CHECK(obstructions.GetEarlyStopRadius(TVector3(0.0f, 0.0f, 3.25f)) == 3.5f);
	CHECK(obstructions.GetEarlyStopRadius(TVector3(3.5f, 0.0f, -4.5f)) == 1.2f);
	CHECK(obstructions.GetEarlyStopRadius(TVector3(0.0f, 0.0f, 3.75f)) == 0.0f);
}

#endif

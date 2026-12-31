// What dinosaurs know about the units around them, where they live, and what they do far away.

#include "game/ADinoBehaviourLOD.h"
#include "game/ADinoPerception.h"
#include "game/ATerritoryDecalUpdate.h"
#include "game/AUnitTerritory.h"
#include "game/SaveFixture.h"
#include "game/TestDinosaur.h"
#include "game/TestTerrain.h"
#include "toshi/kernel/TKernelInterface.h"

#include <cmath>
#include <doctest/doctest.h>
#include <string>

using namespace jpog::test;
using Toshi::TVector3;

namespace
{

constexpr unsigned int FRIENDS = APerception::AVAILABILITY_FRIEND;

bool TSTDCALL IsAnyUnit(const AUnit&, const AUnit&, const AUnit*, bool&)
{
	return true;
}
bool TSTDCALL IsNoUnit(const AUnit&, const AUnit&, const AUnit*, bool&)
{
	return false;
}

struct Fixture : DinosaurPark
{
	Fixture() : DinosaurPark("Health = 8; Energy = 4; Metabolism = 2; Visual = 100; Territory = 20; ") {}
};

} // namespace

TEST_CASE_FIXTURE(Fixture, "ADinoPerception: knows nothing at first")
{
	TestDinosaur& steg = Create("steg");
	ADinoPerception perception;
	AUnit* other = &steg;
	CHECK(perception.GetDanger(APerception::AVAILABILITY_AGGRESSOR, steg, &other) == 0.0f);
	CHECK(other == nullptr);
	CHECK(perception.GetHighestAvailability(APerception::AVAILABILITY_FOOD, steg) == 0.0f);
	CHECK(perception.GetHighestUnitUID(APerception::AVAILABILITY_FRIEND, steg) == 0);
	CHECK(perception.GetHighestUnitUID(steg, IsAnyUnit) == 0);
	CHECK(perception.GetAvailabilityCount(APerception::AVAILABILITY_FRIEND) == 0);
	CHECK(perception.GetUnitCount(steg, IsAnyUnit) == 0);
	CHECK(perception.GetTerritoryRating(steg) == 0.0f);
	CHECK(perception.GetSpeciesCrowding(steg) == 0.0f);
	TVector3 position(1.0f, 2.0f, 3.0f);
	CHECK_FALSE(perception.GetHighestAvailabilityPos(APerception::AVAILABILITY_FOOD, steg, position));
	CHECK(position.x == 1.0f);
	CHECK(perception.GetHighestAvailability(APerception::AVAILABILITY_LURE, steg) == 0.0f);
}

// The save has the units; the fake nets of this park don't recognise any.
TEST_CASE_FIXTURE(Fixture, "ADinoPerception: the closest unit of a type")
{
	TestDinosaur& self = Create("steg");
	TestDinosaur& nearby = Create("steg", TVector3(0.0f, 0.0f, 3.0f));
	TestDinosaur& far = Create("steg", TVector3(4.0f, 0.0f, 0.0f));
	TestDinosaur& threat = Create("raptor", TVector3(0.0f, 0.0f, 4.0f));
	std::string text = SaveText(folder, [&](ASaveData& data) { ADinoPerception().Serialise(data); });
	const auto describe = [](const AUnit& unit, int type)
	{
		return "\t\tID = " + std::to_string(unit.GetUID()) +
		       "u;\n\t\tDistSq = 1f;\n\t\tType = " + std::to_string(type) +
		       "u;\n\t\tMag = 1f;\n\t\tTime = 0f;\n\t\tInvalidate = 1000000f;\n";
	};
	const std::string none = "Units = 0;\n";
	const std::size_t place = text.find(none);
	REQUIRE(place != std::string::npos);
	text.replace(place, none.size(),
	             "Units = 3;\n" + describe(far, NNPERCEPTION_SOCIAL) + describe(nearby, NNPERCEPTION_SOCIAL) +
	                 describe(threat, NNPERCEPTION_THREAT));
	text.replace(text.find("Refresh = 1"), 11, "Refresh = 0");
	folder.Write("test.sav", Bytes(text.begin(), text.end()));

	ADinoPerception perception;
	LoadText(folder, [&](ASaveData& data) { CHECK(perception.Deserialise(data)); });
	CHECK(perception.GetHighestUnitUID(static_cast<APerception::AvailabilityType>(FRIENDS), self) == nearby.GetUID());
	CHECK(perception.GetHighestUnitUID(APerception::AVAILABILITY_PLAY, self, IsNoUnit) == 0);
	CHECK(perception.GetHighestUnitUID(self, IsAnyUnit) == nearby.GetUID());
	CHECK(perception.GetHighestUnitUID_PosOffset(APerception::AVAILABILITY_FRIEND, self, TVector3(4.0f, 0.0f, 0.0f)) ==
	      nearby.GetUID()); // the place doesn't matter
	CHECK(perception.GetHighestUnitUID(APerception::AVAILABILITY_FOOD, self) == 0);
	CHECK(perception.GetHighestAvailability(APerception::AVAILABILITY_FRIEND, self) == 1.0f - 9.0f / 10000.0f);
	CHECK(perception.GetUnitCount(self, IsAnyUnit) == 3);
	TVector3 position(0.0f, 0.0f, 0.0f);
	CHECK(perception.GetHighestAvailabilityPos(APerception::AVAILABILITY_FRIEND, self, position));
	CHECK(position.z == 3.0f);

	AUnit* other = nullptr;
	CHECK(perception.GetDanger(APerception::AVAILABILITY_AGGRESSOR, self, &other) == 1.0f - 16.0f / 10000.0f);
	CHECK(other == &threat);
	threat.m_afVars[AActiveUnit::VAR_HEALTH] = 0.0f;
	CHECK(perception.GetDanger(APerception::AVAILABILITY_AGGRESSOR, self, &other) == 0.0f);
	CHECK(other == &threat);

	const std::string saved = SaveText(folder, [&](ASaveData& data) { perception.Serialise(data); });
	CHECK(saved.find("Units = 3;") != std::string::npos);
}

TEST_CASE_FIXTURE(Fixture, "AUnitTerritory: the places that a dinosaur likes")
{
	TestDinosaur& steg = Create("steg");
	AUnitTerritory territory;
	CHECK_FALSE(territory.PointInsideTerritory(TVector3(0.0f, 0.0f, 0.0f)));
	CHECK(territory.GetTerritoryRating(TVector3(0.0f, 0.0f, 0.0f)) == 0.0f);
	CHECK_FALSE(territory.AddTerritoryFactor(AUnitTerritory::TERRITORY_WATER, TVector3(3.0f, 0.0f, 4.0f), 5.0f, steg));
	CHECK(territory.AddTerritoryFactor(AUnitTerritory::TERRITORY_WATER, TVector3(100.0f, 0.0f, 100.0f), 5.0f, steg));
	CHECK(territory.GetNumFactors() == 1);
	CHECK(territory.GetTerritoryRadius() == 20.0f);
	CHECK(territory.GetTerritoryRadiusSq() == 400.0f);
	CHECK(territory.GetTerritoryCentre().x == 100.0f);
	CHECK(territory.GetTerritoryRating(TVector3(110.0f, 0.0f, 100.0f)) == 0.75f);
	CHECK(territory.PointInsideTerritory(TVector3(119.0f, 0.0f, 100.0f)));
	CHECK_FALSE(territory.PointInsideTerritory(TVector3(120.0f, 0.0f, 100.0f)));

	// Another one of the same type isn't better.
	CHECK_FALSE(
	    territory.AddTerritoryFactor(AUnitTerritory::TERRITORY_WATER, TVector3(50.0f, 0.0f, 50.0f), 5.0f, steg));
	CHECK(territory.AddTerritoryFactor(AUnitTerritory::TERRITORY_FOOD, TVector3(110.0f, 0.0f, 100.0f), 5.0f, steg));
	CHECK(territory.GetTerritoryCentre().x == 105.0f); // in the middle
	CHECK(territory.AddTerritoryFactor(AUnitTerritory::TERRITORY_SOCIAL, TVector3(390.0f, 0.0f, 100.0f), 5.0f, steg));
	CHECK(territory.GetNumFactors() == 3);
	CHECK(territory.GetTerritoryCentre().x == 120.0f); // not further than the radius from the best one

	CHECK(territory.IsTerritoryUpdateNeeded());
	territory.UpdateTerritory();
	CHECK_FALSE(territory.IsTerritoryUpdateNeeded());

	AUnitTerritory other;
	const std::string text = CheckSaved(territory, other);
	CHECK(text.find("NumFactors = 3;") != std::string::npos);
	CHECK(other.GetTerritoryRating(TVector3(130.0f, 0.0f, 100.0f)) == 0.75f);
}

#if JPOG_TEST_TERRAIN

TEST_CASE_FIXTURE(Fixture, "AUnitTerritory: its marks on the ground fade")
{
	AUnitTerritory territory;
	ATerritoryDecalUpdate update;
	update.SetUpdateOn(territory, 0.12f);
	CHECK(update.IsTerritory(territory));
	CHECK(territory.GetDecalsList().Count() == 5);
	CHECK_FALSE(update.Update(0.5f)); // one step each second
	CHECK_FALSE(update.Update(0.75f));
	CHECK_FALSE(update.Update(1.5f));
	CHECK(update.Update(1.5f));

	// New ones replace the old ones.
	const ATerritoryDecal* old = territory.GetDecalsList().Begin();
	ATerritoryDecalUpdate next;
	next.SetUpdateOn(territory, 0.12f);
	CHECK(territory.GetDecalsList().Begin() == old);
	next.Update(1.5f);
	CHECK(territory.GetDecalsList().Count() == 5);
	territory.EnableDecal(false);
	CHECK(territory.GetDecalsList().Count() == 0);
}

#endif

TEST_CASE_FIXTURE(Fixture, "ADinoBehaviourLOD: needs of dinosaurs that are far away")
{
	TestDinosaur& steg = Create("steg");
	for (const int var : {AActiveUnit::VAR_FOOD_ENERGY, AActiveUnit::VAR_WATER, AActiveUnit::VAR_WASTE,
	                      AActiveUnit::VAR_SLEEPYNESS, AActiveUnit::VAR_USABLE_ENERGY, AActiveUnit::VAR_HEALTH})
		steg.m_afVars[var] = 0.5f;
	ADinoBehaviourLOD behaviour;
	const auto update = [&](int drive)
	{ behaviour.UpdateBehaviour(&steg, static_cast<ADrivesEnumeration::DRIVES_ENUMERATION>(drive), 2.0f); };
	const float step = 2.0f * 0.01f;
	update(1);
	CHECK(steg.GetVar(AActiveUnit::VAR_FOOD_ENERGY) == 0.5f - step);
	CHECK(steg.GetVar(AActiveUnit::VAR_WATER) == 0.5f - step);
	CHECK(steg.GetVar(AActiveUnit::VAR_WASTE) == 0.5f + step);
	CHECK(steg.GetVar(AActiveUnit::VAR_SLEEPYNESS) == 0.5f + step);
	CHECK(steg.GetVar(AActiveUnit::VAR_USABLE_ENERGY) == 0.5f);

	update(7); // it defecates
	CHECK(steg.GetVar(AActiveUnit::VAR_WASTE) == doctest::Approx(0.5f + step));
	update(9); // it rests
	CHECK(steg.GetVar(AActiveUnit::VAR_USABLE_ENERGY) == 0.5f + step);
	steg.m_afVars[AActiveUnit::VAR_SLEEPYNESS] = 1.0f;
	update(8); // it is too tired to go home
	CHECK(steg.GetVar(AActiveUnit::VAR_SLEEPYNESS) == 1.0f - step);
	steg.m_afVars[AActiveUnit::VAR_WATER] = 0.01f;
	update(1);
	CHECK(steg.GetVar(AActiveUnit::VAR_WATER) == 0.0f);
	CHECK(steg.GetVar(AActiveUnit::VAR_HEALTH) == 0.5f);
}

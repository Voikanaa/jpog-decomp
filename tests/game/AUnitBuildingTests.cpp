// A building, its health and doors, and units that walk through it. Expected values are worked out by hand.

#include "game/ABuildingExit.h"
#include "game/ABuildingSteer.h"
#include "game/ACommonBuildingComponent.h"
#include "game/AInteriorNetwork.h"
#include "game/AInteriorPath.h"
#include "game/BuildingFixture.h"
#include "game/OriginalSaves.h"
#include "game/SaveFixture.h"
#include "game/TestUnit.h"
#include "game/TestVisitors.h"
#include "simjpterrain/ATerrainFootprintObstructionData.h"

#include <algorithm>
#include <doctest/doctest.h>
#include <string>

using jpog::test::g_aEvents;
using Toshi::TCString;
using Toshi::TVector2;
using Toshi::TVector3;

namespace
{

constexpr int EVENT_DAMAGED = 0x18;
constexpr int EVENT_STOPPED_WORKING = 0x19;

struct Fixture : jpog::test::BuildingFixture
{
	Fixture() : BuildingFixture("jpog_building_tests") {}

	static bool HasEvent(int event) { return std::count(g_aEvents.begin(), g_aEvents.end(), event) != 0; }
};

// From one exit to the other, on two paths; the second has room for one unit. Another network has one path.
struct Interior : Fixture
{
	Interior()
	    : building(
	          CreateBuilding("Building { Capacity = 3; NumExits = 2;\n"
	                         "Exit[0] { Type = Interior; SnapToStart = 1; }\nExit[1] { Type = Interior; }\n"
	                         "NumInteriorNetworks = 2;\n"
	                         "Network[0] { Name = sp; NumPaths = 2;\n"
	                         "Path[0] { FromExit = 0; ToPath = 1; }\nPath[1] { ToExit = 1; MaxUsers = 1; } }\n"
	                         "Network[1] { Name = vis; NumPaths = 1; Path[0] { FromExit = 1; Invisible = 1; } } }\n"))
	{
	}

	TestUnit& CreateWalker()
	{
		WriteUnit(folder, "walker.ini", "Unit { TClass = TestUnit; }\n");
		return static_cast<TestUnit&>(
		    *manager->CreateUnit("walker", TVector3(0.0f, 0.0f, 0.0f), TVector3(0.0f, 0.0f, 1.0f)));
	}
	AInteriorPath& GetPath(int network, int path)
	{
		return *building.GetInteriorNetworkForIndex(network).GetPath(path);
	}
	bool IsInside(TestUnit& unit) { return unit.GetSteer().IsInBuilding(building); }

	AnimatedBuilding& building;
};

} // namespace

TEST_CASE_FIXTURE(Fixture, "AUnitBuilding: a new one")
{
	AnimatedBuilding& building = CreateBuilding("Building { BuildingType = slave; Capacity = 7; NumWallPoints = 2; }\n"
	                                            "Traits { Health = 200; }\n");
	CHECK(building.GetBuildingType() == AUnitBuilding::BUILDING_SLAVE);
	CHECK(building.IsBuildingOnFence());
	CHECK(building.GetMaxBuildings() == 0);
	CHECK_FALSE(building.IsConnectedToRoad());
	CHECK_FALSE(building.AreVisitorsAllowed());

	// Its model is turned by a quarter, so it is as wide as the file says when it faces along Z.
	const TVector3 facing = building.GetSteer().GetFacingDir();
	CHECK(facing.x == doctest::Approx(-1.0f));
	CHECK(building.GetUIFootPrintX() == 4);
	CHECK(building.GetUIFootPrintY() == 2);
	CHECK(building.GetHalfFootPrint() == TVector2(16.0f, 8.0f));
	CHECK(building.GetFootPrintCentre() == TVector2(10.0f, 20.0f));

	const ACommonBuildingComponent& component = *building.GetCommonBuildingComponent();
	CHECK(component.GetHealth() == 200);
	CHECK(component.GetCapacity() == 7);
	CHECK(component.GetPopulation() == 0);
}

TEST_CASE_FIXTURE(Fixture, "AUnitBuilding: the other way round")
{
	AnimatedBuilding& building = CreateBuilding("Building { CentreOffset = {4, 0, 0}; }\n", TVector3(1.0f, 0.0f, 0.0f));
	CHECK(building.GetUIFootPrintX() == 2);
	CHECK(building.GetUIFootPrintY() == 4);
	CHECK(building.GetHalfFootPrint() == TVector2(8.0f, 16.0f));
	// The offset turns with it, by -90 degrees: X becomes Z.
	const TVector2 centre = building.GetFootPrintCentre();
	CHECK(centre.x == doctest::Approx(10.0f));
	CHECK(centre.y == doctest::Approx(24.0f));
}

TEST_CASE("AUnitBuilding: directions")
{
	using Building = AUnitBuilding;
	for (int i = 0; i < Building::FACING_COUNT; ++i)
	{
		const auto facing = static_cast<Building::FacingDirection>(i);
		CHECK(Building::ConvertVectorToFacing(Building::ConvertFacingToVector(facing)) == facing);
	}
	CHECK(Building::ConvertFacingToVector(Building::FACING_COUNT) == TVector3(0.0f, 0.0f, 0.0f));
	CHECK(Building::ConvertVectorToFacing(TVector3(0.9f, 0.0f, 0.1f)) == Building::FACING_POSITIVE_X);
}

TEST_CASE_FIXTURE(Fixture, "AUnitBuilding: health and doors")
{
	AnimatedBuilding& building = CreateBuilding("Traits { Health = 200; }\n");
	const auto hurt = [&](float amount)
	{
		g_aEvents.clear();
		building.HurtUnit(amount, static_cast<AUnit::UnitHurtType>(0), nullptr);
	};
	CHECK(building.IsPerfectHealth());
	hurt(50.0f);
	CHECK(building.GetHealthRatio() == 0.75f);
	CHECK(HasEvent(EVENT_DAMAGED));
	CHECK_FALSE(HasEvent(EVENT_STOPPED_WORKING));
	CHECK_FALSE(building.IsDamagedStopWorking());
	hurt(10.0f); // already known
	CHECK(g_aEvents.empty());

	hurt(50.0f);
	CHECK(building.IsDamagedStopWorking());
	CHECK(HasEvent(EVENT_STOPPED_WORKING));
	CHECK(building.IsForcedClosed());
	CHECK_FALSE(building.SetBuildingClosed(false));
	CHECK(building.IsBuildingClosed());

	building.HealUnit(20.0f, static_cast<AUnit::UnitHealType>(0), nullptr);
	CHECK(building.GetCommonBuildingComponent()->GetHealth() == 110);
	CHECK_FALSE(building.IsForcedClosed());
	CHECK_FALSE(building.IsBuildingClosed());

	building.SetOverrideFlag(AUnitBuilding::OVERRIDE_PLAYER);
	CHECK(building.IsOverrideFlagSet(AUnitBuilding::OVERRIDE_PLAYER));
	CHECK(building.GetOverrideFlags() == AUnitBuilding::OVERRIDE_PLAYER);
	building.ClearOverrideFlag(AUnitBuilding::OVERRIDE_PLAYER);
	CHECK_FALSE(building.IsForcedClosed());

	hurt(-1.0f); // everything
	CHECK(building.GetHealthRatio() == 0.0f);
	CHECK_FALSE(building.IsUnitDead()); // never
	jpog::test::g_bMissionSiteB = true; // where nothing hurts buildings
	building.GetCommonBuildingComponent()->SetToFullHealth();
	hurt(50.0f);
	CHECK(building.IsPerfectHealth());
}

TEST_CASE_FIXTURE(Fixture, "AUnitBuilding: trees where the model has a bone for them")
{
	AnimatedBuilding& building = CreateBuilding("Building { Capacity = 1; }\n");
	CHECK(jpog::test::g_aTrees == std::vector<std::string>{"group", "fern"});
	int count = 0;
	for (auto tree = building.GetTreeList().Begin(); tree != building.GetTreeList().End(); ++tree)
		++count;
	CHECK(count == 2);
}

TEST_CASE_FIXTURE(Fixture, "AUnitBuilding: two that are linked")
{
	AnimatedBuilding& first = CreateBuilding("Building { Capacity = 1; }\n");
	auto& second = static_cast<AUnitBuilding&>(
	    *manager->CreateUnit("tower", TVector3(50.0f, 0.0f, 20.0f), TVector3(0.0f, 0.0f, 1.0f)));
	CHECK(first.GetLinkedBuilding() == nullptr);
	AUnitBuilding::LinkBuildings(first, second);
	CHECK(first.GetLinkedBuilding() == &second);
	CHECK(second.GetLinkedBuilding() == &first);
	CHECK(second.GetMasterBuilding() == &second); // neither is a slave
	manager->DestroyUnit(&first);
	CHECK(second.IsDying());
}

TEST_CASE_FIXTURE(Fixture, "AUnitBuilding: which cells block units")
{
	// Two blocks of the terrain wide and one deep, so 4 x 2 cells. The file's first row is the building's back.
	const std::string file = "Building { ObstructionMask = { 1, 0, 0, 0, 0, 0, 1, 1 }; }\n";
	const auto getMask = [&](const TVector3& facing)
	{
		AnimatedBuilding& building = CreateBuilding(file, facing);
		const ATerrainFootprintObstructionData* mask = jpog::test::BuildingAccess::LoadMask(building);
		REQUIRE(mask != nullptr);
		std::string cells;
		for (int z = 0; z < building.GetUIFootPrintY() * 2; ++z)
		{
			for (int x = 0; x < building.GetUIFootPrintX() * 2; ++x)
				cells += mask->m_aucObstructed[x][z] ? 'X' : '.';
			cells += '|';
		}
		return cells;
	};
	footprint = "FootprintX = 2; FootprintY = 1;";
	SUBCASE("-Z")
	{
		CHECK(getMask(TVector3(0.0f, 0.0f, -1.0f)) == "..XX|X...|");
	}
	SUBCASE("+Z")
	{
		CHECK(getMask(TVector3(0.0f, 0.0f, 1.0f)) == "...X|XX..|");
	}
	SUBCASE("+X")
	{
		CHECK(getMask(TVector3(1.0f, 0.0f, 0.0f)) == "X.|..|.X|.X|");
	}
	SUBCASE("-X")
	{
		CHECK(getMask(TVector3(-1.0f, 0.0f, 0.0f)) == "X.|X.|..|.X|");
	}
}

TEST_CASE_FIXTURE(Fixture, "AUnitBuilding: where its exits are")
{
	const std::string file = "Building { NumExits = 1; Exit[0] { Type = SafariRest; PosX = 4; PosY = 0; } }\n";
	// From the middle, (4 + 0.5 - 4 / 2, 0 + 0.5 - 2 / 2) blocks of 8: (20, -4), which turns with the building.
	const auto getExit = [&](const TVector3& facing, AUnitBuilding::FacingDirection direction)
	{
		AnimatedBuilding& building = CreateBuilding(file, facing);
		TVector2 position;
		building.DetermineRelativeRoadPosition(0, position, direction);
		building.AttachSafariPaths(direction);
		CHECK(building.GetRestPoint() == position);
		return position;
	};
	SUBCASE("-Z")
	{
		CHECK(getExit(TVector3(0.0f, 0.0f, -1.0f), AUnitBuilding::FACING_NEGATIVE_Z) == TVector2(30.0f, 16.0f));
	}
	SUBCASE("+X")
	{
		CHECK(getExit(TVector3(1.0f, 0.0f, 0.0f), AUnitBuilding::FACING_POSITIVE_X) == TVector2(14.0f, 40.0f));
	}
	SUBCASE("+Z")
	{
		CHECK(getExit(TVector3(0.0f, 0.0f, 1.0f), AUnitBuilding::FACING_POSITIVE_Z) == TVector2(-10.0f, 24.0f));
	}
	SUBCASE("-X")
	{
		CHECK(getExit(TVector3(-1.0f, 0.0f, 0.0f), AUnitBuilding::FACING_NEGATIVE_X) == TVector2(6.0f, 0.0f));
	}
}

TEST_CASE_FIXTURE(Interior, "AUnitBuilding: its networks")
{
	using Names = AInteriorNetworkNames;
	CHECK(building.GetMaxBuildings() == 2);
	CHECK(building.GetInteriorNetworkForType(Names::NETWORK_VISITORS) == &building.GetInteriorNetworkForIndex(1));
	CHECK(building.GetInteriorNetworkForType(Names::NETWORK_EXIT) == nullptr);
	ABuildingExit& exit = *building.GetBuildingExitForIndex(0);
	CHECK(exit.IsFlagInteriorOnly());
	CHECK(exit.IsFlagSnapToStart());
	CHECK(exit.DoesHaveAnyInteriorLinks());
	const AInteriorLink* link = exit.GetInteriorLinkForNetwork(building, Names::NETWORK_SPECIAL, 0);
	REQUIRE(link != nullptr);
	CHECK(link->m_iPath == 0);
	CHECK(exit.GetInteriorLinkForNetwork(building, Names::NETWORK_SPECIAL, 1) == nullptr);

	TVector3 position;
	TVector3 direction;
	REQUIRE(building.GetPathStartOrientation(Names::NETWORK_SPECIAL, 0, position, direction));
	CHECK(exit.GetPosition() == position);
	CHECK_FALSE(building.GetPathStartOrientation(Names::NETWORK_EXIT, 0, position, direction));
	TestUnit& unit = CreateWalker();
	CHECK_FALSE(building.UnitEnterBuildingNetwork(unit, Names::NETWORK_EXIT, 0));
	CHECK_FALSE(building.UnitEnterBuildingFromRoad(unit, Names::NETWORK_SPECIAL)); // it isn't on a road
}

TEST_CASE_FIXTURE(Interior, "ABuildingSteer: walking through a building")
{
	TestUnit& unit = CreateWalker();
	TestUnit& follower = CreateWalker();
	const auto enter = [&](TestUnit& walker)
	{ REQUIRE(building.UnitEnterBuildingNetwork(walker, AInteriorNetworkNames::NETWORK_SPECIAL, 0)); };
	const auto update = [&](TestUnit& walker, float time)
	{
		park.time.IncrementTime(time, true);
		if (IsInside(walker))
			walker.GetSteer().Update(time);
	};
	enter(unit);
	CHECK(IsInside(unit));
	auto& steer = static_cast<ABuildingSteer&>(unit.GetSteer());
	CHECK(&steer.GetBuilding() == &building);
	CHECK(steer.GetNetworkType() == AInteriorNetworkNames::NETWORK_SPECIAL);
	CHECK(unit.GetSteer().GetPosition() == building.GetBuildingExitForIndex(0)->GetPosition());
	CHECK(GetPath(0, 0).GetNumUsers(building) == 0); // it only stands there

	update(unit, 0.1f);
	CHECK(GetPath(0, 0).GetNumUsers(building) == 1);

	// The animation takes 2 seconds at a speed of 3.
	const float speed = std::max(steer.GetSpeedFromModifier(steer.GetSpeedModifier()), 0.0f);
	const float duration = 2.0f * 3.0f / (speed > 0.0f ? speed : 1.7f);
	update(unit, duration * 0.5f);
	CHECK(GetPath(0, 0).GetNumUsers(building) == 1);
	update(unit, duration * 0.55f);
	CHECK(GetPath(0, 0).GetNumUsers(building) == 0);
	CHECK(GetPath(0, 1).GetNumUsers(building) == 1);

	// The follower has to wait for it.
	enter(follower);
	update(follower, 0.1f);
	update(follower, duration * 1.1f);
	CHECK(GetPath(0, 0).GetNumUsers(building) == 1);
	CHECK(GetPath(0, 1).IsPathNumUsersFull(building));
	update(unit, duration);
	CHECK_FALSE(IsInside(unit)); // the exit has no road
	CHECK(GetPath(0, 1).GetNumUsers(building) == 0);
	update(follower, 0.1f);
	CHECK(GetPath(0, 0).GetNumUsers(building) == 0);
	CHECK(GetPath(0, 1).GetNumUsers(building) == 1);

	building.RemoveAllUnitsFromBuildingExempt(static_cast<AUnit::LeaveBuildingReason>(3),
	                                          AInteriorNetworkNames::NETWORK_SPECIAL);
	CHECK(IsInside(follower));
	building.RemoveAllUnitsFromBuildingNetwork(static_cast<AUnit::LeaveBuildingReason>(3),
	                                           AInteriorNetworkNames::NETWORK_SPECIAL);
	CHECK_FALSE(IsInside(follower));
	CHECK(GetPath(0, 1).GetNumUsers(building) == 0);
}

TEST_CASE_FIXTURE(Interior, "AUnitBuilding: saving")
{
	auto& other = static_cast<AUnitBuilding&>(*jpog::test::UnitManagerAccess::CreateEmptyUnit(*manager, "tower"));
	building.SetOverrideFlag(AUnitBuilding::OVERRIDE_PLAYER);
	building.SetBuildingClosed(true);
	building.GetCommonBuildingComponent()->SetHealth(60);
	const std::string text = jpog::test::CheckSaved<AUnit>(building, other);
	CHECK(text.find("BuildingClosed = 1;") != std::string::npos);
	CHECK(text.find("OverrideStatus = 1u;") != std::string::npos);
	CHECK(other.IsForcedClosed());
	CHECK(other.GetHealthRatio() == doctest::Approx(0.6f));
	CHECK(other.GetSteer().GetPosition() == TVector3(10.0f, 0.0f, 20.0f));
	CHECK(other.GetUIFootPrintX() == 4);
}

TEST_CASE("ACommonBuildingComponent: the original's saves")
{
	if (!jpog::test::OriginalPark::IsAvailable())
		return;
	VisitorPark park;
	TestBuilding building(park.units->GetUnitType("steg"), 0, 0, 1.0f);
	ACommonBuildingComponent component;
	component.Initialise(building, park.units->GetUnitType("steg")->GetProperties());
	CHECK(jpog::test::CheckOriginalSaves(
	          "ACommonBuildingComponent", [&](ASaveData& data) { component.Deserialise(data); },
	          [&](ASaveData& data) { component.Serialise(data); }) > 0);
}

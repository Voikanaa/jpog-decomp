#include "game/ALODRoadSteer.h"
#include "game/ARoadPoint.h"
#include "game/ARoadSegment.h"
#include "game/ASteerKinematics.h"
#include "game/RoadPark.h"
#include "game/SaveFixture.h"
#include "game/TestUnit.h"

#include <doctest/doctest.h>

using jpog::test::RoadPark;
using Toshi::TVector3;

namespace
{

constexpr float STEP = 0.1f;

// Units with the class TestUnit, which walk 8 units a second.
struct WalkerPark : RoadPark
{
	WalkerPark() : RoadPark("jpog_road_steer")
	{
		jpog::test::WriteUnit(folder, "walker.ini",
		                      "Unit { TClass = TestUnit; }\nUnitSpecific { UnitsAllowed = 20; }\n");
	}

	TestUnit& CreateWalker(float x, float z, int lod = 0)
	{
		const TVector3 position(x, 0.0f, z);
		AUnit* created = manager->CreateUnit("walker", position, TVector3(1.0f, 0.0f, 0.0f));
		REQUIRE(created);
		auto& unit = static_cast<TestUnit&>(*created);
		unit.m_oSteerTraits.m_fRadius = 0.5f;
		unit.m_oSteerTraits.m_fMass = 1.0f;
		unit.m_oSteerTraits.m_fMaxTurnRate = 1000.0f; // turns at once
		unit.m_oSteerTraits.m_fGoalToleranceSquared = 1.0f;
		unit.m_oSteerTraits.m_fMaxForce = 1000.0f;
		unit.m_oSteerTraits.m_fMaxSpeed = 8.0f;
		auto* steer = new ALODRoadSteer;
		REQUIRE(steer->Create(position, unit, lod));
		unit.SwitchToSteering(steer);
		REQUIRE(steer->SetPosition(position));
		return unit;
	}
};

// Until it has nothing to do or `seconds` are over; returns the time.
float Walk(ASteer& steer, float seconds)
{
	float time = 0.0f;
	for (; time < seconds && !steer.HasArrived(); time += STEP)
		steer.Update(STEP);
	return time;
}

} // namespace

TEST_SUITE("ALODRoadSteer" * doctest::skip(JPOG_TEST_TERRAIN == 0))
{
	TEST_CASE("walking until the next junction")
	{
		WalkerPark park;
		park.Build(4.0f, 4.0f, 4.0f, 60.0f);
		park.Build(4.0f, 28.0f, 28.0f, 28.0f);
		int lod = 0;
		SUBCASE("close to the camera")
		{
		}
		SUBCASE("far away")
		{
			lod = 1;
		}
		ASteer& steer = park.CreateWalker(5.0f, 5.0f, lod).GetSteer();
		CHECK(steer.GetPosition().x == 4.0f); // on the road
		CHECK(steer.GetPosition().z == 4.0f);
		CHECK(steer.GetCurrentRoadPoint() == park.At(4, 4));
		CHECK_FALSE(steer.GetNextRoadPoint());
		CHECK_FALSE(steer.GetCurrentRoadSegment());
		CHECK(steer.GetCollisionRadius() == 0.5f);

		CHECK(steer.Command_WanderPathfindingSpecific());
		CHECK_FALSE(steer.HasArrived());
		CHECK(steer.GetNextRoadPoint() == park.At(4, 12));
		const ARoadSegment* segment = park.At(4, 4)->GetSegmentForRoadPoint(park.At(4, 12));
		CHECK(steer.GetCurrentRoadSegment() == segment);
		CHECK(steer.IsOnRoadSegment(*segment));
		CHECK(segment->GetUserCount() == 1);

		const float time = Walk(steer, 10.0f); // three segments of 8 at 8 a second
		CHECK(time > 2.0f);
		CHECK(time < 4.0f);
		CHECK(steer.HasArrived());
		CHECK(steer.GetCurrentRoadPoint() == park.At(4, 28));
		CHECK(segment->GetUserCount() == 0);
		// Up to 2 to the side (a random part), and it arrives within 1 of that place.
		CHECK((steer.GetPosition() - TVector3(4.0f, 0.0f, 28.0f)).MagnitudeSq() < 5.0f);

		CHECK(steer.Command_SetTargetRoadSegment(*park.At(4, 28)->GetSegmentForRoadPoint(park.At(12, 28))));
		Walk(steer, 1.5f);
		CHECK(steer.GetNextRoadPoint() == park.At(20, 28));
		CHECK(steer.Command_DisconnectFromRoadNetwork());
		CHECK_FALSE(steer.Command_DisconnectFromRoadNetwork());
		CHECK_FALSE(steer.GetCurrentRoadPoint());
		CHECK_FALSE(steer.Command_WanderPathfindingSpecific());
		CHECK(park.At(12, 28)->GetSegmentForRoadPoint(park.At(20, 28))->IsEmpty());

		CHECK_FALSE(steer.Command_StandStill());
		CHECK_FALSE(steer.Command_SetTargetPoint(TVector3::VEC_ZERO, nullptr));
	}

	TEST_CASE("the way to a building")
	{
		WalkerPark park;
		park.Build(4.0f, 4.0f, 4.0f, 60.0f);
		park.Build(4.0f, 28.0f, 12.0f, 28.0f);
		AnimatedBuilding& building = park.CreateBuilding(
		    "Building { Capacity = 3; NumExits = 1; Exit[0] { PosX = 4; PosY = 0; }\nNumComponents = 1;\n"
		    "Component[0] { Type = AVisWasteComponent; }\nNumInteriorNetworks = 1;\n"
		    "Network[0] { Name = vis; NumPaths = 1; Path[0] { FromExit = 0; Invisible = 1; } } }\n",
		    TVector3(0.0f, 0.0f, 1.0f), TVector3(40.0f, 0.0f, 24.0f));
		TestUnit& walker = park.CreateWalker(4.0f, 4.0f);
		ASteer& steer = walker.GetSteer();
		CHECK_FALSE(steer.GetTargetedUnit());
		REQUIRE(steer.Command_SetTargetBuilding(building, AInteriorNetworkNames::NETWORK_VISITORS));
		CHECK(steer.GetTargetedUnit() == &building);

		SUBCASE("it passes the junction")
		{
			Walk(steer, 20.0f);
			CHECK(steer.HasArrived());
			CHECK(steer.GetCurrentRoadPoint() == park.At(20, 28));
			CHECK(steer.GetTargetedUnit() == &building);
			steer.ClearTarget();
			CHECK_FALSE(steer.GetTargetedUnit());
		}
		SUBCASE("the road goes away")
		{
			Walk(steer, 1.0f);
			CHECK_FALSE(steer.HasArrived());
			steer.RoadPointInvalidated(park.At(4, 60)); // not on its way
			CHECK_FALSE(steer.HasArrived());
			steer.RoadPointInvalidated(park.At(12, 28));
			CHECK(steer.HasArrived());
			CHECK(steer.GetCurrentRoadPoint());

			const ARoadSegment* segment = steer.GetCurrentRoadSegment();
			REQUIRE(segment);
			steer.RoadSegmentInvalidated(segment);
			CHECK_FALSE(steer.GetCurrentRoadSegment());
			CHECK(segment->GetUserCount() == 0);
			CHECK(steer.GetCurrentRoadPoint());
			steer.RoadPointInvalidated(steer.GetCurrentRoadPoint());
			CHECK_FALSE(steer.GetCurrentRoadPoint());
		}
		SUBCASE("too many units on the next piece")
		{
			ARoadSegment& segment = *park.At(4, 12)->GetSegmentForRoadPoint(park.At(4, 20));
			while (!segment.IsFull())
				segment.IncrementUserCount();
			Walk(steer, 5.0f);
			CHECK(steer.HasArrived());
			CHECK(steer.GetCurrentRoadPoint() == park.At(4, 12));
			CHECK_FALSE(steer.GetCurrentRoadSegment());
			CHECK_FALSE(steer.Command_SetTargetBuilding(building, AInteriorNetworkNames::NETWORK_VISITORS));
			CHECK_FALSE(steer.GetTargetedUnit());
		}
		SUBCASE("saved on the way")
		{
			Walk(steer, 1.5f);
			const TVector3 position = steer.GetPosition();
			const ARoadPoint* next = steer.GetNextRoadPoint();
			REQUIRE(next);
			const jpog::test::TemporaryFolder folder("jpog_save_road_steer");
			jpog::test::SaveText(folder, [&](ASaveData& data) { CHECK(steer.Serialise(data, walker, 0)); });
			ALODRoadSteer loaded;
			jpog::test::LoadText(folder, [&](ASaveData& data) { CHECK(loaded.Deserialise(data, walker, 0)); });
			CHECK((loaded.GetPosition() - position).Magnitude() < 0.01f);
			CHECK(loaded.GetCurrentRoadPoint() == steer.GetCurrentRoadPoint());
			CHECK(loaded.GetNextRoadPoint() == next);
			CHECK(loaded.GetCurrentRoadSegment()->GetUserCount() == 2);
			CHECK(loaded.GetTargetedUnit() == &building);
			Walk(loaded, 20.0f);
			CHECK(loaded.GetCurrentRoadPoint() == park.At(20, 28));
		}
	}

	TEST_CASE("turning back")
	{
		WalkerPark park;
		park.Build(4.0f, 4.0f, 60.0f, 4.0f);
		ASteer& steer = park.CreateWalker(28.0f, 4.0f).GetSteer();
		REQUIRE(steer.Command_SetTargetRoadSegment(*park.At(28, 4)->GetSegmentForRoadPoint(park.At(36, 4))));
		TestUnit& behind = park.CreateWalker(20.0f, 4.0f);
		steer.Command_SetAvoidUnit(behind, 10.0f, false);
		CHECK(steer.GetNextRoadPoint() == park.At(36, 4));
		TestUnit& ahead = park.CreateWalker(44.0f, 4.0f);
		CHECK_FALSE(steer.Command_SetAvoidUnit(ahead, 10.0f, false));
		CHECK(steer.GetCurrentRoadPoint() == park.At(36, 4));
		CHECK(steer.GetNextRoadPoint() == park.At(28, 4));
		Walk(steer, 2.0f);
		CHECK(steer.GetPosition().x < 28.0f);
	}

	TEST_CASE("the staff doesn't fill the roads")
	{
		WalkerPark park;
		park.Build(4.0f, 4.0f, 28.0f, 4.0f);
		TestUnit& worker = park.CreateWalker(4.0f, 4.0f);
		worker.SetFlag(AUnit::FLAG_STAFF);
		CHECK(worker.GetSteer().Command_WanderPathfindingSpecific());
		CHECK(worker.GetSteer().GetCurrentRoadSegment()->GetUserCount() == 0);
	}

	TEST_CASE("further away it moves in a simpler way")
	{
		WalkerPark park;
		park.Build(4.0f, 4.0f, 60.0f, 4.0f);
		ASteer& steer = park.CreateWalker(4.0f, 4.0f).GetSteer();
		CHECK(steer.Command_WanderPathfindingSpecific());
		Walk(steer, 0.5f);
		const ASteerKinematics* before = steer.GetSteerKinematics();
		steer.SetLOD(0, 0);
		CHECK(steer.GetSteerKinematics() == before);
		steer.SetLOD(0, 3); // as 1
		CHECK(steer.GetSteerKinematics()->IsA(ASteerKinematicsSimple2D::m_sClass));
		Walk(steer, 20.0f);
		CHECK(steer.GetCurrentRoadPoint()); // no junction: it walks up and down
	}
}

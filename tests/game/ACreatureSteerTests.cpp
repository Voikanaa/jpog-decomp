#include "game/ACreatureSteer.h"
#include "game/AFlock.h"
#include "game/ASteerLines.h"
#include "game/ASteerTraits.h"
#include "game/SaveFixture.h"
#include "game/TestParkManagers.h"
#include "game/TestTerrain.h"
#include "game/TestVisibleUnit.h"
#include "toshi/kernel/math/TMath.h"

#include <cmath>
#include <doctest/doctest.h>
#include <memory>

using jpog::test::ParkManagerAccess;
using Toshi::TMath;
using Toshi::TVector2;
using Toshi::TVector3;

struct jpog::test::CreatureSteerAccess
{
	static TVector3& Position(ACreatureSteer& steer) { return steer.m_oPosition; }
	static TVector3& LastPosition(ACreatureSteer& steer) { return steer.m_oLastPosition; }
	static bool SetTimeQuantum(ACreatureSteer& steer, float& time, float& step)
	{
		return steer.SetTimeQuantum(time, step);
	}
	static bool IsConnected(ACreatureSteer& steer, int startX, int startZ, int endX, int endZ)
	{
		return steer.BresCheckConnected(startX, startZ, endX, endZ);
	}
	static bool IsObstructed(ACreatureSteer& steer, int startX, int startZ, int endX, int endZ, int& x, int& z)
	{
		return steer.IsPathObstructed(*ASteerManager::GetSteerManager(), startX, startZ, endX, endZ, x, z);
	}
	static TVector2 Interpolate(ACreatureSteer& steer, const TVector2& from, const TVector2& to, float part)
	{
		TVector2 result;
		steer.InterpolateDir(result, from, to, part);
		return result;
	}
	static void TreeImpulses(ACreatureSteer& steer, float& turn, float& weight)
	{
		steer.ComputeTreeImpulses(turn, weight, 0.0f);
	}
	static void FieldImpulses(ACreatureSteer& steer, float& turn, float& weight)
	{
		steer.ComputeFieldImpulses(turn, weight, 0.25f);
	}
	static void SoftAvoid(ACreatureSteer& steer, float time, float& turn, float& weight)
	{
		steer.SoftAvoidAsSphere(*ASteerManager::GetSteerManager(), 0.0f, time, turn, weight);
	}
	static void SetTraits(ACreatureSteer& steer, const ASteerTraits& traits) { steer.m_pTraits = &traits; }
	static bool HasPath(ACreatureSteer& steer) { return !steer.m_oPath.IsEmpty(); }
};

using Access = jpog::test::CreatureSteerAccess;

namespace
{

constexpr float STEP = 0.1f;

// An island of 32x32 cells of 4x4, where units walk 8 units a second. Buildings have blocks of 2x2 cells.
struct Savanna : jpog::test::VisiblePark
{
	Savanna()
	    : VisiblePark("Unit { TClass = TestVisibleUnit; }\nUnitSpecific { UnitsAllowed = 20; }\n"
	                  "Animations { Model = raptor; }\n"),
	      terrain(8), steering(std::make_unique<ASteerManager>())
	{
		ParkManagerAccess::SetTerrain(&terrain.Get());
		ParkManagerAccess::SetSteerManager(steering.get());
		REQUIRE(steering->OnCreate());
		REQUIRE(steering->Initialise());
		traits.m_fRadius = 1.0f;
		traits.m_fHalfRadius = 2.0f;
		traits.m_fMass = 1.0f;
		traits.m_fMaxTurnRate = 6.0f;
		traits.m_fGoalToleranceSquared = 1.0f;
		traits.m_fArrival = 4.0f;
		traits.m_fMaxForce = 100.0f;
		traits.m_fMaxSpeed = 8.0f;
		traits.m_fAcceleration = 20.0f;
		traits.m_fDeceleration = 20.0f;
	}
	~Savanna()
	{
		manager->DestroyAllUnits(); // they give their ways back
		ParkManagerAccess::SetSteerManager(nullptr);
		steering.reset();
		ParkManagerAccess::SetTerrain(nullptr);
		jpog::test::g_aGrownTrees.clear();
		jpog::test::g_aShakenTrees.clear();
	}

	void Build(unsigned int blockX, unsigned int blockZ)
	{
		terrain.Get().SetUIFlags(blockX * 8, blockZ * 8, ASimJPTerrain::s_uiBuilding);
	}
	ACreatureSteer& Place(float x, float z, const TVector3& facing = TVector3(1.0f, 0.0f, 0.0f))
	{
		const TVector3 position(x, 0.0f, z);
		TestVisibleUnit& unit = Create(position, facing);
		const_cast<ASteerTraits&>(*unit.GetUnitSteerTraits()) = traits;
		auto* steer = new ACreatureSteer;
		REQUIRE(steer->Create(position, unit, 0));
		steer->SetFacing(facing);
		unit.SwitchToSteering(steer);
		return *steer;
	}
	// So that others find it by its place.
	void Hash(ASteer& steer)
	{
		manager->ForceHashUnitRelease(steer.GetParentUnit());
		manager->ForceHashUnit(steer.GetParentUnit());
	}

	ParkManagerAccess park;
	jpog::test::TestTerrain terrain;
	std::unique_ptr<ASteerManager> steering;
	ASteerTraits traits;
};

// Until it has arrived or `seconds` are over; returns the time.
float Walk(ASteer& steer, float seconds)
{
	float time = 0.0f;
	for (; time < seconds && !steer.HasArrived(); time += STEP)
		steer.Update(STEP);
	return time;
}

} // namespace

TEST_SUITE("ACreatureSteer" * doctest::skip(JPOG_TEST_TERRAIN == 0))
{
	TEST_CASE("a new steer stands still")
	{
		Savanna savanna;
		ACreatureSteer& steer = savanna.Place(40.0f, 40.0f);
		CHECK(steer.HasArrived());
		CHECK(steer.GetPosition().x == 40.0f);
		CHECK(steer.GetFacingDir().x == 1.0f);
		CHECK(steer.GetSpeed() == 0.0f);
		CHECK(steer.GetRadius() == 1.0f);
		CHECK(steer.GetMaxSpeed() == 8.0f);
		CHECK(steer.GetSpeedFromModifier(0.5f) == 4.0f);
		CHECK(static_cast<ASteer&>(steer).IsAvoidanceSteer());
		CHECK_FALSE(steer.GetSteerStuck());
		CHECK(steer.Update(STEP));
		CHECK(steer.GetPosition().x == 40.0f);
		steer.SetVehicleType(static_cast<ASteer::ASteerType>(1));
		CHECK(steer.GetRadius() == 3.0f);

		steer.SetSpeed(4.0f);
		CHECK(steer.GetVelocity().x == 4.0f);
		TVector3 later;
		steer.PredictFuturePosition(0.5f, later);
		CHECK(later.x == 42.0f);
		steer.SetAngularSpeed(3.0f);
		CHECK(steer.GetAngularVelocity() == 0.0f);
	}

	TEST_CASE("the time of a tick in steps")
	{
		Savanna savanna;
		ACreatureSteer& steer = savanna.Place(40.0f, 40.0f);
		constexpr float FRAME = 1.0f / 30.0f;
		float time = 0.05f; // more than one step but less than two: two halves
		float step = 0.0f;
		CHECK(Access::SetTimeQuantum(steer, time, step));
		CHECK(step == 0.025f);
		CHECK(Access::SetTimeQuantum(steer, time, step));
		CHECK(step == 0.025f);
		CHECK_FALSE(Access::SetTimeQuantum(steer, time, step));
		CHECK(step == 0.0f);
		time = 0.1f;
		CHECK(Access::SetTimeQuantum(steer, time, step));
		CHECK(step == FRAME);
	}

	TEST_CASE("walks to a point")
	{
		Savanna savanna;
		ACreatureSteer& steer = savanna.Place(40.0f, 40.0f, TVector3(0.0f, 0.0f, -1.0f));
		const TVector3 target(80.0f, 0.0f, 60.0f);
		REQUIRE(steer.Command_SetTargetPoint(target, nullptr));
		CHECK_FALSE(steer.HasArrived());
		CHECK(steer.GetTargetPosition().x == 80.0f);
		const float time = Walk(steer, 60.0f);
		CHECK(steer.HasArrived());
		CHECK(time > 44.0f / 8.0f); // the distance at full speed
		CHECK(time < 12.0f);
		CHECK((steer.GetPosition() - target).Magnitude() < 1.0f);
		steer.Update(STEP);
		CHECK(steer.GetSpeed() < 0.01f);

		CHECK(steer.Command_None());
		CHECK_FALSE(steer.Command_SeekRandomly());
		CHECK_FALSE(steer.Command_SeekDrive(0));
	}

	TEST_CASE("walks around a building")
	{
		Savanna savanna;
		for (unsigned int z = 5; z <= 8; ++z)
			savanna.Build(7, z); // x from 56 to 64, z from 40 to 72
		REQUIRE(savanna.steering->Initialise());
		ACreatureSteer& steer = savanna.Place(44.0f, 56.0f);
		CHECK_FALSE(steer.Command_SetTargetPoint(TVector3(60.0f, 0.0f, 50.0f), nullptr)); // inside
		const TVector3 target(80.0f, 0.0f, 56.0f);
		REQUIRE(steer.Command_SetTargetPoint(target, nullptr));
		bool isOutside = true;
		for (int i = 0; i < 400 && !steer.HasArrived(); ++i)
		{
			steer.Update(STEP);
			const TVector3 position = steer.GetPosition();
			if (position.x > 56.0f && position.x < 64.0f && position.z > 40.0f && position.z < 72.0f)
				isOutside = false;
		}
		CHECK(isOutside);
		CHECK(steer.HasArrived());
		CHECK((steer.GetPosition() - target).Magnitude() < 1.0f);
	}

	TEST_CASE("other units forget their way")
	{
		Savanna savanna;
		ACreatureSteer& steer = savanna.Place(40.0f, 40.0f);
		REQUIRE(steer.Command_SetTargetPoint(TVector3(90.0f, 0.0f, 40.0f), nullptr));
		steer.Update(STEP);
		REQUIRE(Access::HasPath(steer));
		savanna.Hash(steer);
		ACreatureSteer::ClearCreaturePaths(TVector3(40.0f, 0.0f, 40.0f), 20.0f);
		CHECK_FALSE(Access::HasPath(steer));
	}

	TEST_CASE("turns to a direction")
	{
		Savanna savanna;
		ACreatureSteer& steer = savanna.Place(40.0f, 40.0f);
		REQUIRE(steer.Command_FaceDirection(TVector3(0.0f, 5.0f, -3.0f)));
		steer.Update(STEP);
		CHECK_FALSE(steer.HasArrived());
		Walk(steer, 10.0f);
		CHECK(steer.HasArrived());
		CHECK(steer.GetFacingDir().z < -std::cos(0.1f)); // up to 0.1 radians away
		CHECK(steer.GetPosition().x == doctest::Approx(40.0f).epsilon(0.01));
	}

	TEST_CASE("is pushed until it stands")
	{
		Savanna savanna;
		savanna.traits.m_fMaxForce = 0.0f; // or it would accelerate at the same time
		ACreatureSteer& steer = savanna.Place(40.0f, 40.0f);
		REQUIRE(steer.Command_SetPushed(TVector3(0.0f, 7.0f, 4.0f), -8.0f));
		CHECK(steer.GetSpeed() == 4.0f);
		CHECK(steer.GetFacingDir().z == 1.0f);
		const float time = Walk(steer, 5.0f);
		CHECK(time == doctest::Approx(0.5f).epsilon(0.25));
		CHECK(steer.GetSpeed() == 0.0f);
		CHECK(steer.GetPosition().x == doctest::Approx(40.0f));
		CHECK(steer.GetPosition().z > 40.5f);
		CHECK(steer.GetPosition().z < 41.5f);
	}

	TEST_CASE("follows and flees from a unit")
	{
		Savanna savanna;
		savanna.traits.m_fGoalToleranceSquared = 9.0f; // they can't come closer than 2
		ACreatureSteer& prey = savanna.Place(70.0f, 60.0f);
		ACreatureSteer& hunter = savanna.Place(50.0f, 60.0f);
		REQUIRE(hunter.Command_SetTargetUnit(prey.GetParentUnit(), false, false, false));
		hunter.Update(STEP);
		CHECK_FALSE(hunter.HasArrived());
		// Arrival is measured to where the prey was, as in the original.
		Walk(hunter, 20.0f);
		CHECK(hunter.HasArrived());
		CHECK((hunter.GetPosition() - TVector3(70.0f, 0.0f, 60.0f)).Magnitude() < 3.0f);

		CHECK_FALSE(prey.Command_SetAvoidUnit(hunter.GetParentUnit(), -1.0f, false));
		REQUIRE(prey.Command_SetAvoidUnit(hunter.GetParentUnit(), 20.0f, false));
		Walk(prey, 60.0f);
		CHECK(prey.HasArrived());
		CHECK((prey.GetPosition() - hunter.GetPosition()).Magnitude() > 19.0f);

		savanna.manager->DestroyAllUnits();
	}

	TEST_CASE("units push each other away")
	{
		Savanna savanna;
		ACreatureSteer& light = savanna.Place(40.0f, 40.0f);
		ACreatureSteer& heavy = savanna.Place(41.0f, 40.0f);
		ASteerTraits heavyTraits = savanna.traits;
		heavyTraits.m_fMass = 3.0f;
		Access::SetTraits(heavy, heavyTraits);
		savanna.Hash(light);
		savanna.Hash(heavy);
		// They overlap by 1; the light one takes three quarters of that.
		TVector3 position(40.0f, 0.0f, 40.0f);
		light.SetPosition(position);
		position.Set(41.0f, 0.0f, 40.0f);
		heavy.SetPosition(position);
		light.Update(STEP);
		CHECK(light.GetPosition().x == doctest::Approx(39.25f));
		heavy.SetNoAvoidanceSteer(true);
		CHECK_FALSE(static_cast<ASteer&>(heavy).IsAvoidanceSteer());
		position.Set(40.0f, 0.0f, 40.0f);
		light.SetPosition(position);
		light.Update(STEP);
		CHECK(light.GetPosition().x == 40.0f);

		// Along the side of a long one: it is pushed out by all of the overlap.
		heavy.SetNoAvoidanceSteer(false);
		heavy.SetVehicleType(static_cast<ASteer::ASteerType>(1));
		position.Set(40.0f, 0.0f, 41.5f);
		light.SetPosition(position);
		light.Update(STEP);
		CHECK(light.GetPosition().x == doctest::Approx(40.0f));
		CHECK(light.GetPosition().z == doctest::Approx(42.0f));
	}

	TEST_CASE("sides where something is")
	{
		Savanna savanna;
		ACreatureSteer& steer = savanna.Place(40.0f, 40.0f);
		unsigned char flags = 0;
		TVector2 push(-1.0f, -2.0f);
		steer.ObjectObstructedPush(flags, 0x02, push);
		CHECK(flags == 0x20);
		CHECK(push.x == 0.0f);
		CHECK(push.y == -2.0f);
		steer.ObjectObstructedPush(flags, 0x80, push);
		CHECK(flags == 0xA0);
		CHECK(push.y == 0.0f);
		push.Set(1.0f, 1.0f);
		steer.ObjectObstructedPush(flags, 0xFF, push);
		CHECK(push.x == 1.0f);
	}

	TEST_CASE("a circle moves along lines")
	{
		const auto move = [](const ASteerLine* lines, int count, int horizontal, TVector2 from, TVector2 to)
		{
			jpog::MoveAlongLines(from, to, lines, count, horizontal, 2.0f, 2);
			return from;
		};
		const ASteerLine wall[] = {{TVector2(0.0f, 10.0f), TVector2(20.0f, 10.0f), false}};
		TVector2 end = move(wall, 1, 1, TVector2(5.0f, 5.0f), TVector2(9.0f, 7.0f)); // before the wall
		CHECK(end.x == 9.0f);
		CHECK(end.y == 7.0f);
		end = move(wall, 1, 1, TVector2(5.0f, 5.0f), TVector2(11.0f, 11.0f)); // slides
		CHECK(end.x == doctest::Approx(11.0f));
		CHECK(end.y == doctest::Approx(8.0f));
		end = move(wall, 1, 1, TVector2(5.0f, 15.0f), TVector2(5.0f, 9.0f)); // from the other side
		CHECK(end.y == doctest::Approx(12.0f));
		end = move(wall, 1, 1, TVector2(5.0f, 9.0f), TVector2(6.0f, 9.0f)); // is in the wall already
		CHECK(end.x == doctest::Approx(6.0f));
		CHECK(end.y == doctest::Approx(8.0f));
		end = move(wall, 1, 1, TVector2(5.0f, 5.0f), TVector2(5.005f, 5.0f)); // too short
		CHECK(end.x == 5.0f);

		// The corner of two walls holds it.
		const ASteerLine corner[] = {{TVector2(0.0f, 10.0f), TVector2(20.0f, 10.0f), false},
		                             {TVector2(20.0f, 0.0f), TVector2(20.0f, 10.0f), false}};
		end = move(corner, 2, 1, TVector2(15.0f, 5.0f), TVector2(25.0f, 14.0f));
		CHECK(end.x == doctest::Approx(18.0f));
		CHECK(end.y == doctest::Approx(7.7f)); // where it has touched the first one

		// Straight at a point it stops in front of it.
		const ASteerLine point[] = {{TVector2(10.0f, 10.0f), TVector2(10.0f, 10.0f), true}};
		end = move(point, 1, 1, TVector2(10.0f, 5.0f), TVector2(10.0f, 15.0f));
		CHECK(end.x == doctest::Approx(10.0f));
		CHECK(end.y == doctest::Approx(8.0f));
	}

	TEST_CASE("stays out of buildings without a way")
	{
		Savanna savanna;
		savanna.traits.m_fMaxForce = 0.0f;
		savanna.Build(7, 5);
		REQUIRE(savanna.steering->Initialise());
		ACreatureSteer& steer = savanna.Place(50.0f, 44.0f);
		REQUIRE(steer.Command_SetPushed(TVector3(20.0f, 0.0f, 0.0f), 0.0f));
		for (int i = 0; i < 20; ++i)
			steer.Update(STEP);
		CHECK(steer.GetPosition().x == doctest::Approx(55.0f).epsilon(0.001)); // the wall minus its radius

		ACreatureSteer& ghost = savanna.Place(50.0f, 47.0f); // past the other one
		ghost.SetNoAvoidanceWorld(true);
		REQUIRE(ghost.Command_SetPushed(TVector3(20.0f, 0.0f, 0.0f), 0.0f));
		for (int i = 0; i < 10; ++i)
			ghost.Update(STEP);
		CHECK(ghost.GetPosition().x == doctest::Approx(70.0f));
	}

	TEST_CASE("lines between cells")
	{
		Savanna savanna;
		savanna.Build(5, 5); // the cells 10 and 11
		REQUIRE(savanna.steering->Initialise());
		ACreatureSteer& steer = savanna.Place(60.0f, 60.0f);
		CHECK(Access::IsConnected(steer, 5, 5, 20, 6));
		CHECK(Access::IsConnected(steer, 8, 5, 8, 20));
		CHECK_FALSE(Access::IsConnected(steer, 5, 10, 20, 10));
		CHECK_FALSE(Access::IsConnected(steer, 11, 20, 11, 5));
		int x = 0;
		int z = 0;
		CHECK_FALSE(Access::IsObstructed(steer, 5, 5, 20, 5, x, z));
		CHECK(x == 21); // one further
		CHECK(Access::IsObstructed(steer, 5, 10, 20, 10, x, z));
		CHECK(x == 9);
		CHECK(z == 10);
		CHECK(Access::IsObstructed(steer, 10, 20, 10, 5, x, z));
		CHECK(z == 12);
	}

	TEST_CASE("turns a part of an angle")
	{
		Savanna savanna;
		ACreatureSteer& steer = savanna.Place(40.0f, 40.0f);
		const TVector2 east(1.0f, 0.0f);
		const TVector2 south(0.0f, 1.0f);
		const TVector2 half = Access::Interpolate(steer, east, south, 0.5f);
		CHECK(half.x == doctest::Approx(0.70711f));
		CHECK(half.y == doctest::Approx(0.70711f));
		const TVector2 back = Access::Interpolate(steer, south, east, 2.0f); // not further than there
		CHECK(back.x == doctest::Approx(1.0f));
		CHECK(Access::Interpolate(steer, east, east, 0.5f).x == 1.0f);
	}

	TEST_CASE("walks past trees")
	{
		Savanna savanna;
		ACreatureSteer& steer = savanna.Place(40.0f, 40.0f);
		float turn = 1.0f;
		float weight = 1.0f;
		Access::TreeImpulses(steer, turn, weight);
		CHECK(turn == 0.0f);
		CHECK(weight == 0.0f);

		// It stands, so it looks as far as its radius. The tree is a bit to the side of positive z.
		jpog::test::g_aGrownTrees = {TVector3(40.8f, 0.0f, 40.2f), TVector3(39.2f, 0.0f, 40.0f)};
		Access::TreeImpulses(steer, turn, weight);
		CHECK(weight == doctest::Approx(1.0f - 0.68f / 1.75f)); // (1 + 2 * 0.5 * 0.5 + 0.25)
		// Past the tree at 1.5 to negative z: the direction (0.8, -1.3).
		const float expected = std::atan2(1.3f, 0.8f) / TMath::PI * weight;
		CHECK(std::fabs(turn) == doctest::Approx(expected));

		// Heavy ones shake them.
		savanna.terrain.Get().SetUIFlags(40, 40, ASimJPTerrain::s_uiModernTree);
		jpog::test::g_aGrownTrees.clear();
		savanna.traits.m_fMass = 1000.0f;
		savanna.traits.m_fMaxForce = 100000.0f;
		ACreatureSteer& heavy = savanna.Place(42.0f, 44.0f);
		REQUIRE(heavy.Command_SetTargetPoint(TVector3(90.0f, 0.0f, 44.0f), nullptr));
		heavy.Update(STEP);
		REQUIRE(jpog::test::g_aShakenTrees.size() == 1);
		CHECK(jpog::test::g_aShakenTrees[0] == doctest::Approx(0.08f)); // 8 * 0.25 * 0.04
	}

	TEST_CASE("impulses of the land and of units")
	{
		Savanna savanna;
		REQUIRE(savanna.steering->Initialise());
		ACreatureSteer& steer = savanna.Place(60.0f, 60.0f);
		float turn = 0.0f;
		float weight = 0.0f;
		Access::FieldImpulses(steer, turn, weight); // the same on all sides
		CHECK(turn == 0.25f);
		CHECK(weight == 0.05f);

		turn = 0.0f;
		Access::SoftAvoid(steer, 1.0f, turn, weight); // nobody is there
		CHECK(turn == 0.0f);
		CHECK(weight == 0.0f);
		ACreatureSteer& other = savanna.Place(61.5f, 60.5f);
		ACreatureSteerInfluence influence = {&other, 1.0f, 1.0f, 1.0f};
		steer.AvoidOtherObject(savanna.steering.get(), &other, 1.0f, influence);
		CHECK(influence.m_pSteer == nullptr); // the movement away isn't tiny
		CHECK(influence.m_fWeight == 0.0f);
	}

	TEST_CASE("walks to random places")
	{
		Savanna savanna;
		REQUIRE(savanna.steering->Initialise());
		ACreatureSteer& steer = savanna.Place(60.0f, 60.0f);
		REQUIRE(steer.Command_WanderPathfindingSpecific());
		const TVector3 target = steer.GetTargetPosition();
		CHECK_FALSE(steer.HasArrived());
		Walk(steer, 60.0f);
		CHECK(steer.HasArrived());
		CHECK((steer.GetPosition() - target).Magnitude() < 1.0f);

		if (steer.Command_WanderLines())
		{
			const float distance = (steer.GetTargetPosition() - steer.GetPosition()).Magnitude();
			CHECK(distance > 11.9f);
			CHECK(distance < 20.1f);
		}
	}

	TEST_CASE("saves its place, and continues for another steer")
	{
		Savanna savanna;
		ACreatureSteer& steer = savanna.Place(40.0f, 48.0f, TVector3(0.0f, 0.0f, -1.0f));
		AUnit& unit = steer.GetParentUnit();
		const std::string text =
		    jpog::test::SaveText(savanna.folder, [&](ASaveData& data) { steer.Serialise(data, unit, 0); });
		CHECK(text.find("Pos") != std::string::npos);
		ACreatureSteer loaded;
		jpog::test::LoadText(savanna.folder, [&](ASaveData& data) { CHECK(loaded.Deserialise(data, unit, 0)); });
		CHECK(loaded.GetPosition().z == 48.0f);
		CHECK(loaded.GetFacingDir().z == -1.0f);

		steer.SetSpeed(3.0f);
		ACreatureSteer next;
		REQUIRE(next.Create(steer, 0));
		CHECK(next.GetPosition().x == 40.0f);
		CHECK(next.GetSpeed() == 3.0f);
		CHECK(next.GetTraits().m_fMaxSpeed == 8.0f);
	}
}

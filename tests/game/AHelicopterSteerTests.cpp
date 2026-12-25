#include "game/ABalloonSteer.h"
#include "game/AConstants.h"
#include "game/AHelicopterSteer.h"
#include "game/AStationarySteer.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitHelicopter.h"
#include "game/BuildingFixture.h"
#include "game/OriginalSaves.h"
#include "game/TestParkState.h"
#include "game/TestTerrain.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <cmath>
#include <doctest/doctest.h>
#include <functional>

using jpog::test::ParkManagerAccess;
using Toshi::TClass;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TVector2;
using Toshi::TVector3;

class TestHelicopter : public AUnitHelicopterCommon
{
public:
	TestHelicopter() { m_uiFlags |= FLAG_HELICOPTER; }

	TClass& GetClass() const override;
	AFlock* GetFlock() const override { return nullptr; }
	void SetFlock(AFlock*) override {}
	bool UserHasControl() const override { return m_bUserControl; }
	bool AssignTask(const AServiceTarget*) override { return false; }
	bool IsIdle() const override { return false; }
	void CmdReturnToDepot(bool) override {}

	static TClass m_sClass;
	bool m_bUserControl = false;

protected:
	TClass& GetSteerClass() const override { return AHelicopterSteer::m_sClass; }
	void LoadINX() override {}

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_DEFINE_CLASS(TestHelicopter, AUnitStaff)

class TestBalloon : public TestHelicopter
{
public:
	TClass& GetClass() const override;
	static TClass m_sClass;

protected:
	TClass& GetSteerClass() const override { return ABalloonSteer::m_sClass; }

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_DEFINE_CLASS(TestBalloon, TestHelicopter)

struct jpog::test::AirSteerAccess
{
	static float GetTimeToCollision(AHelicopterSteer& steer, const TVector3& velocity, const TVector3& other,
	                                const TVector3& otherVelocity)
	{
		return steer.FindCollision(TVector3::VEC_ZERO, velocity, 1.0f, other, otherVelocity, 2.0f);
	}
	static bool AvoidSphere(AHelicopterSteer& steer, const TVector3& centre)
	{
		return steer.HardAvoidSphere(1.0f, centre, 2.0f);
	}
	static float AvoidCollision(AHelicopterSteer& steer, TVector3& direction)
	{
		steer.UpdateProxUnits(0.0f, true);
		return steer.CalcCollisionAvoid(direction);
	}
	static int Priority(AHelicopterSteer& steer, AUnit& unit) { return steer.GetCollisionPriority(&unit); }
	static float Drag(AHelicopterSteer& steer, float speed) { return steer.CalcAirResistance(speed, 0.5f, 3.0f); }
	static TVector3 Drag(AHelicopterSteer& steer, const TVector3& velocity)
	{
		return steer.CalcAirResistance(velocity, 0.5f, 3.0f);
	}
	static TVector3 ToVehicle(AHelicopterSteer& steer, const TVector3& vector)
	{
		return steer.GetRelativeToVehicle(vector);
	}
	static TVector3 ToWorld(AHelicopterSteer& steer, const TVector3& vector)
	{
		return steer.GetRelativeToWorld(vector);
	}
	static void SetVelocity(AHelicopterSteer& steer, const TVector3& velocity) { steer.m_oVelocity = velocity; }
	static void SetHardCollisions(AHelicopterSteer& steer) { steer.SetHardCollisions(true); }
};

using Access = jpog::test::AirSteerAccess;

namespace
{

constexpr float STEP = 0.1f;
constexpr float CRUISE = -26.0f; // 22 above the ground, and half of the band of 8

// The ranger helicopter's values, over a flat island of 128x128.
struct Airfield : jpog::test::BuildingFixture
{
	Airfield() : BuildingFixture("jpog_helicopter_tests"), terrain(8)
	{
		ParkManagerAccess::SetTerrain(&terrain.Get());
		const std::string constants =
		    "FloatConstants { HelicopterTimeLandToIdle = 4; HelicopterTimeIdleToTakeoff = 2; }\n";
		folder.Write("Data/Constant.ini", jpog::test::Bytes(constants.begin(), constants.end()));
		AConstants::Initialise();
		for (const std::string name : {"rgrcopt.ini", "viscopt.ini", "other.ini", "balloon.ini"})
			jpog::test::WriteUnit(
			    folder, name.c_str(),
			    std::string("Unit { TClass = ") + (name == "balloon.ini" ? "TestBalloon" : "TestHelicopter") +
			        "; }\nAnimations { Model = tower; }\n"
			        "Traits { Mass = 6000.0; Radius = 12.0; Speed = 30.0; NHRate = 1.5; Arrival = 32.0; }\n"
			        "UnitSpecific { UnitsAllowed = 20; MaxForceForwards = 300000; MaxForceRight = 300000; "
			        "MaxForceUp = 50000; MaxForceDown = 50000; MaxAccelPosRot = 5; MaxAccelNegRot = 5; "
			        "RotationalDamping = 5; ElevateArrivalDistUp = 5; ElevateArrivalDistDown = 6; MaxSpeedUp = 15; "
			        "MaxSpeedDown = 15; CrossSectionalArea_Side = 800; CrossSectionalArea_Front = 150; "
			        "CrossSectionalArea_Top = 500; DragCoeff_Side = 1.2; DragCoeff_Front = 0.2; DragCoeff_Top = 0.9; "
			        "}\n");
	}
	~Airfield()
	{
		manager->DestroyAllUnits();
		jpog::test::g_fnGroundHeight = nullptr;
		ParkManagerAccess::SetTerrain(nullptr);
	}

	TestHelicopter& Create(const TVector3& position, const char* type = "rgrcopt",
	                       const TVector3& facing = TVector3(1.0f, 0.0f, 0.0f))
	{
		AUnit* unit = manager->CreateUnit(type, position, facing);
		REQUIRE(unit);
		return static_cast<TestHelicopter&>(*unit);
	}
	static AHelicopterSteer& Steer(TestHelicopter& unit) { return static_cast<AHelicopterSteer&>(unit.GetSteer()); }

	jpog::test::TestTerrain terrain;
};

// Until it has arrived or `seconds` are over; returns the time.
float Fly(ASteer& steer, float seconds, const std::function<void()>& check = [] {})
{
	float time = 0.0f;
	for (; time < seconds && !steer.HasArrived(); time += STEP)
	{
		steer.Update(STEP);
		check();
	}
	return time;
}

float GetGroundDistance(const TVector3& a, const TVector3& b)
{
	return TVector2(a.x - b.x, a.z - b.z).Magnitude();
}

} // namespace

TEST_SUITE("AHelicopterSteer" * doctest::skip(JPOG_TEST_TERRAIN == 0))
{
	TEST_CASE("flying to a place")
	{
		Airfield field;
		AHelicopterSteer& steer = field.Steer(field.Create(TVector3(20.0f, CRUISE, 64.0f)));
		CHECK(steer.GetSteerState() == AHelicopterSteer::STATE_USER_CONTROL);
		CHECK(steer.IsFlying());
		CHECK(steer.GetFlyingHeight(TVector3(20.0f, 0.0f, 20.0f)) == 26.0f);

		const TVector3 target(100.0f, 0.0f, 90.0f);
		steer.Command_FlyTo(target, 0.0f);
		CHECK(steer.GetSteerState() == AHelicopterSteer::STATE_FLY_TO_OFFSET_TARGET);
		CHECK_FALSE(steer.HasArrived());
		float maxSpeed = 0.0f;
		const float time = Fly(steer, 60.0f,
		                       [&]
		                       {
			                       maxSpeed = std::max(maxSpeed, steer.GetSpeed());
			                       CHECK(steer.GetPosition().y == doctest::Approx(CRUISE).epsilon(0.05));
		                       });
		CHECK(steer.HasArrived());
		CHECK(time > 85.0f / 30.0f);
		CHECK(time < 30.0f);
		CHECK(maxSpeed > 15.0f);
		CHECK(maxSpeed < 30.1f);
		CHECK(GetGroundDistance(steer.GetPosition(), target) < 0.1f);
		// It looks to where it flew.
		CHECK(steer.GetFacingDir().x > 0.8f);
		CHECK(steer.GetFacingDir().z > 0.1f);
		CHECK(steer.GetSwayModifier() == 1.0f);

		// Not further than the map.
		steer.Command_FlyTo(TVector3(500.0f, 0.0f, 64.0f), 0.0f);
		Fly(steer, 60.0f);
		CHECK(steer.HasArrived());
		CHECK(steer.GetPosition().x == doctest::Approx(127.9f).epsilon(0.001));
	}

	TEST_CASE("over hills and back to the flight height")
	{
		Airfield field;
		jpog::test::g_fnGroundHeight = [](float x, float) { return x > 60.0f ? 10.0f : 0.0f; };
		AHelicopterSteer& steer = field.Steer(field.Create(TVector3(20.0f, -5.0f, 64.0f)));
		steer.Command_FlyTo(TVector3(100.0f, 0.0f, 64.0f), 0.0f);
		CHECK(steer.GetSteerState() == AHelicopterSteer::STATE_FLY_TO_FLIGHT_HEIGHT);
		Fly(steer, 60.0f);
		CHECK(steer.HasArrived());
		CHECK(steer.GetPosition().y == doctest::Approx(-36.0f).epsilon(0.01));
		CHECK(steer.GetFlyingHeight(TVector3(100.0f, 0.0f, 64.0f)) == 36.0f);
		jpog::test::g_fnGroundHeight = [](float, float) { return 40.0f; };
		CHECK(steer.GetFlyingHeight(TVector3(100.0f, 0.0f, 64.0f)) == 50.0f); // the highest
	}

	TEST_CASE("landing on a building and taking off again")
	{
		Airfield field;
		TestHelicopter& helicopter = field.Create(TVector3(30.0f, CRUISE, 30.0f));
		AHelicopterSteer& steer = field.Steer(helicopter);
		// Higher than 0.5, the lowest that it flies.
		const TVector3 pad(80.0f, -4.0f, 80.0f);
		AnimatedBuilding& building = field.CreateBuilding("", TVector3(0.0f, 0.0f, 1.0f), pad);
		building.GetSteer().SetPosition(pad);
		building.GetSteer().SetFacing(TVector3(0.0f, 0.0f, 1.0f));
		steer.Command_Land(building);
		CHECK_FALSE(steer.GetTargetedUnit()); // only for units that it follows
		bool hasLanded = false;
		Fly(steer, 90.0f, [&] { hasLanded = hasLanded || steer.IsLanding(); });
		CHECK(hasLanded);
		REQUIRE(steer.HasArrived());
		CHECK(steer.GetSteerState() == AHelicopterSteer::STATE_LANDED);
		CHECK_FALSE(steer.IsFlying());
		CHECK(GetGroundDistance(steer.GetPosition(), pad) < 0.1f);
		CHECK(steer.GetPosition().y == doctest::Approx(-4.0f).epsilon(0.02));
		CHECK(steer.GetSpeed() == 0.0f);
		const TVector3 facing = building.GetSteer().GetFacingDir();
		CHECK(facing.z > 0.95f);
		CHECK(TVector3::DotProduct(steer.GetFacingDir(), facing) > 0.95f);

		// The rotor stops in 4 seconds.
		float yaw;
		float pitch;
		float roll;
		float rotor;
		steer.GetAestheticData(yaw, pitch, roll, rotor);
		const float before = rotor;
		CHECK(before > 0.9f);
		for (int i = 0; i < 10; ++i)
			steer.Update(STEP);
		steer.GetAestheticData(yaw, pitch, roll, rotor);
		CHECK(rotor == doctest::Approx(before - 0.25f));
		for (int i = 0; i < 40; ++i)
			steer.Update(STEP);
		steer.GetAestheticData(yaw, pitch, roll, rotor);
		CHECK(rotor == 0.0f);
		CHECK_FALSE(helicopter.IsHashing()); // others fly through it

		steer.Command_FlyTo(TVector3(30.0f, 0.0f, 80.0f), 0.0f);
		CHECK(steer.GetSteerState() == AHelicopterSteer::STATE_PRE_TAKEOFF);
		CHECK_FALSE(steer.IsFlying());
		for (int i = 0; i < 22; ++i)
			steer.Update(STEP);
		CHECK(steer.GetSteerState() == AHelicopterSteer::STATE_TAKEOFF);
		CHECK(steer.IsTakingOff());
		CHECK(steer.IsFlying());
		CHECK(GetGroundDistance(steer.GetPosition(), pad) < 0.1f);
		Fly(steer, 90.0f);
		CHECK(steer.HasArrived());
		CHECK_FALSE(steer.IsTakingOff());
		CHECK(GetGroundDistance(steer.GetPosition(), TVector3(30.0f, 0.0f, 80.0f)) < 0.1f);
	}

	TEST_CASE("following and circling around a unit")
	{
		Airfield field;
		AHelicopterSteer& steer = field.Steer(field.Create(TVector3(30.0f, CRUISE, 64.0f)));
		TestHelicopter& target = field.Create(TVector3(64.0f, -0.5f, 64.0f), "other");
		SUBCASE("beside it")
		{
			steer.Command_FlyTo(target, 20.0f, 0.0f);
			CHECK(steer.GetTargetedUnit() == &target);
			Fly(steer, 60.0f);
			CHECK(steer.HasArrived());
			CHECK(GetGroundDistance(steer.GetPosition(), target.GetSteer().GetPosition()) ==
			      doctest::Approx(20.0f).epsilon(0.05));
		}
		SUBCASE("around it")
		{
			// Further away than the 32 of its arrival, or it would be drawn to the target.
			steer.Command_FlyToStrafe(target, 45.0f, 0.0f, 25.0f, 60.0f);
			CHECK(steer.GetSteerState() == AHelicopterSteer::STATE_FLY_TO_TARGET_STRAFE);
			for (int i = 0; i < 100; ++i)
				steer.Update(STEP);
			bool sides[2][2] = {};
			for (int i = 0; i < 600; ++i)
			{
				steer.Update(STEP);
				const TVector3 position = steer.GetPosition();
				const float distance = GetGroundDistance(position, TVector3(64.0f, 0.0f, 64.0f));
				CHECK(distance > 25.0f);
				CHECK(distance < 60.0f);
				sides[position.x > 64.0f][position.z > 64.0f] = true;
			}
			CHECK(sides[0][0]);
			CHECK(sides[0][1]);
			CHECK(sides[1][0]);
			CHECK(sides[1][1]);
		}
		field.manager->DestroyUnit(&target);
		steer.Update(STEP);
		CHECK_FALSE(steer.GetTargetedUnit());
		CHECK(steer.GetSteerState() == AHelicopterSteer::STATE_NO_TARGET);
		CHECK(steer.HasArrived());
	}

	TEST_CASE("hovering")
	{
		Airfield field;
		AHelicopterSteer& steer = field.Steer(field.Create(TVector3(30.0f, CRUISE, 64.0f)));
		Access::SetVelocity(steer, TVector3(5.0f, 0.0f, 0.0f));
		steer.Command_Hover();
		CHECK(steer.HasArrived());
		CHECK(steer.GetSteerState() == AHelicopterSteer::STATE_HOVER);
		steer.Update(STEP);
		CHECK(steer.GetSpeed() == 0.0f);
		CHECK(steer.GetPosition().x == 30.0f);
	}

	TEST_CASE("under the player's control")
	{
		Airfield field;
		AHelicopterSteer& steer = field.Steer(field.Create(TVector3(30.0f, CRUISE, 64.0f)));
		steer.Command_SetUserControl();
		CHECK(steer.GetSteerState() == AHelicopterSteer::STATE_USER_CONTROL);
		for (int i = 0; i < 20; ++i)
		{
			steer.Command_Translate(TVector2(0.0f, 1.0f));
			steer.Update(STEP);
		}
		CHECK(steer.GetPosition().x > 45.0f);
		CHECK(steer.GetPosition().z == doctest::Approx(64.0f));
		CHECK(steer.GetVelocity().x > 15.0f);
		CHECK(steer.GetPosition().y <= -22.0f);
		CHECK(steer.GetPosition().y >= -30.0f);
		float yaw;
		float pitch;
		float roll;
		float rotor;
		steer.GetAestheticData(yaw, pitch, roll, rotor);
		CHECK(pitch > 0.5f);
		CHECK(roll == doctest::Approx(0.0f));
		steer.ResetOrientationAesthetics();
		steer.GetAestheticData(yaw, pitch, roll, rotor);
		CHECK(pitch == 0.0f);

		// The drag slows it down by speed * speed / 16 each second.
		for (int i = 0; i < 100; ++i)
			steer.Update(STEP);
		CHECK(steer.GetSpeed() < 1.6f);
		CHECK(steer.GetSpeed() > 1.4f);

		steer.StopMovement();
		steer.Command_Rotate(1.0f);
		const TVector3 facing = steer.GetFacingDir();
		steer.Update(STEP);
		CHECK(steer.GetFacingDir().z < facing.z); // positive turns x to negative z

		// Below the band it is lifted at once.
		TVector3 low(30.0f, -10.0f, 64.0f);
		steer.SetPosition(low);
		steer.Update(STEP);
		CHECK(steer.GetPosition().y == -22.0f);
		TVector3 high(30.0f, -45.0f, 64.0f);
		steer.SetPosition(high);
		steer.Update(STEP);
		CHECK(steer.GetPosition().y == -30.0f);
	}

	TEST_CASE("others in the air")
	{
		Airfield field;
		TestHelicopter& ranger = field.Create(TVector3(40.0f, CRUISE, 64.0f));
		TestHelicopter& visitors = field.Create(TVector3(50.0f, CRUISE, 64.0f), "viscopt");
		TestHelicopter& other = field.Create(TVector3(100.0f, CRUISE, 100.0f), "other");
		AHelicopterSteer& steer = field.Steer(ranger);
		AHelicopterSteer& visitorSteer = field.Steer(visitors);
		CHECK(Access::Priority(steer, ranger) == 0); // it doesn't make way
		for (TestHelicopter* unit : {&ranger, &visitors, &other})
		{
			Access::SetHardCollisions(field.Steer(*unit));
			field.manager->ForceHashUnitRelease(*unit);
			field.manager->ForceHashUnit(*unit);
		}
		CHECK(Access::Priority(steer, ranger) == 4);
		CHECK(Access::Priority(steer, visitors) == 3);
		CHECK(Access::Priority(steer, other) == 0x7fffffff);
		other.m_bUserControl = true;
		CHECK(Access::Priority(steer, other) == 2);
		CHECK(Access::Priority(steer, field.CreateBuilding("")) == 5);

		TVector3 direction;
		CHECK(Access::AvoidCollision(steer, direction) == -1.0f); // it stands
		Access::SetVelocity(visitorSteer, TVector3(-10.0f, 0.0f, 0.0f));
		CHECK(Access::AvoidCollision(visitorSteer, direction) == -1.0f); // the ranger has to
		Access::SetVelocity(visitorSteer, TVector3::VEC_ZERO);

		// Spheres of 7 around each; the ranger is pushed to the side.
		for (int i = 0; i < 3; ++i)
			steer.Update(STEP);
		CHECK(visitorSteer.GetPosition().x == 50.0f);
		CHECK(steer.GetPosition().x == doctest::Approx(36.0f));
		CHECK(steer.GetPosition().z == doctest::Approx(64.0f));
	}

	TEST_CASE("the way of someone else")
	{
		Airfield field;
		AHelicopterSteer& steer = field.Steer(field.Create(TVector3(40.0f, CRUISE, 64.0f)));
		AHelicopterSteer& other = field.Steer(field.Create(TVector3(68.0f, CRUISE, 64.0f), "viscopt"));
		for (AHelicopterSteer* each : {&steer, &other})
		{
			Access::SetHardCollisions(*each);
			field.manager->ForceHashUnitRelease(each->GetParentUnit());
			field.manager->ForceHashUnit(each->GetParentUnit());
		}
		Access::SetVelocity(steer, TVector3(10.0f, 0.0f, 0.0f));
		TVector3 direction;
		CHECK(Access::AvoidCollision(steer, direction) == doctest::Approx(0.4f)); // (28 - 2 * 12) / 10
		CHECK(direction.x == -1.0f);
		CHECK(direction.z == 0.0f);
		Access::SetVelocity(steer, TVector3(1.0f, 0.0f, 0.0f)); // later than in 3 seconds
		CHECK(Access::AvoidCollision(steer, direction) == -1.0f);
	}

	TEST_CASE("when spheres hit each other")
	{
		Airfield field;
		AHelicopterSteer& steer = field.Steer(field.Create(TVector3(30.0f, CRUISE, 64.0f)));
		const TVector3 still = TVector3::VEC_ZERO;
		const TVector3 velocity(2.0f, 0.0f, 0.0f);
		CHECK(Access::GetTimeToCollision(steer, still, TVector3(10.0f, 0.0f, 0.0f), still) == -1.0f);
		CHECK(Access::GetTimeToCollision(steer, velocity, TVector3(3.0f, 0.0f, 0.0f), still) == 0.0f);
		CHECK(Access::GetTimeToCollision(steer, velocity, TVector3(-10.0f, 0.0f, 0.0f), still) == -1.0f);
		CHECK(Access::GetTimeToCollision(steer, velocity, TVector3(10.0f, 4.0f, 0.0f), still) == -1.0f);
		CHECK(Access::GetTimeToCollision(steer, velocity, TVector3(10.0f, 0.0f, 0.0f), still) == 3.5f);
		CHECK(Access::GetTimeToCollision(steer, velocity, TVector3(10.0f, 0.0f, 0.0f), TVector3(-5.0f, 0.0f, 0.0f)) ==
		      1.0f);

		CHECK_FALSE(Access::AvoidSphere(steer, TVector3(34.0f, CRUISE, 64.0f)));
		CHECK(Access::AvoidSphere(steer, TVector3(32.0f, CRUISE, 64.0f)));
		CHECK(steer.GetPosition().x == 29.0f);
	}

	TEST_CASE("the drag and directions")
	{
		Airfield field;
		AHelicopterSteer& steer = field.Steer(field.Create(TVector3(30.0f, CRUISE, 64.0f)));
		CHECK(Access::Drag(steer, 0.0f) == 0.0f);
		CHECK(Access::Drag(steer, 2.0f) == -12.0f); // 2 * 2 * 3 / 2 / 0.5
		CHECK(Access::Drag(steer, -2.0f) == 12.0f);
		CHECK(Access::Drag(steer, TVector3(0.0f, 2.0f, 0.0f)).y == -12.0f);
		CHECK(Access::Drag(steer, TVector3::VEC_ZERO).y == 0.0f);

		steer.SetFacing(TVector3(1.0f, 0.0f, 0.0f));
		const TVector3 relative = Access::ToVehicle(steer, TVector3(3.0f, 4.0f, 5.0f));
		CHECK(relative.z == 3.0f); // forwards
		CHECK(relative.y == 4.0f);
		CHECK(relative.x == -5.0f);
		const TVector3 world = Access::ToWorld(steer, relative);
		CHECK(world.x == 3.0f);
		CHECK(world.y == 4.0f);
		CHECK(world.z == 5.0f);
	}

	TEST_CASE("saving on the way")
	{
		Airfield field;
		AHelicopterSteer& steer = field.Steer(field.Create(TVector3(20.0f, CRUISE, 64.0f)));
		TestHelicopter& target = field.Create(TVector3(100.0f, CRUISE, 64.0f), "other");
		steer.Command_FlyTo(target, 20.0f, 1.0f);
		for (int i = 0; i < 20; ++i)
			steer.Update(STEP);
		AHelicopterSteer loaded;
		const jpog::test::TemporaryFolder folder("jpog_save_helicopter");
		AUnit& unit = steer.GetParentUnit();
		const std::string text = SaveText(folder, [&](ASaveData& data) { CHECK(steer.Serialise(data, unit, 0)); });
		LoadText(folder, [&](ASaveData& data) { CHECK(loaded.Deserialise(data, unit, 0)); });
		CHECK(SaveText(folder, [&](ASaveData& data) { CHECK(loaded.Serialise(data, unit, 0)); }) == text);
		CHECK(loaded.GetTargetedUnit() == &target);
		CHECK(loaded.GetPosition().x == doctest::Approx(steer.GetPosition().x));
		CHECK(loaded.GetTraits().m_fMaxSpeed == 30.0f);
		// Both arrive.
		Fly(loaded, 60.0f);
		CHECK(loaded.HasArrived());
	}

	TEST_CASE("the original's saves")
	{
		if (!std::filesystem::exists(std::filesystem::path(JPOG_ORIGINAL_DIR) / "Data/Missions/Islands"))
			return;
		Airfield field;
		AUnit& unit = field.Create(TVector3(20.0f, CRUISE, 64.0f));
		AHelicopterSteer steer;
		CHECK(jpog::test::CheckOriginalSaves(
		          "Steer",
		          [&](ASaveData& data)
		          {
			          Toshi::TPCString type;
			          int lod = 0;
			          data.GetValue("Type", type);
			          data.GetValue("SteerLOD", lod);
			          steer.Deserialise(data, unit, lod);
		          },
		          [&](ASaveData& data)
		          {
			          data.PutValue("Type", Toshi::TSystem::GetCStringPool()->Get("AHelicopterSteer"));
			          data.PutValue("SteerLOD", 0);
			          steer.Serialise(data, unit, 0);
		          },
		          "UnitPtr", "$^", "Type = AHelicopterSteer;") > 0);
	}
}

TEST_SUITE("ABalloonSteer")
{
	TEST_CASE("up, away and down again")
	{
		Airfield field;
		TestHelicopter& unit = field.Create(TVector3(20.0f, -1.0f, 64.0f), "balloon");
		auto& steer = static_cast<ABalloonSteer&>(unit.GetSteer());
		CHECK(steer.GetSteerState() == AHelicopterSteer::STATE_NO_TARGET);
		CHECK(steer.GetSwayModifier() == 0.0f);
		CHECK_FALSE(steer.HasArrived());

		steer.Command_Takeoff(TVector3(20.0f, -20.0f, 64.0f));
		CHECK(steer.GetSteerState() == AHelicopterSteer::STATE_TAKEOFF);
		steer.Update(STEP);
		CHECK(steer.GetSwayModifier() == 0.0f); // the wind moves it only when it is high enough
		CHECK(Fly(steer, 60.0f) < 60.0f);
		CHECK(steer.GetPosition().y == doctest::Approx(-28.0f)); // 24 and half of the band of 8, not the target
		CHECK(steer.GetSwayModifier() > 0.9f);

		steer.Command_FlyTo(TVector3(90.0f, -22.0f, 40.0f), 8.0f);
		CHECK_FALSE(steer.HasArrived());
		CHECK(Fly(steer, 120.0f) < 120.0f);
		CHECK(steer.GetSwayModifier() == 1.0f);
		CHECK(std::hypot(steer.GetPosition().x - 90.0f, steer.GetPosition().z - 40.0f) < 8.5f);

		TVector3 ground = steer.GetPosition();
		ground.y = -1.0f;
		steer.Command_Land(ground);
		CHECK(steer.IsLanding());
		CHECK(Fly(steer, 120.0f) < 120.0f);
		CHECK(steer.GetSteerState() == AHelicopterSteer::STATE_LANDED);
		CHECK(steer.GetSwayModifier() < 0.1f);
	}

	TEST_CASE("standing still and saving")
	{
		Airfield field;
		TestHelicopter& unit = field.Create(TVector3(20.0f, -20.0f, 64.0f), "balloon");
		auto& steer = static_cast<ABalloonSteer&>(unit.GetSteer());
		steer.Command_FlyTo(TVector3(90.0f, -22.0f, 40.0f), 0.0f);
		const std::string text =
		    SaveText(field.folder, [&](ASaveData& data) { CHECK(steer.Serialise(data, unit, 0)); });
		CHECK(text.find("ArrivalDist = 0.05") != std::string::npos); // at least that
		ABalloonSteer loaded;
		LoadText(field.folder, [&](ASaveData& data) { CHECK(loaded.Deserialise(data, unit, 0)); });
		CHECK(SaveText(field.folder, [&](ASaveData& data) { CHECK(loaded.Serialise(data, unit, 0)); }) == text);

		CHECK(steer.Command_StandStill());
		CHECK(static_cast<ASteer&>(steer).SetPosition(TVector3(30.0f, -10.0f, 30.0f)));
		CHECK(steer.GetPosition() == TVector3(30.0f, -10.0f, 30.0f));
	}
}

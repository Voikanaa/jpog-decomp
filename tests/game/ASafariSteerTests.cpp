#include "game/ASafariNetwork.h"
#include "game/ASafariPoint.h"
#include "game/ASteerTraits.h"
#include "game/JeepPark.h"
#include "game/OriginalSaves.h"
#include "game/SaveFixture.h"
#include "toshi/kernel/math/TMath.h"

#include <algorithm>
#include <doctest/doctest.h>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

using jpog::test::g_aChannels;
using jpog::test::g_aEvents;
using jpog::test::g_aGarageDoors;
using jpog::test::JeepPark;
using jpog::test::SafariSteerAccess;
using Toshi::TMath;
using Toshi::TVector2;
using Toshi::TVector3;
using Events = std::vector<int>;
using Doors = std::vector<bool>;

namespace
{

bool Contains(ACollider2D& box, float x, float z)
{
	return box.IsInsideBox(TVector2(x, z), 0.0f, TVector2(0.0f, 1.0f));
}

bool IsState(ASafariSteer& steer, int state)
{
	return steer.IsSteerState(state);
}

struct EventCounter
{
	explicit EventCounter(ASafariSteer& steer) { m_oListener.Connect(&steer.GetSteerEvent(), this, OnEvent, 0); }
	~EventCounter() { m_oListener.Disconnect(); }
	EventCounter(const EventCounter&) = delete;
	EventCounter& operator=(const EventCounter&) = delete;

	static bool TSTDCALL OnEvent(EventCounter* counter, ASteer*, ASteer::SteerEvent* event)
	{
		counter->m_aEvents.push_back(event->m_eType);
		return false;
	}

	Toshi::TListener<EventCounter, ASteer, ASteer::SteerEvent> m_oListener;
	Events m_aEvents;
};

} // namespace

TEST_SUITE("ASafariSteer")
{
#if JPOG_TEST_TERRAIN
	TEST_CASE_FIXTURE(JeepPark, "a new car stands still with a full battery")
	{
		ASafariSteer& steer = jeep->Steer();
		CHECK(steer.GetPosition() == TVector3(30.0f, 0.0f, 30.0f));
		CHECK(steer.GetFacingDir() == TVector3(0.0f, 0.0f, 1.0f));
		CHECK(steer.GetSpeed() == 0.0f);
		CHECK(steer.GetTraits().m_fMaxSpeed == 6.0f);
		CHECK(steer.GetCollisionRadius() == 2.0f);
		CHECK(steer.IsAtRestPoint());
		CHECK(steer.IsAvoidState(ASafariSteer::AVOID_NOTHING));
		CHECK(steer.GetNormalisedFuelLeft() == 1.0f);
		CHECK_FALSE(steer.IsRideComplete());
		CHECK(steer.GetCurrentTraction() == 1.0f);
	}

	TEST_CASE_FIXTURE(JeepPark, "stays on the map")
	{
		ASafariSteer& steer = jeep->Steer();
		TVector3 outside(128.0f, 0.0f, 30.0f);
		steer.SetPosition(outside);
		CHECK(steer.GetPosition().x == 30.0f);
		TVector3 inside(127.5f, 0.0f, 30.0f);
		steer.SetPosition(inside);
		CHECK(steer.GetPosition().x == 127.5f);
	}

	TEST_CASE_FIXTURE(JeepPark, "gets faster and slower")
	{
		ASafariSteer& steer = jeep->Steer();
		SafariSteerAccess access(steer);
		access.SetState(ASafariSteer::STATE_RIDE);
		access.AdjustVelocity(false, 0.1f, true, 1.0f); // by 10 each second
		CHECK(steer.GetSpeed() == 1.0f);
		access.Speed() = 7.0f; // faster than its 6
		access.AdjustVelocity(false, 0.1f, true, 1.0f);
		CHECK(steer.GetSpeed() == 6.5f);
		access.AdjustVelocity(false, 0.1f, true, 2.0f); // now it may drive 12
		CHECK(steer.GetSpeed() == 7.5f);
		access.Speed() = -1.0f;
		access.AdjustVelocity(false, 0.1f, false, 1.0f);
		CHECK(steer.GetSpeed() == -2.0f);
		access.Speed() = -7.0f;
		access.AdjustVelocity(false, 0.1f, false, 1.0f);
		CHECK(steer.GetSpeed() == -6.5f);

		// Slowly past dinosaurs, 4 into the garage, and twice as fast away from danger.
		const auto getsFaster = [&](float speed)
		{
			access.Speed() = speed;
			access.AdjustVelocity(false, 0.1f, true, 1.0f);
			return steer.GetSpeed() > speed;
		};
		access.SetAvoidState(ASafariSteer::AVOID_SLOW);
		CHECK(getsFaster(3.0f));
		CHECK_FALSE(getsFaster(3.1f));
		access.SetAvoidState(ASafariSteer::AVOID_FLEE);
		CHECK(getsFaster(12.0f));
		CHECK_FALSE(getsFaster(12.1f));
		access.SetAvoidState(ASafariSteer::AVOID_NOTHING);
		access.SetState(ASafariSteer::STATE_TO_END);
		CHECK(getsFaster(4.0f));
		CHECK_FALSE(getsFaster(4.1f));

		// Damage makes it slower: 0.5 + 0.5 * 0.4 of its speed.
		access.SetState(ASafariSteer::STATE_RIDE);
		jeep->HurtUnit(60.0f, {}, nullptr);
		CHECK(getsFaster(4.1f));
		CHECK_FALSE(getsFaster(4.3f));
	}

	TEST_CASE_FIXTURE(JeepPark, "brakes suddenly")
	{
		ASafariSteer& steer = jeep->Steer();
		SafariSteerAccess access(steer);
		access.Speed() = 8.0f;
		steer.Brake();
		CHECK(steer.GetSpeed() == doctest::Approx(8.0f - 0.01f * 5.0f));
		access.Speed() = -8.0f;
		steer.Brake();
		CHECK(steer.GetSpeed() == doctest::Approx(-8.0f + 0.01f * 5.0f));
		// As the original compares the speed with the change of a whole second.
		access.Speed() = 5.0f;
		steer.Brake();
		CHECK(steer.GetSpeed() == 0.0f);
	}

	TEST_CASE_FIXTURE(JeepPark, "turns")
	{
		ASafariSteer& steer = jeep->Steer();
		SafariSteerAccess access(steer);
		access.SetState(ASafariSteer::STATE_RIDE);
		access.AdjustDirection(-0.3f, 0.1f); // how much doesn't matter
		CHECK(steer.GetAngularVelocity() == doctest::Approx(-0.12f));
		for (int i = 0; i < 20; ++i)
			access.AdjustDirection(1.0f, 0.1f);
		CHECK(steer.GetAngularVelocity() == 1.2f);

		access.ApplyDirection(0.5f); // not while it stands
		CHECK(steer.GetFacingDir() == TVector3(0.0f, 0.0f, 1.0f));
		access.Speed() = 3.0f;
		access.ApplyDirection(0.5f);
		CHECK(steer.GetFacingDir().x == doctest::Approx(0.564642f)); // sin(0.6)
		CHECK(steer.GetFacingDir().z == doctest::Approx(0.825336f));

		access.AdjustDirection(0.0f, 0.05f);
		CHECK(steer.GetAngularVelocity() == doctest::Approx(1.08f));
		access.AdjustDirection(0.0f, 0.1f); // below 0.9 the wheels are straight again
		CHECK(steer.GetAngularVelocity() == 0.0f);

		// The player's car turns with its speed, and by 0.9 at most.
		GiveControl(*jeep);
		for (int i = 0; i < 20; ++i)
			access.AdjustDirection(-1.0f, 0.1f);
		CHECK(steer.GetAngularVelocity() == -0.9f);
		access.AdjustDirection(0.0f, 0.1f);
		CHECK(steer.GetAngularVelocity() == -0.9f); // it goes back in the next update
		TVector3 facing(0.0f, 0.0f, 1.0f);
		steer.SetFacingDir(facing);
		access.ApplyDirection(1.0f);
		CHECK(steer.GetFacingDir().x == doctest::Approx(-0.434966f)); // sin(0.9 / 2)
	}

	TEST_CASE_FIXTURE(JeepPark, "knows where things are")
	{
		SafariSteerAccess access(jeep->Steer());
		CHECK(access.GetAngle(TVector3(0.0f, 5.0f, 2.0f)) == 0.0f);
		CHECK(Toshi::TMath::Abs(access.GetAngle(TVector3(2.0f, 0.0f, 2.0f))) == doctest::Approx(TMath::PI / 4.0f));
		CHECK(access.GetAngle(TVector3(2.0f, 0.0f, 2.0f)) == -access.GetAngle(TVector3(-2.0f, 0.0f, 2.0f)));
		CHECK(Toshi::TMath::Abs(access.GetAngle(TVector3(0.0f, 0.0f, -1.0f))) == doctest::Approx(TMath::PI));

		CHECK_FALSE(access.IsAreaObstructed(TVector3(100.0f, 0.0f, 30.0f)));
		terrain.Get().SetUIFlags(100, 30, ASimJPTerrain::s_uiModernTree);
		CHECK(access.IsAreaObstructed(TVector3(100.5f, 0.0f, 30.5f)));
	}

	TEST_CASE_FIXTURE(JeepPark, "uses its battery")
	{
		ASafariSteer& steer = jeep->Steer();
		SafariSteerAccess access(steer);
		access.Speed() = -3.0f;
		access.UpdateFuel(10.0f); // 0.7 each second at full speed
		CHECK(access.Fuel() == doctest::Approx(236.5f));
		access.Speed() = 0.0f;
		access.UpdateFuel(5.0f); // it comes back while it stands
		CHECK(access.Fuel() == doctest::Approx(237.5f));
		CHECK(steer.GetNormalisedFuelLeft() == doctest::Approx(237.5f / 240.0f));
		steer.ResetFuel();
		CHECK(access.Fuel() == 240.0f);

		access.Fuel() = -1.0f;
		CHECK(steer.GetNormalisedFuelLeft() == 0.0f);
		GiveControl(*jeep);
		g_aChannels.clear();
		CHECK(steer.Update(0.1f));
		CHECK(g_aEvents == Events{0x1F});
		CHECK(jeep->GetInactiveReason() == AUnitVehicle::REASON_NO_FUEL);
		REQUIRE(g_aChannels.size() == 1);
		CHECK(g_aChannels.begin()->second.sound == 0x26F);
		steer.Update(0.1f);
		CHECK(g_aEvents.size() == 1);
	}

	TEST_CASE_FIXTURE(JeepPark, "has less traction uphill")
	{
		ASafariSteer& steer = jeep->Steer();
		steer.SetCurrentGradient(0.25f);
		CHECK(steer.GetCurrentTraction() == 0.75f);
		steer.SetCurrentGradient(-0.25f);
		CHECK(steer.GetCurrentTraction() == 1.0f);
		SafariSteerAccess(steer).Speed() = -1.0f;
		steer.SetCurrentGradient(-3.0f);
		CHECK(steer.GetCurrentTraction() == 0.0f);
		steer.SetCurrentGradient(0.5f);
		CHECK(steer.GetCurrentTraction() == 1.0f);
	}

	TEST_CASE_FIXTURE(JeepPark, "the player drives")
	{
		ASafariSteer& steer = jeep->Steer();
		SafariSteerAccess access(steer);
		steer.Command_Translate(TVector2(0.0f, 1.0f));
		CHECK(steer.GetSpeed() == 0.0f); // not yet
		GiveControl(*jeep);
		steer.Command_Translate(TVector2(1.0f, 0.0f));
		CHECK(steer.GetSpeed() == 0.0f);
		steer.Command_Translate(TVector2(0.0f, 1.0f)); // for the 0.01 s of the last frame
		CHECK(steer.GetSpeed() == doctest::Approx(0.1f));
		steer.Command_Translate(TVector2(0.0f, -1.0f));
		CHECK(steer.GetSpeed() == doctest::Approx(0.0f));

		steer.Command_Rotate(1.0f);
		CHECK(steer.GetAngularVelocity() == doctest::Approx(0.009f));

		// It drives on only as long as the player wants to.
		access.Speed() = 6.0f;
		access.AngularSpeed() = 0.0f;
		steer.Command_Translate(TVector2(0.0f, 1.0f));
		steer.Update(0.1f);
		CHECK(steer.GetPosition().z > 30.5f);
		const float z = steer.GetPosition().z;
		access.Speed() = 4.0f;
		steer.Update(0.1f);
		CHECK(steer.GetSpeed() == 0.0f);
		CHECK(steer.GetPosition().z == z);

		jeep->CmdRemoveUserControl();
		steer.Command_Translate(TVector2(0.0f, 1.0f));
		CHECK(steer.GetSpeed() == 0.0f);
	}

	TEST_CASE_FIXTURE(JeepPark, "the garage has walls and a door")
	{
		SafariSteerAccess access(jeep->Steer());
		// The depot looks towards z, and its door is towards larger x.
		CHECK(Contains(access.Garage(), 73.9f, 67.9f));
		CHECK_FALSE(Contains(access.Garage(), 74.1f, 64.0f));
		CHECK_FALSE(Contains(access.Garage(), 64.0f, 68.1f));
		CHECK(Contains(access.Wall(0), 71.1f, 64.0f)); // the door, 2.3 thick at 70
		CHECK_FALSE(Contains(access.Wall(0), 71.2f, 64.0f));
		CHECK(Contains(access.Wall(2), 56.9f, 64.0f));
		CHECK(Contains(access.Wall(1), 64.0f, 60.0f));
		CHECK(Contains(access.Wall(3), 71.9f, 68.1f));
		CHECK_FALSE(Contains(access.Wall(3), 72.1f, 67.0f));
		CHECK(Contains(access.ParkingPlace(), 62.3f, 66.4f));
		CHECK(Contains(access.ParkingPlace(), 63.7f, 61.6f));
		CHECK_FALSE(Contains(access.ParkingPlace(), 64.0f, 64.0f));
		CHECK(Contains(access.DoorArea(), 87.9f, 56.1f));
		CHECK(Contains(access.DoorArea(), 60.1f, 71.9f));
		CHECK_FALSE(Contains(access.DoorArea(), 88.1f, 64.0f));
	}

	TEST_CASE_FIXTURE(JeepPark, "the garage opens for the player")
	{
		SafariSteerAccess access(jeep->Steer());
		const TVector2 inwards(-1.0f, 0.0f);
		CHECK(access.DetectCollision(TVector2(95.0f, 64.0f), inwards) == -1);
		CHECK(g_aGarageDoors.empty());
		CHECK(access.DetectCollision(TVector2(85.0f, 64.0f), inwards) == -1);
		CHECK(g_aGarageDoors == Doors{true});
		CHECK(access.DetectCollision(TVector2(72.5f, 64.0f), inwards) == 3); // still closed
		access.DoorTime() = 2.1f;
		CHECK(access.DetectCollision(TVector2(72.5f, 64.0f), inwards) == -1);
		CHECK(access.DetectCollision(TVector2(60.0f, 64.0f), inwards) == 3);
		// It closes 20 seconds after the car is gone.
		CHECK(access.DetectCollision(TVector2(95.0f, 64.0f), inwards) == -1);
		CHECK(g_aGarageDoors == Doors{true});
		access.DoorTime() = 20.1f;
		CHECK(access.DetectCollision(TVector2(95.0f, 64.0f), inwards) == -1);
		CHECK(g_aGarageDoors == Doors{true, false});

		jpog::test::g_bMissionRunning = true;
		jpog::test::g_bMissionSafari = true;
		access.DetectCollision(TVector2(85.0f, 64.0f), inwards);
		CHECK(g_aGarageDoors.size() == 2);
		jpog::test::g_bMissionRunning = false;
	}

	TEST_CASE_FIXTURE(JeepPark, "mountains, deep water and the edge of the map stop it")
	{
		SafariSteerAccess access(jeep->Steer());
		const TVector2 right(1.0f, 0.0f);
		CHECK(access.DetectCollision(TVector2(30.0f, 100.0f), right) == -1);
		CHECK(access.DetectCollision(TVector2(126.0f, 100.0f), right) == 3);
		jpog::test::g_fnGroundHeight = [](float x, float) { return x < 40.0f ? 0.0f : 9.0f; };
		CHECK(access.DetectCollision(TVector2(37.0f, 100.0f), right) == -1);
		CHECK(access.DetectCollision(TVector2(40.0f, 100.0f), right) == 2);
		jpog::test::g_fnGroundHeight = [](float x, float) { return x < 40.0f ? 0.0f : -1.3f; };
		CHECK(access.DetectCollision(TVector2(40.0f, 100.0f), right) == 1);
		// It can always leave them.
		jpog::test::g_fnGroundHeight = [](float x, float) { return x < 40.0f ? -1.4f : -1.3f; };
		CHECK(access.DetectCollision(TVector2(40.0f, 100.0f), right) == -1);
	}

	TEST_CASE_FIXTURE(JeepPark, "goes back a little when it hits something")
	{
		ASafariSteer& steer = jeep->Steer();
		GiveControl(*jeep);
		jpog::test::g_fnGroundHeight = [](float, float z) { return z < 33.0f ? 0.0f : 9.0f; };
		SafariSteerAccess(steer).Speed() = 6.0f;
		steer.Command_Translate(TVector2(0.0f, 1.0f));
		for (int i = 0; i < 10 && steer.GetSpeed() > 0.0f; ++i)
		{
			steer.Command_Translate(TVector2(0.0f, 1.0f));
			steer.Update(0.02f);
		}
		CHECK(steer.GetSpeed() == 0.0f);
		CHECK(steer.GetPosition().z < 31.0f);
		CHECK(steer.GetPosition().z > 30.8f);
		CHECK(jeep->GetUnitHealth() == 100.0f); // without damage or noise, as in the original
		CHECK(g_aChannels.empty());
	}

	TEST_CASE_FIXTURE(JeepPark, "drives along the way and back into the garage")
	{
		ASafariNetwork network;
		for (TVector2 place : {TVector2(80.0f, 64.0f), TVector2(96.0f, 64.0f), TVector2(104.0f, 88.0f),
		                       TVector2(88.0f, 88.0f), TVector2(80.0f, 64.0f)})
			network.AddPoint(place);
		ASafariSteer& steer = jeep->Steer();
		TVector3 rest(64.0f, 0.0f, 64.0f);
		TVector3 facing(1.0f, 0.0f, 0.0f);
		steer.SetPosition(rest);
		steer.SetFacingDir(facing);
		steer.AssignSafariNetwork(&network);
		steer.PrepareRide();
		CHECK(IsState(steer, ASafariSteer::STATE_RIDE));
		CHECK(steer.GetDesiredPosition() == TVector3(80.0f, 0.0f, 64.0f));

		SafariSteerAccess access(steer);
		float farthest = 0.0f;
		float highest = 0.0f;
		int steps = 0;
		for (; steps < 2000 && !steer.IsRideComplete(); ++steps)
		{
			steer.Update(0.05f);
			farthest = std::max(farthest, steer.GetPosition().x);
			highest = std::max(highest, steer.GetPosition().z);
			if (access.GetWaypoint() == 2)
				CHECK(g_aGarageDoors == Doors{false});
		}
		CHECK(steer.IsRideComplete());
		CHECK(steer.IsAtRestPoint());
		CHECK(farthest > 102.0f);
		CHECK(farthest < 109.0f);
		CHECK(highest > 86.0f);
		CHECK(highest < 95.0f);
		CHECK(g_aGarageDoors == Doors{false, true});
		CHECK(TVector3::DistanceSq(steer.GetPosition(), rest) < 36.0f);
		CHECK(steer.GetSpeed() == 0.0f);
		CHECK(access.Fuel() < 240.0f);
		CHECK(AParkManager::GetPhotoAlbum()->PhotoCount() == 0);
		// About 115 at up to 6 each second.
		CHECK(steps > 370);
		CHECK(steps < 500);
	}

	TEST_CASE_FIXTURE(JeepPark, "the player gets it after it has left its depot")
	{
		ASafariNetwork network;
		TVector2 place(100.0f, 30.0f);
		network.AddPoint(place);
		ASafariSteer& steer = jeep->Steer();
		steer.AssignSafariNetwork(&network);
		steer.PrepareRide();
		steer.WantsUserControl(true);
		steer.Update(0.02f);
		CHECK(IsState(steer, ASafariSteer::STATE_USER_CONTROL));
		CHECK(jeep->UserHasControl());
		CHECK(g_aEvents == Events{0x89});
		CHECK_FALSE(steer.IsFlagSet(ASafariSteer::FLAG_WANTS_USER_CONTROL));
	}

	TEST_CASE_FIXTURE(JeepPark, "the player parks it")
	{
		ASafariSteer& steer = jeep->Steer();
		EventCounter counter(steer);
		TVector3 position(65.0f, 0.0f, 64.0f);
		TVector3 facing(-1.0f, 0.0f, 0.0f);
		steer.SetPosition(position);
		steer.SetFacingDir(facing);
		GiveControl(*jeep);
		SafariSteerAccess access(steer);
		// Its front is the first to be too close to the wall at 58, so only its middle can be on the place.
		for (int i = 0; i < 100 && !steer.IsAtRestPoint(); ++i)
		{
			access.Speed() = 3.0f;
			steer.Command_Translate(TVector2(0.0f, 1.0f));
			steer.Update(0.02f);
		}
		CHECK(steer.IsAtRestPoint());
		CHECK(steer.IsRideComplete());
		CHECK(steer.GetPosition().x < 63.75f);
		CHECK(steer.GetPosition().x > 63.5f);
		CHECK(counter.m_aEvents == Events{ASteer::SteerEvent::BACK_AT_DEPOT});
		CHECK(g_aGarageDoors.back() == false);
		CHECK(AParkManager::GetPhotoAlbum()->PhotoCount() == 0);
		CHECK(steer.Command_SetUserControl(false));
	}

	TEST_CASE_FIXTURE(JeepPark, "stops for others")
	{
		ASafariSteer& steer = jeep->Steer();
		SafariSteerAccess access(steer);
		access.SetState(ASafariSteer::STATE_RIDE);
		access.Speed() = 6.0f;
		access.AvoidUnits();
		CHECK(steer.IsAvoidState(ASafariSteer::AVOID_NOTHING));

		TestDinosaur& dinosaur = Create("trex", TVector3(30.0f, 0.0f, 45.0f));
		access.AvoidUnits(); // 15 away
		CHECK(steer.IsAvoidState(ASafariSteer::AVOID_SLOW));
		steer.SetFleeState();
		access.AvoidUnits();
		CHECK(steer.IsAvoidState(ASafariSteer::AVOID_FLEE));
		TVector3 close(32.0f, 0.0f, 37.0f);
		dinosaur.GetSteer().SetPosition(close);
		access.AvoidUnits();
		CHECK(steer.IsAvoidState(ASafariSteer::AVOID_STOP));

		// It waits for 10 seconds, with its horn.
		g_aChannels.clear();
		dinosaur.SetVar(AActiveUnit::VAR_HEALTH, 0.0f);
		access.AvoidUnits();
		CHECK(steer.IsAvoidState(ASafariSteer::AVOID_STOP));
		access.AdjustVelocity(false, 0.1f, true, 1.0f);
		REQUIRE(g_aChannels.size() == 1);
		CHECK(g_aChannels.begin()->second.sound == 0x2C3);
		access.AdjustVelocity(false, 0.1f, true, 1.0f);
		CHECK(g_aChannels.size() == 1);
	}

	TEST_CASE_FIXTURE(JeepPark, "only one of two cars waits")
	{
		TestJeep& other = CreateJeep(TVector3(30.0f, 0.0f, 36.0f), TVector3(0.0f, 0.0f, -1.0f));
		for (TestJeep* car : {jeep, &other})
		{
			SafariSteerAccess access(car->Steer());
			access.SetState(ASafariSteer::STATE_RIDE);
			access.Speed() = 6.0f;
			access.AvoidUnits();
		}
		CHECK(jeep->Steer().IsAvoidState(ASafariSteer::AVOID_STOP) == (other.GetUID() < jeep->GetUID()));
		CHECK(other.Steer().IsAvoidState(ASafariSteer::AVOID_STOP) == (jeep->GetUID() < other.GetUID()));

		// Everyone waits for the player.
		TestJeep& last = jeep->GetUID() < other.GetUID() ? *jeep : other;
		TestJeep& first = &last == jeep ? other : *jeep;
		GiveControl(first);
		SafariSteerAccess(last.Steer()).AvoidUnits();
		CHECK(last.Steer().IsAvoidState(ASafariSteer::AVOID_STOP));
	}

	TEST_CASE_FIXTURE(JeepPark, "a large dinosaur stops the player's car")
	{
		ASafariSteer& steer = jeep->Steer();
		SafariSteerAccess access(steer);
		TestDinosaur& dinosaur = Create("trex", TVector3(30.0f, 0.0f, 33.0f));
		g_aChannels.clear();
		GiveControl(*jeep);
		access.Speed() = 6.0f;
		access.AvoidUnits();
		CHECK(steer.GetSpeed() == doctest::Approx(2.4f));
		// The radius of the dinosaur is 2, of which the overlap is 0.6: 0.8 * 2 + 2 - 3.
		CHECK(steer.GetPosition().z == doctest::Approx(30.0f - 0.6f * 1.001f));
		CHECK(jeep->GetUnitHealth() == doctest::Approx(100.0f - 10.0f * 0.1f * 5.0f * 0.4f));
		CHECK(steer.IsFlagSet(ASafariSteer::FLAG_HAS_COLLIDED));
		CHECK(vibrations.GetInnerRadii() == std::vector<float>{10.0f});
		CHECK(dinosaur.GetVar(AActiveUnit::VAR_HEALTH) < 1.0f);
	}
#endif

	TEST_CASE("runs over small dinosaurs")
	{
#if JPOG_TEST_TERRAIN
		JeepPark park("4.0");
		ASafariSteer& steer = park.jeep->Steer();
		SafariSteerAccess access(steer);
		TestDinosaur& dinosaur = park.Create("raptor", TVector3(30.0f, 0.0f, 32.5f));
		park.GiveControl(*park.jeep);
		access.Speed() = 6.0f;
		access.AvoidUnits();
		CHECK(steer.GetSpeed() == 6.0f);
		CHECK(steer.GetPosition().z == 30.0f);
		CHECK(AParkManager::GetPhotoAlbum()->GetPenalty() == 25.0f);
		CHECK(dinosaur.GetVar(AActiveUnit::VAR_HEALTH) < 1.0f);
		// Not again until it has driven on for 0.25 seconds.
		access.AvoidUnits();
		CHECK(AParkManager::GetPhotoAlbum()->GetPenalty() == 25.0f);
#endif
	}

#if JPOG_TEST_TERRAIN
	TEST_CASE_FIXTURE(JeepPark, "saving and loading")
	{
		ASafariSteer& steer = jeep->Steer();
		SafariSteerAccess access(steer);
		GiveControl(*jeep);
		access.Speed() = 2.5f;
		access.Fuel() = 100.0f;
		const jpog::test::TemporaryFolder saves("jpog_save_jeep");
		const std::string text =
		    jpog::test::SaveText(saves, [&](ASaveData& data) { CHECK(steer.Serialise(data, *jeep, 0)); });
		ASafariSteer& loaded = CreateJeep().Steer();
		jpog::test::LoadText(saves, [&](ASaveData& data) { CHECK(loaded.Deserialise(data, *jeep, 0)); });
		CHECK(jpog::test::SaveText(saves, [&](ASaveData& data) { CHECK(loaded.Serialise(data, *jeep, 0)); }) == text);
		CHECK(loaded.GetSpeed() == 2.5f);
		CHECK(IsState(loaded, ASafariSteer::STATE_USER_CONTROL));
	}

	TEST_CASE_FIXTURE(JeepPark, "the original's saves")
	{
		if (!std::filesystem::exists(std::filesystem::path(JPOG_ORIGINAL_DIR) / "Data/Missions/Islands"))
			return;
		ASafariSteer& steer = jeep->Steer();
		const int count = jpog::test::CheckOriginalSaves(
		    "Steer",
		    [&](ASaveData& data)
		    {
			    Toshi::TPCString type;
			    int lod = 0;
			    data.GetValue("Type", type);
			    data.GetValue("SteerLOD", lod);
			    steer.Deserialise(data, *jeep, lod);
		    },
		    [&](ASaveData& data)
		    {
			    data.PutValue("Type", Toshi::TSystem::GetCStringPool()->Get("ASafariSteer"));
			    data.PutValue("SteerLOD", 0);
			    steer.Serialise(data, *jeep, 0);
		    },
		    "$^", "$^", "Type = ASafariSteer;", "", "ASafariSteer");
		CHECK(count == 5);
	}
#endif
}

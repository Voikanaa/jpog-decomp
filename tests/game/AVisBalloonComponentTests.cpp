// The balloon ride of a building, and the state in which the player places its waypoints. Expected values are worked
// out by hand.

#include "game/ABalloonWaypointState.h"
#include "game/AConstants.h"
#include "game/AUnitStaff.h"
#include "game/AVisBalloonComponent.h"
#include "game/Airfield.h"
#include "game/PlacementPark.h"
#include "game/PopupGui.h"
#include "game/SaveFixture.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <doctest/doctest.h>
#include <string>

using jpog::test::PlacementPark;
using jpog::test::TestHelicopter;
using Toshi::TClass;
using Toshi::TObject;
using Toshi::TVector3;

#if JPOG_TEST_TERRAIN
namespace
{

class TestWaypoint : public AUnitStaff
{
public:
	TClass& GetClass() const override;
	AFlock* GetFlock() const override { return nullptr; }
	void SetFlock(AFlock*) override {}

	static TClass m_sClass;

protected:
	TClass& GetSteerClass() const override { return AStationarySteer::m_sClass; }
	void LoadINX() override {}

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_DEFINE_CLASS(TestWaypoint, AUnitStaff)

struct BalloonPark : PlacementPark
{
	BalloonPark() : PlacementPark("jpog_balloon_tests")
	{
		const std::string constants = "FloatConstants { BalloonRideMaxWaypoints = 2; BalloonRideMaxDist = 200; }\n"
		                              "IntConstants { ReplaceBalloonCost = 1500; }\n";
		folder.Write("Data/Constant.ini", jpog::test::Bytes(constants.begin(), constants.end()));
		AConstants::Initialise();
		jpog::test::SkeletonOptions options;
		options.boneNames[0] = "bld_loc1";
		options.boneNames[1] = "Bone03"; // the rotor of a helicopter, as TestBalloon is one
		options.sequenceNames[0] = "vhc_door_up";
		options.sequenceNames[1] = "vhc_door_dn";
		folder.Write("Data/Models/balloon.tmd", jpog::test::MakeModel(jpog::test::MakeSkeleton(options)));
		folder.Write("Data/Models/waypoint.tmd", jpog::test::MakeModel(jpog::test::MakeSkeleton()));
		jpog::test::SkeletonOptions tower;
		tower.boneNames[0] = "bld_loc1";
		tower.moreSequences = {"bld_door2_up", "bld_door2_dn"};
		folder.Write("Data/Models/mast.tmd", jpog::test::MakeModel(jpog::test::MakeSkeleton(tower)));
		jpog::test::WriteUnit(folder, "waypoint.ini",
		                      "Unit { TClass = TestWaypoint; }\nAnimations { Model = waypoint; }\n");
		jpog::test::WriteUnit(folder, "balloon.ini",
		                      "Unit { TClass = TestBalloon; }\nAnimations { Model = balloon; }\n"
		                      "Traits { Mass = 6000.0; Radius = 12.0; Speed = 30.0; NHRate = 1.5; Arrival = 32.0; }\n"
		                      "UnitSpecific { UnitsAllowed = 20; FuelTankSize = 180; MaxForceForwards = 300000; "
		                      "MaxForceRight = 300000; MaxForceUp = 50000; MaxForceDown = 50000; MaxAccelPosRot = 5; "
		                      "MaxAccelNegRot = 5; RotationalDamping = 5; ElevateArrivalDistUp = 5; "
		                      "ElevateArrivalDistDown = 6; MaxSpeedUp = 15; MaxSpeedDown = 15; "
		                      "CrossSectionalArea_Side = 800; CrossSectionalArea_Front = 150; "
		                      "CrossSectionalArea_Top = 500; DragCoeff_Side = 1.2; DragCoeff_Front = 0.2; "
		                      "DragCoeff_Top = 0.9; }\n");
		jpog::test::WriteUnit(
		    folder, "mast.ini",
		    "Unit { TClass = AnimatedBuilding; FootprintX = 1; FootprintY = 1; }\nAnimations { Model = mast; }\n"
		    "Building { NumBuildingAnimations = 1; Anim[0] { Type = ADoorAnimation; Num = 2; }\nNumComponents = 1;\n"
		    "Component[0] { Type = AVisBalloonComponent; RideOpenDoor = 0; } }\nTraits { Health = 1000; }\n"
		    "Capacity = 10; MinVisitorFee = 1; MaxVisitorFee = 50; InitialVisitorFee = 10;\n"
		    "VisitorFeeStep = 2; ExpectedVisitorFee = 20; MaxVisitorsOnRide = 2; MaxVisitorsInQue = 1;\n");
		AUnit* unit = manager->CreateUnit("mast", TVector3(64.0f, 0.0f, 64.0f), TVector3(1.0f, 0.0f, 0.0f));
		REQUIRE(unit);
		building = static_cast<AnimatedBuilding*>(unit);
		component = static_cast<AVisBalloonComponent*>(building->GetComponent(AVisBalloonComponent::m_sClass));
		REQUIRE(component);
	}
	~BalloonPark() { manager->DestroyAllUnits(); }

	AUnit* GetBalloon() { return component->GetRideUnit() ? component->GetRideUnit()->GetUnit() : nullptr; }
	int CountWaypoints()
	{
		int count = 0;
		Toshi::TNodeList<AUnit>& units = manager->GetUnitList();
		for (AUnit* unit = units.Begin(); unit != units.End(); unit = unit->Next())
			count += unit->IsA(TestWaypoint::m_sClass) && !unit->IsDying();
		return count;
	}
	// As after the player has built it.
	ARootState& StartPlacing()
	{
		{
			const jpog::test::PopupGui popup(folder); // for the message, which goes with it
			Start(new AScrollingState);               // the new state takes the place of the one that has built it
			component->RunPostCreatedGameState();
		}
		jpog::test::g_pGuiScreen = m_oGui.m_pScreen;
		ARootState& state = m_oStates->GetCurrentGameState();
		REQUIRE(state.IsA(ABalloonWaypointState::m_sClass));
		return state;
	}
	// The player places two waypoints.
	void PlaceWaypoints()
	{
		ARootState& state = StartPlacing();
		for (float x : {80.0f, 96.0f})
		{
			Point(state, x, 64.0f);
			Do(state, AGUICommands::COMMAND_PLACE);
		}
		state.RemoveSelf();
	}
	std::string Save()
	{
		return SaveText(folder, [&](ASaveData& data) { component->Serialise(data); });
	}
	bool HasState(int state) { return Save().find("State = " + std::to_string(state) + ";") != std::string::npos; }

	AnimatedBuilding* building;
	AVisBalloonComponent* component;
};

} // namespace

TEST_SUITE("AVisBalloonComponent")
{
	TEST_CASE("the player places the waypoints")
	{
		BalloonPark park;
		ARootState& state = park.StartPlacing();
		CHECK(park.CountWaypoints() == 1); // that of the mouse

		park.Point(state, 80.0f, 64.0f);
		CHECK(park.Do(state, AGUICommands::COMMAND_PLACE));
		CHECK(park.CountWaypoints() == 2);
		CHECK(park.Do(state, AGUICommands::COMMAND_PLACE)); // too near
		CHECK(park.CountWaypoints() == 2);
		CHECK(park.Do(state, AGUICommands::COMMAND_DELETE));
		CHECK(park.CountWaypoints() == 1);
		CHECK(park.Do(state, AGUICommands::COMMAND_DELETE)); // there are no more
		CHECK(park.CountWaypoints() == 1);

		park.Point(state, 80.0f, 64.0f);
		park.Do(state, AGUICommands::COMMAND_PLACE);
		park.Point(state, 96.0f, 64.0f);
		park.Do(state, AGUICommands::COMMAND_PLACE);
		CHECK(park.CountWaypoints() == 3);
		park.Point(state, 90.0f, 80.0f);
		park.Do(state, AGUICommands::COMMAND_PLACE); // no more are allowed
		CHECK(park.CountWaypoints() == 3);
		state.RemoveSelf();
		CHECK(park.CountWaypoints() == 2);
	}

	TEST_CASE("flies over them and comes back")
	{
		BalloonPark park;
		auto* balloon = static_cast<TestHelicopter*>(park.GetBalloon());
		REQUIRE(balloon);
		CHECK(balloon->GetDepot() == park.building);
		park.component->SetStartRideWithoutVisitors(true);
		for (int i = 0; i < 10; ++i)
			park.component->Imp_UpdateControl(1.0f);
		CHECK(park.HasState(1)); // there is no way

		park.PlaceWaypoints();
		const auto pass = [&](float time)
		{
			park.Animate(*balloon, time);
			balloon->GetSteer().Update(time);
			park.component->Imp_UpdateControl(time);
		};
		for (int i = 0; i < 100 && !park.HasState(4); ++i)
			pass(0.5f);
		CHECK(park.HasState(4));
		SUBCASE("in good weather")
		{
			park.component->SetStartRideWithoutVisitors(false);
			float farthest = 0.0f;
			for (int i = 0; i < 20000 && !park.HasState(1); ++i)
			{
				pass(0.05f);
				farthest = std::max(farthest, balloon->GetSteer().GetPosition().x);
			}
			CHECK(park.HasState(1));
			CHECK(farthest > 94.0f);
			CHECK(balloon->GetSteer().GetPosition().x < 70.0f);
		}
		SUBCASE("in a storm")
		{
			jpog::test::g_aLightning.clear();
			CHECK_FALSE(park.component->StartCrash(true)); // not in this weather
			jpog::test::g_eWeather = AWeatherManager::WEATHER_HEAVY_RAIN;
			for (int i = 0; i < 200 && balloon->GetSteer().GetPosition().x < 76.0f; ++i)
				pass(0.1f);
			park.component->SetTimeUntilCrash(0.05f);
			pass(0.1f);
			CHECK(jpog::test::g_aLightning.size() == 1);
			CHECK(park.HasState(5));
			CHECK_FALSE(balloon->IsSelectable());
			park.component->Imp_UpdateControl(0.1f);
			CHECK(park.HasState(0));
			CHECK(park.GetBalloon() == nullptr);
		}
	}
}
#endif

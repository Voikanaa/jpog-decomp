// A building with a car for safaris. Expected values are worked out by hand.

#include "game/AParkManager.h"
#include "game/ASafariNetwork.h"
#include "game/ASafariNetworkManager.h"
#include "game/AVisSafariComponent.h"
#include "game/JeepPark.h"
#include "game/OriginalSaves.h"
#include "game/SaveFixture.h"
#include "game/UnitFiles.h"
#include "ppropertyparser/PPropertyValue.h"

#include <doctest/doctest.h>
#include <string>

using Toshi::TVector2;
using Toshi::TVector3;

namespace
{

// Gives the component's way, which is private.
template <ASafariNetwork* AVisSafariComponent::* Member> struct NetworkAccess
{
	friend ASafariNetwork*& GetNetwork(AVisSafariComponent& component) { return component.*Member; }
};
ASafariNetwork*& GetNetwork(AVisSafariComponent& component);
template struct NetworkAccess<&AVisSafariComponent::m_pNetwork>;

struct Fixture : jpog::test::JeepPark
{
	Fixture()
	{
		AddConstants("", "ReplaceExplorerCost = 1500; ");
		jpog::test::WriteUnit(
		    folder, "garage.ini",
		    "Unit { TClass = AnimatedBuilding; FootprintX = 1; FootprintY = 1; }\nAnimations { Model = tower; }\n"
		    "Building { NumBuildingAnimations = 1; Anim[0] { Type = ADoorAnimation; Num = 2; }\nNumComponents = 1;\n"
		    "Component[0] { Type = AVisSafariComponent; FrontDoorAnim = 0; } }\nTraits { Health = 1000; }\n"
		    "Capacity = 10; MinVisitorFee = 1; MaxVisitorFee = 50; InitialVisitorFee = 10;\n"
		    "VisitorFeeStep = 2; ExpectedVisitorFee = 20; MaxVisitorsOnRide = 2; MaxVisitorsInQue = 1;\n");
		AUnit* unit = units->CreateUnit("garage", TVector3(64.0f, 0.0f, 40.0f), TVector3(1.0f, 0.0f, 0.0f));
		REQUIRE(unit);
		building = static_cast<AnimatedBuilding*>(unit);
		component = static_cast<AVisSafariComponent*>(building->GetComponent(AVisSafariComponent::m_sClass));
		REQUIRE(component);
		component->OnPostCreate();
		car = static_cast<TestJeep*>(component->GetSafariJeep()->GetUnit());
	}
	void AddWay()
	{
		const TVector2 start = component->GetSafariStart();
		for (TVector2 place : {start, TVector2(start.x + 16.0f, start.y), TVector2(start.x + 24.0f, start.y + 24.0f),
		                       TVector2(start.x + 8.0f, start.y + 24.0f), start})
			GetNetwork(*component)->AddPoint(place);
	}
	bool CanDo(void (AVisSafariComponent::*can)(bool&, bool&))
	{
		bool canDecrease = false;
		bool canIncrease = false;
		(component->*can)(canDecrease, canIncrease);
		return canDecrease;
	}
	// The car stands in the garage until the state changes; `step` is in seconds.
	void PassUntil(AVisSafariComponent::SafariState state, float step, int maxSteps)
	{
		while (component->GetState() != state && maxSteps-- > 0)
			component->Imp_UpdateControl(step);
		CHECK(component->GetState() == state);
	}

	AnimatedBuilding* building;
	AVisSafariComponent* component;
	TestJeep* car;
};

} // namespace

TEST_SUITE("AVisSafariComponent" * doctest::skip(JPOG_TEST_TERRAIN == 0))
{
	TEST_CASE_FIXTURE(Fixture, "has a car in the garage")
	{
		CHECK(component->GetState() == AVisSafariComponent::SAFARI_AT_DEPOT);
		CHECK(car->GetDepot() == building);
		CHECK(car->GetSteer().GetPosition().IsEqual(TVector3(68.0f, 0.0f, 40.0f)));
		CHECK(car->GetSteer().GetFacingDir().IsEqual(TVector3(1.0f, 0.0f, 0.0f)));
		CHECK(component->GetSafariStart().IsEqual(TVector2(84.0f, 40.0f)));
		CHECK(component->GetSafariEnd().IsEqual(TVector2(84.0f, 40.0f)));
		CHECK(CanDo(&AVisSafariComponent::CanCreatePath));
		CHECK(CanDo(&AVisSafariComponent::CanDeletePath));
		CHECK_FALSE(CanDo(&AVisSafariComponent::CanPurchaseJeep));
		CHECK_FALSE(CanDo(&AVisSafariComponent::CanJumpToUnit));
	}

	TEST_CASE_FIXTURE(Fixture, "drives without visitors")
	{
		component->SetStartRideWithoutVisitors(true);
		for (int i = 0; i < 10; ++i)
			component->Imp_UpdateControl(1.0f);
		CHECK(component->GetState() == AVisSafariComponent::SAFARI_AT_DEPOT); // there is no way
		AddWay();
		SUBCASE("in rain")
		{
			jpog::test::g_eWeather = AWeatherManager::WEATHER_HEAVY_RAIN;
			for (int i = 0; i < 10; ++i)
				component->Imp_UpdateControl(1.0f);
			CHECK(component->GetState() == AVisSafariComponent::SAFARI_AT_DEPOT);
			component->SetUpgradeUmbrellas(PPropertyValue(true));
			PassUntil(AVisSafariComponent::SAFARI_DOOR_OPENS, 1.0f, 10);
			jpog::test::g_eWeather = AWeatherManager::WEATHER_NORMAL;
		}
		SUBCASE("and comes back")
		{
			PassUntil(AVisSafariComponent::SAFARI_DOOR_OPENS, 1.0f, 10);
			CHECK(component->IsGarageDoorOpen());
			PassUntil(AVisSafariComponent::SAFARI_DRIVES, 1.0f, 5);
			CHECK(car->IsSelectable());
			CHECK(CanDo(&AVisSafariComponent::CanJumpToUnit));
			CHECK_FALSE(CanDo(&AVisSafariComponent::CanCreatePath));
			for (int i = 0; i < 2000 && !car->Steer().IsRideComplete(); ++i)
				car->Steer().Update(0.05f);
			component->Imp_UpdateControl(0.05f);
			CHECK(component->GetState() == AVisSafariComponent::SAFARI_IS_BACK);
			CHECK_FALSE(car->IsSelectable());
			PassUntil(AVisSafariComponent::SAFARI_ENDS, 1.0f, 8);
			CHECK_FALSE(component->IsGarageDoorOpen());
			component->SetStartRideWithoutVisitors(false);
			PassUntil(AVisSafariComponent::SAFARI_AT_DEPOT, 1.0f, 4);
		}
		SUBCASE("until it has no fuel")
		{
			PassUntil(AVisSafariComponent::SAFARI_DRIVES, 1.0f, 15);
			jpog::test::SafariSteerAccess(car->Steer()).Fuel() = 0.0f;
			component->Imp_UpdateControl(0.05f);
			CHECK(component->GetState() == AVisSafariComponent::SAFARI_DESTROYED);
			CHECK(CanDo(&AVisSafariComponent::CanPurchaseJeep));
		}
	}

	TEST_CASE_FIXTURE(Fixture, "saving")
	{
		const std::string text = SaveText(folder, [&](ASaveData& data) { building->Serialise(data); });
		CHECK(text.find("Owns_Jeep = 1;") != std::string::npos);
		CHECK(text.find("UnitPtr = " + std::to_string(car->GetUID()) + "u;") != std::string::npos);
		CHECK(text.find("m_vRestPoint = {68") != std::string::npos);
	}

	TEST_CASE_FIXTURE(jpog::test::JeepPark, "the player drives only one car")
	{
		ASafariNetworkManager& manager = *AParkManager::GetSafariNetworkManager();
		CHECK(manager.GetFirstAvailableSafariJeep().Get() == nullptr);
		AVisSafariComponent a;
		AVisSafariComponent b;
		manager.AddSafariComponentReference(&a);
		manager.AddSafariComponentReference(&b);
		const auto isDriving = [](AVisSafariComponent& component)
		{
			PPropertyValue value;
			component.GetUserControlledState(value);
			return value.GetBoolean();
		};
		a.ModifyUserControlledState(PPropertyValue());
		CHECK(isDriving(a));
		b.ModifyUserControlledState(PPropertyValue()); // only one at a time
		CHECK(isDriving(b));
		CHECK_FALSE(isDriving(a));
		manager.SwitchUserControlledState(&a);
		CHECK_FALSE(isDriving(b));
		a.ModifyUserControlledState(PPropertyValue());
		manager.RemoveSafariComponentReference(&b);
		manager.SwitchUserControlledState(nullptr);
		CHECK_FALSE(isDriving(a));
	}
}

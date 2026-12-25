// What buildings offer visitors: food, souvenirs, toilets, rest and shelter. Expected values are worked out by hand.

#include "game/AAuxAestheticComponent.h"
#include "game/AVisFoodComponent.h"
#include "game/AVisRestComponent.h"
#include "game/AVisShelterComponent.h"
#include "game/AVisShopComponent.h"
#include "game/AVisWasteComponent.h"
#include "game/AVisitorTemptation.h"
#include "game/AWeatherManager.h"
#include "game/BuildingFixture.h"
#include "game/OriginalSaves.h"
#include "game/SaveFixture.h"
#include "game/TestVisitors.h"
#include "ppropertyparser/PPropertyValue.h"

#include <algorithm>
#include <doctest/doctest.h>
#include <string>

using jpog::test::Pooled;
using Temptation = AVisitorTemptation;
using Visitor = AVisitorInterface;

namespace
{

constexpr char KIOSK[] = R"(Unit { TClass = TestUnit; }
Building { MaxCapacity = 8; }
Traits { Health = 1000; }
Capacity = 10; MinVisitorFee = 1; MaxVisitorFee = 50; InitialVisitorFee = 10; VisitorFeeStep = 2;
ExpectedVisitorFee = 20; Quality = 0.5; DegVisRate = 0.25;
NumFoodTypes = 3;
Food[0] { Delay = 2; Cost = 3; Quality = 0.5; }
Food[1] { Delay = 4; Cost = 5; Quality = 1; }
Food[2] { Delay = 6; Cost = 7; Quality = 0.25; }
)";

struct Fixture : VisitorPark
{
	Fixture()
	{
		AddConstants("VisGoodBuildingIncSat = .1; VisMetDrivesIncSat = .2; VisDHungerDWaste = .5; "
		             "VisHighHungerThreshold = .7; VisHighWasteThreshold = .7; VisHighFatigueThreshold = .7; "
		             "VisRestDFatigue = -.5; VisRestEndFatigue = .25; VisSafeDSec = .5; VisSafeEndSec = .75; "
		             "VisLowSecThreshold = .1; ",
		             "VisWanderCountIncreaseStep = 0; ");
		park.info.Create();
		jpog::test::WriteUnit(folder, "kiosk.ini", KIOSK);
		type = units->GetUnitType("kiosk");
		building = std::make_unique<TestBuilding>(type, 0, 0, 1.0f);
	}

	template <class T> std::unique_ptr<T> Create()
	{
		auto component = std::make_unique<T>();
		component->Initialise(*building, type->GetProperties());
		return component;
	}
	static int GetTemptation(AUnitComponent& component, Temptation::TYPES type)
	{
		Temptation temptation;
		component.AffectTemptation(temptation);
		return temptation.GetValue(type);
	}
	static PPropertyValue Get(AUnitComponent& component, const char* name)
	{
		PPropertyValue value;
		CHECK(Find(component, name).CallAccessGet(&component, value));
		return value;
	}
	static void Modify(AUnitComponent& component, const char* name, int step)
	{
		CHECK(Find(component, name).CallAccessModify(&component, PPropertyValue(step)));
	}
	// Whether the value can be decreased (1) and increased (2).
	static int CanModify(AUnitComponent& component, const char* name)
	{
		bool canDecrease = false;
		bool canIncrease = false;
		CHECK(Find(component, name).CallAccessCanModify(&component, canDecrease, canIncrease));
		return (canDecrease ? 1 : 0) + (canIncrease ? 2 : 0);
	}
	ACommonBuildingComponent& Common() { return *building->GetCommonBuildingComponent(); }

	AUnitFactoryUnitType* type = nullptr;
	std::unique_ptr<TestBuilding> building;

private:
	static ABaseAccessor& Find(AUnitComponent& component, const char* name)
	{
		// The tables of the components are made with their classes.
		if (!component.GetAccessorTable()->FindAccessor(Pooled(name)))
			AUnitComponent::InitialiseAllToshiStatics();
		ABaseAccessor* accessor = component.GetAccessorTable()->FindAccessor(Pooled(name));
		REQUIRE(accessor != nullptr);
		return *accessor;
	}
};

} // namespace

TEST_SUITE("AVisComponent")
{
	TEST_CASE_FIXTURE(Fixture, "food")
	{
		const auto food = Create<AVisFoodComponent>();
		CHECK(food->GetPrimaryVisitorDrive() == Visitor::DRIVE_HUNGER);
		CHECK(food->GetCurrentFoodType() == 0);
		CHECK(food->GetCurrentFoodCost() == 3);
		CHECK(food->GetCurrentFoodDelay() == 2.0f);
		CHECK(food->GetServiceQuality() == 0.5f);
		// It costs 10, and is worth 20 * 0.5. That makes 1 / 2 / 2 + 0.5 of 255.
		CHECK(GetTemptation(*food, Temptation::TYPE_FOOD) == 191);
		CHECK(GetTemptation(*food, Temptation::TYPE_REST) == 0);

		CHECK(CanModify(*food, "MenuName") == 2);
		Modify(*food, "MenuName", 1);
		CHECK(CanModify(*food, "MenuName") == 3);
		CHECK(Get(*food, "MainChoiceIndex").GetInteger() == 1);
		CHECK(Get(*food, "PerUseCost").GetInteger() == 5);
		CHECK(food->GetCurrentFoodQuality() == 1.0f);
		CHECK(GetTemptation(*food, Temptation::TYPE_FOOD) == 223); // (1 - 0.5 / 2) / 2 + 0.5
		Modify(*food, "MenuName", 0);
		CHECK(CanModify(*food, "MenuName") == 1);
		Modify(*food, "MenuName", -1);
		CHECK(food->GetCurrentFoodType() == 1);
	}

	TEST_CASE_FIXTURE(Fixture, "for whom the food is made")
	{
		const auto food = Create<AVisFoodComponent>();
		// Neutral comes first, then violent, non-violent and environmental.
		CHECK(Get(*food, "BonusChoiceIndex").GetInteger() == AVisitorTypeInfo::EXPERIENCE_NEUTRAL);
		CHECK(CanModify(*food, "SpecialMenuName") == 2);
		Modify(*food, "SpecialMenuName", -1);
		CHECK(Get(*food, "BonusChoiceIndex").GetInteger() == AVisitorTypeInfo::EXPERIENCE_NEUTRAL);
		for (int i = 0; i < 5; ++i)
		{
			Modify(*food, "SpecialMenuName", 1);
			CHECK(Get(*food, "BonusChoiceIndex").GetInteger() == std::min(i, 2));
		}
		CHECK(CanModify(*food, "SpecialMenuName") == 1);
		Modify(*food, "SpecialMenuName", -1);
		CHECK(Get(*food, "BonusChoiceIndex").GetInteger() == 1);
		CHECK(CanModify(*food, "SpecialMenuName") == 3);
	}

	TEST_CASE_FIXTURE(Fixture, "a visitor eats")
	{
		const auto food = Create<AVisFoodComponent>();
		// The visitor comes to see violent dinosaurs.
		float increase = 0.15f; // 0.5 * 0.1 + 0.2 * 0.5
		SUBCASE("food for everybody")
		{
		}
		SUBCASE("food for violent visitors")
		{
			Modify(*food, "SpecialMenuName", 1);
			increase *= 2.0f;
		}
		SUBCASE("food for other visitors")
		{
			Modify(*food, "SpecialMenuName", 1);
			Modify(*food, "SpecialMenuName", 1);
		}
		Guest guest;
		guest.m_afDrives[Visitor::DRIVE_HUNGER] = 0.5f;
		guest.SetExpectedPayment(10);
		food->UnitExitedPath(guest, 0);
		CHECK(guest.m_uiCash == 990);
		CHECK(guest.GetVisitorDrive(Visitor::DRIVE_HUNGER) == 0.0f);
		CHECK(guest.GetVisitorDrive(Visitor::DRIVE_WASTE) == 0.25f);
		CHECK(guest.GetVisitorDrive(Visitor::DRIVE_SATISFACTION) == doctest::Approx(0.5f + increase));
		CHECK(Get(Common(), "AvIncSat").GetFloat() == doctest::Approx(increase / 2.0f));
		CHECK(Common().GetCleanliness() < 1.0f);
		CHECK(Get(Common(), "TotalProfit").GetInteger() == 7);
	}

	TEST_CASE_FIXTURE(Fixture, "souvenirs")
	{
		const auto shop = Create<AVisShopComponent>();
		CHECK(shop->GetVisitorAttractionType(0) == Visitor::ATTRACTION_SOUVENIRS);
		CHECK(GetTemptation(*shop, Temptation::TYPE_SHOP) == 191);
		// The second one is the last.
		CHECK(CanModify(*shop, "MenuName") == 2);
		Modify(*shop, "MenuName", 1);
		CHECK(Get(*shop, "MainChoiceIndex").GetInteger() == 2);
		CHECK(Get(*shop, "PerUseCost").GetInteger() == 7);
		CHECK(CanModify(*shop, "MenuName") == 3);
		Modify(*shop, "MenuName", 1);
		CHECK(Get(*shop, "MainChoiceIndex").GetInteger() == 1);
		CHECK(CanModify(*shop, "MenuName") == 1);
		Modify(*shop, "MenuName", 1);
		CHECK(Get(*shop, "MainChoiceIndex").GetInteger() == 1);
		Modify(*shop, "MenuName", -1);
		Modify(*shop, "MenuName", -1);
		Modify(*shop, "MenuName", -1);
		CHECK(Get(*shop, "MainChoiceIndex").GetInteger() == 0);
	}

	TEST_CASE_FIXTURE(Fixture, "umbrellas")
	{
		const auto shop = Create<AVisShopComponent>();
		Guest guest;
		TestUnit walker;
		CHECK(shop->GetPathExitDelay(walker, 0) == 0.0f);
		jpog::test::g_eWeather = AWeatherManager::WEATHER_HEAVY_RAIN;
		REQUIRE(guest.IsRainingAndNeedUmbrella());
		shop->SetUpgradeUmbrellas(PPropertyValue(true));
		CHECK(shop->GetPathExitDelay(guest, 0) == 1.0f);
		guest.SetExpectedPayment(10);
		shop->UnitExitedPath(guest, 0);
		CHECK_FALSE(guest.IsRainingAndNeedUmbrella());
		CHECK(guest.m_uiCash == 990);
		CHECK(guest.GetVisitorDrive(Visitor::DRIVE_SATISFACTION) == doctest::Approx(0.6f));
	}

	TEST_CASE_FIXTURE(Fixture, "toilets")
	{
		const auto toilet = Create<AVisWasteComponent>();
		CHECK(toilet->GetPathCodeForName(Pooled("maleonly")) == 0);
		CHECK(toilet->GetPathCodeForName(Pooled("FemaleOnly")) == 1);
		CHECK(toilet->GetPathCodeForName(Pooled("Toilet")) == 2);
		CHECK(toilet->GetPathCodeForName(Pooled("Exit")) == -1);
		CHECK(GetTemptation(*toilet, Temptation::TYPE_WASTE) == 191);
		Guest guest;
		const bool isMale = guest.IsVisitorMale();
		CHECK(toilet->IsPathAllowed(guest, 0) == isMale);
		CHECK(toilet->IsPathAllowed(guest, 1) == !isMale);
		CHECK(toilet->IsPathAllowed(guest, 2));
		CHECK(toilet->GetPathExitDelay(guest, 1) == 0.0f);
		CHECK(toilet->GetPathExitDelay(guest, 2) == 5.0f);

		guest.m_afDrives[Visitor::DRIVE_WASTE] = 0.5f;
		guest.SetExpectedPayment(10);
		toilet->UnitExitedPath(guest, 1);
		CHECK(guest.m_uiCash == 1000);
		toilet->UnitExitedPath(guest, 2);
		CHECK(guest.m_uiCash == 990);
		CHECK(guest.GetVisitorDrive(Visitor::DRIVE_WASTE) == 0.0f);
		CHECK(guest.GetVisitorDrive(Visitor::DRIVE_SATISFACTION) == doctest::Approx(0.65f));
	}

	TEST_CASE_FIXTURE(Fixture, "resting and hiding")
	{
		Guest guest;
		const auto rest = Create<AVisRestComponent>();
		CHECK(GetTemptation(*rest, Temptation::TYPE_REST) == 255);
		guest.m_afDrives[Visitor::DRIVE_FATIGUE] = 0.25f;
		CHECK(rest->IsPathExitUnlocked(guest, 0));
		guest.m_afDrives[Visitor::DRIVE_FATIGUE] = 1.0f;
		CHECK_FALSE(rest->IsPathExitUnlocked(guest, 0));
		CHECK_FALSE(rest->IsPathExitUnlocked(TestUnit(), 0)); // only visitors ever leave

		const auto shelter = Create<AVisShelterComponent>();
		CHECK(GetTemptation(*shelter, Temptation::TYPE_SAFE) == 255);
		CHECK(shelter->GetPathExitDelay(guest, 0) == 1.0f);
		guest.m_afDrives[Visitor::DRIVE_SECURITY] = 0.25f;
		CHECK_FALSE(shelter->IsPathExitUnlocked(guest, 0));
		guest.m_afDrives[Visitor::DRIVE_SECURITY] = 0.75f;
		CHECK(shelter->IsPathExitUnlocked(guest, 0));
		CHECK(shelter->IsPathExitUnlocked(TestUnit(), 0));
	}

	TEST_CASE_FIXTURE(Fixture, "a full shelter attracts nobody")
	{
		building.reset();
		building = std::make_unique<TestBuilding>(type, 8, 8, 1.0f);
		const auto shelter = Create<AVisShelterComponent>();
		CHECK(GetTemptation(*shelter, Temptation::TYPE_SAFE) == 0);
	}

	TEST_CASE_FIXTURE(Fixture, "saving")
	{
		const auto food = Create<AVisFoodComponent>();
		Modify(*food, "MenuName", 1);
		Modify(*food, "SpecialMenuName", 1);
		const auto otherFood = Create<AVisFoodComponent>();
		jpog::test::CheckSaved(*food, *otherFood);
		CHECK(otherFood->GetCurrentFoodType() == 1);
		CHECK(Get(*otherFood, "BonusChoiceIndex").GetInteger() == 0);

		const auto shop = Create<AVisShopComponent>();
		Modify(*shop, "MenuName", 1);
		const auto otherShop = Create<AVisShopComponent>();
		jpog::test::CheckSaved(*shop, *otherShop);
		CHECK(Get(*otherShop, "MainChoiceIndex").GetInteger() == 2);
	}

	TEST_CASE_FIXTURE(Fixture, "the original's saves")
	{
		if (!jpog::test::OriginalPark::IsAvailable())
			return;
		const auto check = [](const char* name, AVisComponent& component)
		{
			CHECK(jpog::test::CheckOriginalSaves(
			          name, [&](ASaveData& data) { component.Deserialise(data); },
			          [&](ASaveData& data) { component.Serialise(data); }) > 0);
		};
		check("AVisFoodComponent", *Create<AVisFoodComponent>());
		check("AVisShopComponent", *Create<AVisShopComponent>());
		check("AVisWasteComponent", *Create<AVisWasteComponent>());
		check("AVisRestComponent", *Create<AVisRestComponent>());
		check("AVisShelterComponent", *Create<AVisShelterComponent>());
	}
}

TEST_CASE("AAuxAestheticComponent: sends units through the building")
{
	jpog::test::BuildingFixture fixture("jpog_decoration_tests");
	WriteUnit(fixture.folder, "bird.ini", "Unit { TClass = TestUnit; }\n");
	const auto update = [&](int path)
	{
		AnimatedBuilding& building = fixture.CreateBuilding(
		    "Building { Capacity = 3; NumExits = 1; Exit[0] { Type = Interior; }\n"
		    "NumInteriorNetworks = 1; Network[0] { Name = aux; NumPaths = 1; Path[0] { FromExit = 0; } } }\n"
		    "NumPlayItems = 1; PlayCheckPeriod = 5; PlayCheckChance = 1;\n"
		    "PlayItem[0] { UnitType = bird; PathNum = " +
		    std::to_string(path) + "; }\n");
		AAuxAestheticComponent component;
		component.Initialise(building, building.GetTypeInfo()->GetProperties());
		fixture.park.time.IncrementTime(4.0f, true);
		component.UpdateControl(4.0f);
		const AUnit* const last = fixture.manager->GetUnitList().End()->Prev();
		CHECK(last == &building);
		fixture.park.time.IncrementTime(2.0f, true);
		component.UpdateControl(2.0f);
		component.UpdateControl(0.0f); // only once
		return static_cast<AUnit*>(fixture.manager->GetUnitList().End()->Prev());
	};
	SUBCASE("along a path")
	{
		AUnit* bird = update(0);
		CHECK(bird->GetTypeInfo() == fixture.manager->GetUnitType("bird"));
		CHECK_FALSE(bird->IsDying());
	}
	SUBCASE("without the path")
	{
		CHECK(update(3)->IsDying());
	}
}

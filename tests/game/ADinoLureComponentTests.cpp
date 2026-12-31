// A building that attracts dinosaurs with gas. Expected values are worked out by hand.

#include "game/ADinoLureComponent.h"
#include "game/AParkManager.h"
#include "game/AParkTime.h"
#include "game/APlayerInfo.h"
#include "game/JeepPark.h"
#include "game/SaveFixture.h"
#include "ppropertyparser/PPropertyValue.h"

#include <doctest/doctest.h>
#include <string>

using Toshi::TVector3;

namespace
{

struct Park : jpog::test::JeepPark
{
	Park()
	{
		ADinoLureComponent::m_sClass.InitialiseStatic();
		AddConstants("AutoLureNoDinosInRangeWaitTime = 10; ", "AutoLureEmitCost = 30; ");
		jpog::test::WriteUnit(folder, "lure.ini",
		                      "Unit { TClass = AnimatedBuilding; FootprintX = 1; FootprintY = 1; }\n"
		                      "Traits { Health = 100; }\nAnimations { Model = raptor; }\n"
		                      "Building { Capacity = 0; NumComponents = 1; "
		                      "Component[0] { Type = ADinoLureComponent; } }\n");
		lure = CreateLure();
		AParkManager::GetPlayerInfo()->SetInitialMoney(100);
	}

	ADinoLureComponent* CreateLure()
	{
		AUnit* unit = units->CreateUnit("lure", TVector3(40.0f, 0.0f, 40.0f), TVector3(0.0f, 0.0f, 1.0f));
		REQUIRE(unit != nullptr);
		auto* component = static_cast<ADinoLureComponent*>(
		    static_cast<AUnitBuilding*>(unit)->GetComponent(ADinoLureComponent::m_sClass));
		REQUIRE(component != nullptr);
		return component;
	}

	bool IsOn() const
	{
		bool canDecrease = false;
		bool canIncrease = false;
		lure->CanChangeDispenseState(canDecrease, canIncrease);
		return !canIncrease;
	}
	static int GetMoney() { return AParkManager::GetPlayerInfo()->GetPlayerMoney(); }

	ADinoLureComponent* lure;
};

} // namespace

TEST_SUITE("ADinoLureComponent")
{
	TEST_CASE("its settings")
	{
		Park park;
		PPropertyValue value;
		park.lure->GetMonthlyCost(value);
		CHECK(value.GetInteger() == 30);
		const auto getState = [&]
		{
			park.lure->GetEmitState(value);
			return value.GetInteger();
		};
		CHECK(getState() == 3); // automatic
		park.lure->ModifyEmitState(PPropertyValue(1));
		CHECK(getState() == 0);
		park.lure->ModifyEmitState(PPropertyValue(1));
		CHECK(getState() == 1);
		park.lure->ModifyEmitState(PPropertyValue(-1));
		park.lure->ModifyEmitState(PPropertyValue(-1));
		CHECK(getState() == 3);
	}

	TEST_CASE("by itself it starts when no dinosaurs that like it are near")
	{
		Park park;
		TestDinosaur& herbivore = park.Create("steg", TVector3(50.0f, 0.0f, 40.0f));
		for (int i = 0; i < 3; ++i)
			park.lure->UpdateControl(7.0f);
		CHECK_FALSE(park.IsOn());
		park.lure->ModifyGasState(PPropertyValue(1)); // is already for herbivores
		park.lure->ModifyGasState(PPropertyValue(0));
		park.lure->UpdateControl(7.0f);
		CHECK_FALSE(park.IsOn());
		park.lure->UpdateControl(7.0f); // 14 s
		CHECK(park.IsOn());
		CHECK(Park::GetMoney() == 70);
		park.lure->UpdateControl(7.0f);
		CHECK_FALSE(herbivore.IsNearLure()); // it is for the others
	}

	TEST_CASE("dinosaurs notice it for ten days")
	{
		Park park;
		TestDinosaur& herbivore = park.Create("steg", TVector3(50.0f, 0.0f, 40.0f));
		TestDinosaur& carnivore = park.Create("raptor", TVector3(60.0f, 0.0f, 40.0f));
		park.lure->Command_EmitGasNow();
		CHECK(park.IsOn());
		park.lure->Command_EmitGasNow(); // costs nothing now
		CHECK(Park::GetMoney() == 70);
		park.lure->UpdateControl(7.0f);
		CHECK(herbivore.IsNearLure());
		CHECK_FALSE(carnivore.IsNearLure());
		AParkTime& time = *AParkManager::GetParkTime();
		const float start = time.GetTotalGameDays();
		while (time.GetTotalGameDays() < start + 9.5f)
			time.IncrementTime(0.1f, true);
		park.lure->UpdateControl(7.0f);
		CHECK(park.IsOn());
		while (time.GetTotalGameDays() < start + 10.0f)
			time.IncrementTime(0.1f, true);
		park.lure->UpdateControl(7.0f);
		CHECK_FALSE(park.IsOn());
	}

	TEST_CASE("once a month, if there is money")
	{
		Park park;
		park.lure->Command_EmitGas(); // still the month in which it was built
		CHECK_FALSE(park.IsOn());
		AParkTime& time = *AParkManager::GetParkTime();
		const unsigned int month = time.GetCalanderMonth();
		while (time.GetCalanderMonth() == month)
			time.IncrementTime(1.0f, true);
		AParkManager::GetPlayerInfo()->SetInitialMoney(29);
		park.lure->Command_EmitGas();
		CHECK_FALSE(park.IsOn());
		AParkManager::GetPlayerInfo()->SetInitialMoney(30);
		park.lure->Command_EmitGas();
		CHECK(park.IsOn());
		CHECK(Park::GetMoney() == 0);
	}

	TEST_CASE("saving")
	{
		Park park;
		park.lure->ModifyGasState(PPropertyValue(0));
		park.lure->Command_EmitGasNow();
		const std::string text = jpog::test::CheckSaved<AUnitComponent>(*park.lure, *park.CreateLure());
		CHECK(text.find("m_eLureType = 1") != std::string::npos);
		CHECK(text.find("m_uiLastMonthEmitted") != std::string::npos);
	}
}

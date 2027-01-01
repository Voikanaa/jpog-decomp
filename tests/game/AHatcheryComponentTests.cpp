// A building that hatches dinosaurs. Expected values are worked out by hand.

#include "game/AHatcheryComponent.h"
#include "game/AParkManager.h"
#include "game/AParkTime.h"
#include "game/APlayerInfo.h"
#include "game/BuildingFixture.h"
#include "game/OriginalSaves.h"
#include "game/SaveFixture.h"
#include "game/SpeciesPark.h"
#include "game/TestDinosaur.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/math/TMath.h"

#include <doctest/doctest.h>
#include <filesystem>
#include <memory>

using jpog::test::g_aEvents;
using Toshi::TMath;

namespace
{

enum Species : int
{
	STEG,
	BRACH,
	RAPTOR,
	TREX
};

class TestHatchery : public AHatcheryComponent
{
public:
	using AHatcheryComponent::Imp_UpdateControl;
};

struct Fixture : jpog::test::DinosaurPark
{
	Fixture()
	{
		AddConstants("DinoGrowPeriod = 4; DinoBatchReleasePeriod = 2; ", "");
		AHatcheryComponent::m_sClass.InitialiseStatic();
		AnimatedBuilding::m_sClass.InitialiseStatic();
		folder.Write("Data/Models/tower.tmd", jpog::test::MakeModel(jpog::test::MakeSkeleton()));
		jpog::test::WriteUnit(folder, "tower.ini",
		                      "Unit { TClass = AnimatedBuilding; FootprintX = 4; FootprintY = 2; }\n"
		                      "Animations { Model = tower; }\n"
		                      "Building { NumComponents = 1; Component[0] { Type = AHatcheryComponent; } }\n");
		for (int i = STEG; i <= TREX; ++i)
			Dino(i).SetDNA(i == TREX ? 40 : 100); // too little for this one
		building = static_cast<AnimatedBuilding*>(
		    units->CreateUnit("tower", Toshi::TVector3(10.0f, 0.0f, 20.0f), Toshi::TVector3(0.0f, 0.0f, 1.0f)));
		REQUIRE(building != nullptr);
		building->SetVar(0, 1.0f); // health
		hatchery = static_cast<AHatcheryComponent*>(building->GetComponent(AHatcheryComponent::m_sClass));
		REQUIRE(hatchery != nullptr);
		AParkManager::GetPlayerInfo()->SetInitialMoney(100000);
		g_aEvents.clear();
	}
	~Fixture() { units->DestroyAllUnits(); }

	int Money() { return AParkManager::GetPlayerInfo()->GetPlayerMoney(); }
	void Wait(float time)
	{
		AParkManager::GetParkTime()->IncrementTime(time, true);
		static_cast<TestHatchery*>(hatchery)->Imp_UpdateControl(time);
	}
	float Progress()
	{
		PPropertyValue value;
		hatchery->GetProgress(value);
		return value.GetFloat();
	}
	int Population(int type) { return Dino(type).GetPopulation(); }

	AnimatedBuilding* building;
	AHatcheryComponent* hatchery;
};

} // namespace

TEST_SUITE("AHatcheryComponent")
{
	TEST_CASE_FIXTURE(Fixture, "chooses a class and a species")
	{
		CHECK(hatchery->GetMaxDinoTypes() == 4);
		CHECK(hatchery->GetCurrentDinoType() == STEG);
		CHECK(hatchery->IsValidCurrentDinoType());
		bool canDecrease = true;
		bool canIncrease = false;
		hatchery->CanModifyCurrentDinoClass(canDecrease, canIncrease);
		CHECK_FALSE(canDecrease);
		CHECK(canIncrease);
		const PPropertyValue next(1);
		hatchery->ModifyCurrentDinoClass(next);
		CHECK(hatchery->GetCurrentDinoType() == BRACH);
		hatchery->CanModifyCurrentDinoType(canDecrease, canIncrease); // the only one of its class
		CHECK_FALSE(canDecrease);
		CHECK_FALSE(canIncrease);
		hatchery->ModifyCurrentDinoClass(next);
		hatchery->ModifyCurrentDinoClass(next);
		CHECK(hatchery->GetCurrentDinoType() == -1); // the DNA isn't enough
		CHECK(hatchery->GetCurrentDinoInfo() == nullptr);
		hatchery->CanModifyCurrentDinoNumber(canDecrease, canIncrease);
		CHECK_FALSE(canIncrease);

		Dino(TREX).SetDNA(60);
		hatchery->RefreshDinoType();
		CHECK(hatchery->GetCurrentDinoType() == TREX);
	}

	TEST_CASE_FIXTURE(Fixture, "without a species it looks in all classes, once")
	{
		for (int i = STEG; i <= TREX; ++i)
			Dino(i).SetDNA(0);
		hatchery->RefreshDinoType();
		CHECK(hatchery->GetCurrentDinoType() == -1);
		Dino(RAPTOR).SetDNA(100);
		hatchery->RefreshDinoType();
		CHECK(hatchery->GetCurrentDinoType() == -1); // not any more
	}

	TEST_CASE_FIXTURE(Fixture, "pays for dinosaurs and refunds them")
	{
		const int price = Dino(STEG).GetProductionCost(false);
		REQUIRE(price > 0);
		hatchery->SetCurrentDinoNumber(PPropertyValue(3));
		CHECK(hatchery->GetNumberDemanded() == 3);
		CHECK(Money() == 100000 - 3 * price);
		hatchery->ModifyCurrentDinoNumber(PPropertyValue(-1));
		CHECK(hatchery->GetNumberDemanded() == 2);
		CHECK(Money() == 100000 - 2 * price);
		hatchery->SetCurrentDinoNumber(PPropertyValue(6)); // too many
		CHECK(hatchery->GetNumberDemanded() == 2);
		hatchery->SetCurrentDinoNumber(PPropertyValue(4.5f));
		CHECK(hatchery->GetNumberDemanded() == 5);
		hatchery->SetDinoProductionEnabled(false);
		CHECK(hatchery->GetNumberDemanded() == 0);
		CHECK(Money() == 100000);
		CHECK_FALSE(hatchery->IsDinoProductionEnabled());
	}

	TEST_CASE_FIXTURE(Fixture, "hatches one after the other")
	{
		hatchery->ModifyNotifyMode(PPropertyValue(1));
		const float period = Dino(STEG).GetIncubationPeriod(false);
		REQUIRE(period > 4.0f);
		hatchery->SetCurrentDinoNumber(PPropertyValue(3));
		CHECK(Progress() == 0.0f);
		Wait(period / 2.0f);
		CHECK(Progress() == doctest::Approx(0.5f));
		CHECK(Population(STEG) == 0);

		Wait(period / 2.0f);
		CHECK(Population(STEG) == 1);
		CHECK(hatchery->GetNumberDemanded() == 2);
		CHECK(g_aEvents == std::vector<int>{0x32});
		CHECK(Progress() == 0.0f);

		// The park is full after the second, so the third is not made.
		Wait(period);
		CHECK(Population(STEG) == 2);
		Wait(period);
		CHECK(Population(STEG) == 2);
		CHECK(hatchery->GetNumberDemanded() == 0);
	}

	TEST_CASE_FIXTURE(Fixture, "dinosaurs grow before they leave")
	{
		TestDinosaur& dinosaur = Create("steg");
		CHECK(hatchery->IsPathEntryUnlocked(dinosaur, 0));
		const float period = Dino(STEG).GetIncubationPeriod(false);
		hatchery->SetCurrentDinoNumber(PPropertyValue(1));
		Wait(period);
		CHECK_FALSE(hatchery->IsPathEntryUnlocked(dinosaur, 0));
		CHECK(hatchery->IsPathEntryUnlocked(dinosaur, 1));
		Wait(4.0f);
		CHECK(hatchery->IsPathEntryUnlocked(dinosaur, 0));
		CHECK(hatchery->GetPathCodeForName(Toshi::TPCString()) == 0);
	}

	TEST_CASE_FIXTURE(Fixture, "growth accelerator")
	{
		const float period = Dino(STEG).GetIncubationPeriod(false);
		const float fastPeriod = Dino(STEG).GetIncubationPeriod(true);
		REQUIRE(fastPeriod < period);
		hatchery->SetCurrentDinoNumber(PPropertyValue(1));
		Wait(period / 2.0f);
		hatchery->SetGrowthAccelerator(PPropertyValue(true));
		CHECK(hatchery->GetGrowthAcceleratorActive());
		CHECK(Progress() == doctest::Approx(0.5f));
		Wait(fastPeriod / 2.0f + 0.01f);
		CHECK(Population(STEG) == 1);
	}

	TEST_CASE_FIXTURE(Fixture, "keeps up a population")
	{
		hatchery->SetDinoPopControlEnabled(true);
		hatchery->SetPopControlledType(RAPTOR, 1);
		Wait(0.0f);
		CHECK(hatchery->GetCurrentDinoType() == RAPTOR);
		CHECK(hatchery->GetNumberDemanded() == 1);
		Wait(Dino(RAPTOR).GetIncubationPeriod(false));
		CHECK(Population(RAPTOR) == 1);
		AUnit* raptor = nullptr;
		Toshi::TNodeList<AUnit>& list = units->GetUnitList();
		for (AUnit* unit = list.Begin(); unit != list.End(); unit = unit->Next())
			if (unit->IsA(TestDinosaur::m_sClass))
				raptor = unit;
		REQUIRE(raptor != nullptr);
		raptor->SetVar(AActiveUnit::VAR_HEALTH, 1.0f);
		Wait(100.0f);
		CHECK(hatchery->GetNumberDemanded() == 0); // there are enough
		CHECK(Money() == 100000);                  // free

		AHatcheryComponent other;
		const std::string text = jpog::test::CheckSaved<AUnitComponent>(*hatchery, other);
		CHECK(text.find("CurrDinoPopList") != std::string::npos);

		raptor->SetVar(AActiveUnit::VAR_HEALTH, 0.0f);
		Wait(0.0f);
		CHECK(hatchery->GetNumberDemanded() == 1); // a new one
	}

	TEST_CASE("loads and saves the original's")
	{
		if (!jpog::test::OriginalPark::IsAvailable())
			return;
		jpog::test::OriginalPark park;
		AHatcheryComponent::m_sClass.InitialiseStatic();
		std::unique_ptr<AUnitComponent> component;
		const int count = jpog::test::CheckOriginalSaves(
		    "AHatcheryComponent",
		    [&](ASaveData& data)
		    {
			    component = std::make_unique<AHatcheryComponent>();
			    CHECK(component->Deserialise(data));
		    },
		    [&](ASaveData& data) { CHECK(component->Serialise(data)); },
		    "^\\t*UnitPtr = "); // the units aren't there
		CHECK(count == 8);
	}
}

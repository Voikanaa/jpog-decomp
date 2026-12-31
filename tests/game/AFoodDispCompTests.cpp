// A building that feeds dinosaurs. Expected values are worked out by hand.

#include "game/AConstants.h"
#include "game/ADynamicsSteer.h"
#include "game/AFoodDispComp.h"
#include "game/AParkManager.h"
#include "game/APlayerInfo.h"
#include "game/AUnitFood.h"
#include "game/Airfield.h"
#include "game/SaveFixture.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/render/DefineClass.h"

#include <doctest/doctest.h>
#include <string>

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TVector3;

namespace
{

// Without the effects of its animations.
class TestBale : public AUnitFood
{
public:
	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

protected:
	void LoadINX() override {}

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_DEFINE_CLASS(TestBale, AUnitFood)

struct FoodPark : jpog::test::Airfield
{
	explicit FoodPark(const std::string& settings = "ThrowUnits = 1; ThrowInitialSpeed = 5; ThrowInitialUp = 1;")
	{
		AUnitFood::m_sClass.InitialiseStatic();
		AFoodDispComp::m_sClass.InitialiseStatic();
		jpog::test::WriteUnit(folder, "bale.ini",
		                      "Unit { TClass = TestBale; }\nTraits { Health = 100; }\n"
		                      "UnitSpecific { Friction = 0.5; }\nAnimations { Model = tower; }\n");
		building = &CreateBuilding("Building { Capacity = 3; NumComponents = 1;\n"
		                           "Component[0] { Type = AFoodDispComp; NumFoodTypes = 2; NumReleased = 2; "
		                           "MaxReleasedForTrigger = 4; MaxReleasedHardLimit = 5; " +
		                               settings +
		                               "\nFood[0] { CodeName = bale; Cost = 3; Delay = 2; }\n"
		                               "Food[1] { CodeName = goat; Cost = 5; Delay = 4; } } }\n",
		                           TVector3(0.0f, 0.0f, 1.0f), TVector3(80.0f, -4.0f, 80.0f));
		food = static_cast<AFoodDispComp*>(building->GetComponent(AFoodDispComp::m_sClass));
		REQUIRE(food != nullptr);
		AParkManager::GetPlayerInfo()->SetInitialMoney(1000);
	}

	AnimatedBuilding* building;
	AFoodDispComp* food;
};

} // namespace

TEST_SUITE("AFoodDispComp" * doctest::skip(JPOG_TEST_TERRAIN == 0))
{
	TEST_CASE("its settings")
	{
		FoodPark park;
		CHECK(park.food->GetCurrentFoodCost() == 3);
		CHECK(park.food->GetCurrentFoodDelay() == 2.0f);
		CHECK(park.food->GetFrequency() == 0.5f);
		bool canDecrease = true;
		bool canIncrease = false;
		park.food->CanModifyFoodType(canDecrease, canIncrease);
		CHECK_FALSE(canDecrease);
		CHECK(canIncrease);
		PPropertyValue one(1);
		park.food->ModifyFoodType(one);
		park.food->ModifyFoodType(one); // no more
		CHECK(park.food->GetCurrentFoodType() == 1);
		CHECK(park.food->GetCurrentFoodCost() == 5);
		park.food->CanModifyDispenseMode(canDecrease, canIncrease);
		CHECK(canDecrease); // automatic
		CHECK_FALSE(canIncrease);
		park.food->CanDispenseNow(canDecrease, canIncrease);
		CHECK(canIncrease);
	}

	TEST_CASE("it throws bales until there are enough")
	{
		FoodPark park;
		const auto count = [&] { return park.manager->GetNumUnits("bale"); };
		park.food->ReleaseFood();
		CHECK(count() == 2);
		park.food->ReleaseFood();
		CHECK(count() == 4);
		park.food->ReleaseFood();
		CHECK(count() == 5); // the limit
		park.food->ReleaseFood();
		CHECK(count() == 5);
		bool canDecrease = true;
		bool canIncrease = true;
		park.food->CanDispenseNow(canDecrease, canIncrease);
		CHECK_FALSE(canIncrease);

		AUnit* bale = nullptr;
		Toshi::TNodeList<AUnit>& units = park.manager->GetUnitList();
		for (AUnit* unit = units.Begin(); unit != units.End(); unit = unit->Next())
			if (unit->IsA(AUnitFood::m_sClass))
				bale = unit;
		REQUIRE(bale != nullptr);
		CHECK(bale->GetSteer().IsA(ADynamicsSteer::m_sClass));
		CHECK(bale->GetSteer().GetPosition().x == 80.0f);
		CHECK(AParkManager::GetPlayerInfo()->GetPlayerMoney() == 985);
		park.manager->DestroyAllUnits();
	}
}

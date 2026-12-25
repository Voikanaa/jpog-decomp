#include "game/ADoorAnimation.h"
#include "game/AHelipadEntranceComponent.h"
#include "game/AUnitManager.h"
#include "game/Airfield.h"
#include "game/OriginalSaves.h"
#include "game/SaveFixture.h"

#include <doctest/doctest.h>

using jpog::test::TestHelicopter;
using Toshi::TVector3;

namespace
{

struct EntranceField : jpog::test::Airfield
{
	EntranceField()
	{
		building = &CreateBuilding("Building { Capacity = 3; NumComponents = 1;\n"
		                           "Component[0] { Type = AHelipadEntranceComponent; MainDoorAnim = 0; }\n"
		                           "NumBuildingAnimations = 1; Anim[0] { Type = ADoorAnimation; Num = 2; } }\n",
		                           TVector3(0.0f, 0.0f, 1.0f), TVector3(80.0f, -4.0f, 80.0f));
		entrance = static_cast<AHelipadEntranceComponent*>(building->GetComponent(AHelipadEntranceComponent::m_sClass));
		REQUIRE(entrance);
	}
	// The helicopter that brings visitors.
	TestHelicopter* FindHelicopter()
	{
		Toshi::TNodeList<AUnit>& units = manager->GetUnitList();
		for (AUnit* unit = units.Begin(); unit != units.End(); unit = unit->Next())
			if (unit->IsHelicopter() && !unit->IsDying())
				return static_cast<TestHelicopter*>(unit);
		return nullptr;
	}

	AnimatedBuilding* building;
	AHelipadEntranceComponent* entrance;
};

} // namespace

TEST_SUITE("AHelipadEntranceComponent" * doctest::skip(JPOG_TEST_TERRAIN == 0))
{
	TEST_CASE("a helicopter for each arrival")
	{
		EntranceField field;
		CHECK_FALSE(field.entrance->IsArrivalInProgress());
		field.entrance->InitiateArrival(3, 50);
		CHECK(field.entrance->IsArrivalInProgress());
		TestHelicopter* helicopter = field.FindHelicopter();
		REQUIRE(helicopter);
		CHECK(field.manager->GetNumUnits("viscopt") == 1);
		CHECK(helicopter->GetDepot() == field.building);

		// While the park is open it can go on.
		helicopter->SetState(5);
		field.entrance->UpdateParkState(AParkManager::PARK_OPEN);
		CHECK(field.entrance->IsArrivalInProgress());
		CHECK(helicopter->GetState() == 5);
		SUBCASE("the park closes")
		{
			field.entrance->UpdateParkState(AParkManager::PARK_CLOSING);
			CHECK_FALSE(field.entrance->IsArrivalInProgress());
			CHECK(helicopter->GetState() == 0); // turns back
			helicopter->SetState(5);
			field.entrance->UpdateParkState(AParkManager::PARK_EMERGENCY);
			CHECK(helicopter->GetState() == 5); // not its helicopter any more
		}
		SUBCASE("the entrance is demolished")
		{
			field.manager->DestroyUnit(field.building);
			field.manager->ForceRemoveDyingUnits();
			CHECK(helicopter->GetState() == 0);
		}
		SUBCASE("saving")
		{
			const std::string text = SaveText(field.folder, [&](ASaveData& data) { field.entrance->Serialise(data); });
			CHECK(text.find("CurrentNumVis = 3;") != std::string::npos);
			CHECK(text.find("UnitPtr = " + std::to_string(helicopter->GetUID()) + "u;") != std::string::npos);
		}
	}

	TEST_CASE("the main doors")
	{
		EntranceField field;
		auto& door = static_cast<ADoorAnimation&>(field.building->GetBuildingAnimation(0));
		const auto pass = [&]
		{
			for (int i = 0; i < 10; ++i)
			{
				field.Animate(*field.building, 0.5f);
				door.Update(0.5f);
			}
		};
		field.entrance->UpdateParkState(AParkManager::PARK_OPEN);
		pass();
		CHECK(door.IsFinishedRaising());
		field.entrance->UpdateParkState(AParkManager::PARK_CLOSING);
		pass();
		CHECK(door.IsFinishedLowering());
		field.entrance->UpdateParkState(AParkManager::PARK_CLOSED); // no change
		CHECK(door.IsFinishedLowering());
		field.entrance->UpdateParkState(AParkManager::PARK_EMERGENCY);
		pass();
		CHECK(door.IsFinishedRaising());
	}

	TEST_CASE("the original's saves")
	{
		if (!std::filesystem::exists(std::filesystem::path(JPOG_ORIGINAL_DIR) / "Data/Missions/Islands"))
			return;
		EntranceField field;
		CHECK(jpog::test::CheckOriginalSaves(
		          "AHelipadEntranceComponent", [&](ASaveData& data) { field.entrance->Deserialise(data); },
		          [&](ASaveData& data) { field.entrance->Serialise(data); }, "UnitPtr") > 0);
	}
}

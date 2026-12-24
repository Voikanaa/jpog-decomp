// What visitors like.

#include "game/AActionValues.h"
#include "game/ADebugProfile.h"
#include "game/AExperienceModifiers.h"
#include "game/AVisitorTemptation.h"

#include <doctest/doctest.h>

TEST_CASE("AActionValues: values and names")
{
	AActionValues& values = AActionValues::GetActionValues();
	CHECK(AActionValues::GetID("rest") == AActionValues::ACTION_REST);
	CHECK(AActionValues::GetID("feeding_meat") == AActionValues::ACTION_FEEDING_MEAT);
	CHECK(AActionValues::GetID("Rest") == -1);
	CHECK(AActionValues::GetName(AActionValues::ACTION_IDLE_WANDER) == "idle_wander");
	CHECK(values.GetValue(AActionValues::ACTION_FEEDING_MEAT, AQualities::QUALITY_VIOLENT) == 0.8f);
	CHECK(values.GetValue(AActionValues::ACTION_CALL_ANGRY, AQualities::QUALITY_NON_VIOLENT) == 0.65f);
	CHECK(values.GetValue(AActionValues::ACTION_IDLE_WANDER, AQualities::QUALITY_ENVIRONMENTAL) == 0.2f);
	CHECK(values.GetStyle(AActionValues::ACTION_CALL_ANGRY) == AActionValues::ACTION_STYLE_1);
	CHECK(values.GetStyle(AActionValues::ACTION_PLAY) == AActionValues::ACTION_STYLE_0);
	CHECK(values.GetMessageId(AActionValues::ACTION_FEEDING_MEAT) == 4201);
	CHECK(values.GetMessageId(AActionValues::ACTION_IDLE_WANDER) == 4221);
}

TEST_CASE("AExperienceModifierSet: modifiers")
{
	const float values[2][3] = {{1.0f, 2.0f, 3.0f}, {4.0f, 5.0f, 6.0f}};
	AExperienceModifierSet set(2, values);
	CHECK(set.GetNumModifiers() == 2);
	CHECK(set.GetModifier(1)->GetValue(2) == 6.0f);
	set.SetModifier(1, values[0]);
	CHECK(set.GetModifier(1)->GetValue(AQualities::QUALITY_NON_VIOLENT) == 2.0f);
	CHECK(AExperienceModifierSet(3).GetNumModifiers() == 3);
}

TEST_CASE("AVisitorTemptation: values")
{
	using Temptation = AVisitorTemptation;
	Temptation place;
	CHECK(Temptation::GetMaxValue() == 255);
	place.SetValue(Temptation::TYPE_FOOD, 300);
	place.SetValue(Temptation::TYPE_EXIT, 100);
	place.SetValue(Temptation::TYPE_REST, -5);
	CHECK(place.GetValue(Temptation::TYPE_FOOD) == 255);
	CHECK(place.GetValue(Temptation::TYPE_REST) == 0);
	place.SetValueIfHigher(Temptation::TYPE_EXIT, 50);
	CHECK(place.GetValue(Temptation::TYPE_EXIT) == 100);
	place.SetValueIfHigher(Temptation::TYPE_REST, 0.5f); // 127.5
	CHECK(place.GetValue(Temptation::TYPE_REST) == 127);

	Temptation road;
	CHECK(road.AddEffect(place, 30, true));
	CHECK(road.GetValue(Temptation::TYPE_FOOD) == 225);
	CHECK(road.GetValue(Temptation::TYPE_EXIT) == 0);
	CHECK(road.AddEffect(place, 30, false));
	CHECK(road.GetValue(Temptation::TYPE_EXIT) == 70);
	CHECK(!road.AddEffect(place, 31, false));

	bool hasDropped = true;
	CHECK(road.Set(place, hasDropped));
	CHECK(!hasDropped);
	CHECK(!road.Set(place, hasDropped));
	place.SetValue(Temptation::TYPE_EXIT, 1);
	CHECK(road.Set(place, hasDropped));
	CHECK(hasDropped);
	road = Temptation();
	CHECK(road.GetValue(Temptation::TYPE_FOOD) == 0);
	place.DebugPrint();
}

TEST_CASE("AVisitorTemptationRef: a building or a road")
{
	AVisitorTemptationRef reference;
	CHECK(reference.IsNullTemptation());
	const AVisitorTemptation temptation;
	int place = 0; // the references only keep the pointers
	auto* building = reinterpret_cast<AUnitBuilding*>(&place);
	auto* segment = reinterpret_cast<ARoadSegment*>(&place);
	auto* point = reinterpret_cast<ARoadPoint*>(&place);
	reference.AssignBuildingTemptation(&temptation, building);
	CHECK(!reference.IsNullTemptation());
	CHECK(reference.GetTemptation() == &temptation);
	CHECK(reference.GetBuilding() == building);
	CHECK(reference.GetDistance() == 1);
	reference.AssignRoadTemptation(&temptation, segment, point, 7);
	CHECK(reference.GetBuilding() == nullptr);
	CHECK(reference.GetRoadSegment() == segment);
	CHECK(reference.GetRoadPoint() == point);
	CHECK(reference.GetDistance() == 7);
}

TEST_CASE("ADebugProfile: does nothing")
{
	ADebugProfile profile;
	profile.Start();
	profile.Point("a");
	profile.End();
	profile.Print("b");
	profile.Reset();
}

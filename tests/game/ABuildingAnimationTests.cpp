// What moves on buildings, with a building whose model has the animations. Each of them takes 2 seconds.

#include "game/ABuildingAnimation.h"
#include "game/ADoorAnimation.h"
#include "game/ALiftAnimation.h"
#include "game/ALinkedAnimation.h"
#include "game/ALocator.h"
#include "game/ASeparateAnimation.h"
#include "game/ASimpleAnimation.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/BuildingFixture.h"
#include "game/SaveFixture.h"

#include <doctest/doctest.h>
#include <memory>
#include <string>

using Toshi::TCString;
using Toshi::TPCString;
using Toshi::TVector3;

namespace
{

struct Fixture : jpog::test::BuildingFixture
{
	Fixture() : BuildingFixture("jpog_building_animation_tests") {}
	~Fixture() { animation.reset(); }

	// Makes a building with the animation that `text` describes.
	template <class T> T& Create(const std::string& text)
	{
		building = &CreateBuilding("Animation { " + text + " }\n");
		animation.reset(ABuildingAnimation::CreateBuildingAnimation(
		    *building, 0, manager->GetUnitType("tower")->GetSubSection("Animation")));
		REQUIRE(animation != nullptr);
		REQUIRE(&animation->GetClass() == &T::m_sClass);
		return static_cast<T&>(*animation);
	}
	bool IsPlaying(const char* name)
	{
		return building->GetAnimatableObject()->IsAnimExplicitPlaying(OBJECT_ANIM_BLD, TCString(name), false);
	}
	void Pass(float time)
	{
		park.time.IncrementTime(time, true);
		AAnimatableObject* object = building->GetAnimatableObject();
		renderer.BeginScene();
		renderer.EndScene();
		object->GetModelInstance()->GetSequence()->GetModelInstance()->GetSkeletonInstance()->UpdateTime(time);
		object->UpdateAnims(0.0f, nullptr);
		animation->Update(time);
	}

	AUnitBuilding* building = nullptr;
	std::unique_ptr<ABuildingAnimation> animation;
};

} // namespace

TEST_CASE_FIXTURE(Fixture, "ABuildingAnimation: does nothing by itself")
{
	ABuildingAnimation& nothing = Create<ABuildingAnimation>("Type = ABuildingAnimation;");
	TPCString name;
	CHECK_FALSE(nothing.DoesSerialise());
	CHECK_FALSE(nothing.DoesMatchAnimationName(TCString("")));
	CHECK(nothing.CanPathUserEnter(*building, 0));
	CHECK(nothing.CanPathUserExit(*building, 0));
	CHECK(nothing.GetPathCodeForName(name) == 0);
	CHECK(ABuildingAnimation::CreateBuildingAnimation(*building, 0, nullptr) == nullptr);
}

TEST_CASE_FIXTURE(Fixture, "ASimpleAnimation: plays when told to")
{
	SUBCASE("once")
	{
		ASimpleAnimation& bell = Create<ASimpleAnimation>("Type = ASimpleAnimation; Name = bell;");
		CHECK(bell.DoesMatchAnimationName(TCString("BELL")));
		CHECK_FALSE(bell.DoesMatchAnimationName(TCString("bell_end")));
		CHECK_FALSE(IsPlaying("bell"));
		bell.Play();
		CHECK(IsPlaying("bell"));
	}
	SUBCASE("from the start, and again and again as its name tells")
	{
		ASimpleAnimation& wheel = Create<ASimpleAnimation>("Type = ASimpleAnimation; Name = wheel_lp; Flags = 1;");
		CHECK(IsPlaying("wheel_lp"));
		for (int i = 0; i < 10; ++i)
			Pass(1.0f);
		CHECK(IsPlaying("wheel_lp"));
		wheel.Stop();
		for (int i = 0; i < 3; ++i) // fades out
			Pass(1.0f);
		CHECK_FALSE(IsPlaying("wheel_lp"));
	}
}

TEST_CASE_FIXTURE(Fixture, "ALinkedAnimation: plays when a unit comes, and another one when it has gone")
{
	ALinkedAnimation& bell =
	    Create<ALinkedAnimation>("Type = ALinkedAnimation; Name = bell; EndName = bell_end; EndWaitPeriod = 5.0;");
	CHECK(bell.CanPathUserEnter(*building, 0));
	bell.PathUserEnter(*building, 0);
	CHECK(IsPlaying("bell"));
	CHECK_FALSE(bell.CanPathUserExit(*building, 0));
	for (int i = 0; i < 4; ++i)
		Pass(1.0f);
	CHECK(bell.CanPathUserExit(*building, 0));
	bell.PathUserExit(*building, 0);
	Pass(4.0f);
	CHECK_FALSE(IsPlaying("bell_end"));
	Pass(1.0f);
	CHECK(IsPlaying("bell_end"));
}

TEST_CASE_FIXTURE(Fixture, "ALiftAnimation: brings units up and down")
{
	ALiftAnimation& lift = Create<ALiftAnimation>(
	    "Type = ALiftAnimation; LiftCloseTime = 3.0; LiftMoveTime = 1.0; LiftArrivalDelay = 1.5; MaxLiftUsers = 2;");
	const auto code = [&](const char* text)
	{
		TPCString name = Toshi::TSystem::GetCStringPool()->Get(text);
		return lift.GetPathCodeForName(name);
	};
	const int atLower = code("AtLower");
	const int toUpper = code("toupper");
	const int atUpper = code("AtUpper");
	const int toLower = code("ToLower");
	CHECK(atLower == 0);
	CHECK(toUpper == 1);
	CHECK(atUpper == 2);
	CHECK(toLower == 3);
	CHECK(code("Roof") == -1);
	CHECK(lift.DoesSerialise());
	CHECK(lift.DoesMatchAnimationName(TCString("lift_UP")));
	CHECK(lift.DoesMatchAnimationName(TCString("Lift_dn")));

	// Two units fit in, if the second one isn't late.
	CHECK(lift.CanPathUserEnter(*building, atLower));
	lift.PathUserEnter(*building, atLower);
	CHECK(lift.CanPathUserEnter(*building, atLower));
	lift.PathUserEnter(*building, atLower);
	CHECK_FALSE(lift.CanPathUserEnter(*building, atLower));
	CHECK_FALSE(lift.CanPathUserEnter(*building, toUpper));
	Pass(1.5f);
	CHECK(lift.CanPathUserEnter(*building, toUpper));

	lift.PathUserEnter(*building, toUpper);
	CHECK(IsPlaying("Lift_up"));
	CHECK_FALSE(lift.CanPathUserExit(*building, toUpper));
	Pass(1.0f);
	CHECK_FALSE(lift.CanPathUserExit(*building, toUpper));
	CHECK_FALSE(lift.CanPathUserEnter(*building, atUpper));
	for (int i = 0; i < 3; ++i)
		Pass(0.75f);
	CHECK(lift.CanPathUserExit(*building, toUpper));
	CHECK_FALSE(lift.CanPathUserExit(*building, toLower));
	CHECK(lift.CanPathUserEnter(*building, atUpper));

	const jpog::test::TemporaryFolder saves("jpog_lift_save");
	const std::string saved = jpog::test::SaveText(saves, [&](ASaveData& data) { CHECK(animation->Serialise(data)); });
	CHECK(saved.find("ArrivalLockTime") != std::string::npos);
	ALiftAnimation other;
	jpog::test::LoadText(saves, [&](ASaveData& data) { CHECK(other.Deserialise(data)); });
	CHECK(jpog::test::SaveText(saves, [&](ASaveData& data) { CHECK(other.Serialise(data)); }) == saved);

	// Somebody below calls it, once the units had time to get off.
	CHECK(lift.CanPathUserEnter(*building, atLower) == false);
	CHECK_FALSE(IsPlaying("Lift_dn"));
	Pass(2.0f);
	CHECK_FALSE(lift.CanPathUserEnter(*building, atLower));
	CHECK(IsPlaying("Lift_dn"));
}

TEST_CASE_FIXTURE(Fixture, "ADoorAnimation: is open while somebody wants it to be")
{
	ADoorAnimation& door = Create<ADoorAnimation>("Type = ADoorAnimation; Num = 2; MakeWait = 1;");
	CHECK(door.DoesMatchAnimationName(TCString("door2_up")));
	CHECK_FALSE(door.DoesMatchAnimationName(TCString("door_up")));
	CHECK_FALSE(door.CanPathUserEnter(*building, 0));
	for (int i = 0; i < 5; ++i)
		Pass(0.75f);
	CHECK(door.CanPathUserEnter(*building, 0));
	jpog::test::CheckSaved<ABuildingAnimation>(door, door);
}

TEST_CASE_FIXTURE(Fixture, "ASeparateAnimation: a model of its own")
{
	SUBCASE("where the building is")
	{
		ASeparateAnimation& flag = Create<ASeparateAnimation>(
		    "Type = ASeparateAnimation; Object = flag; Animation = turn; FacingOffset = 90.0;");
		AAnimatableObject* object = flag.GetAnimatableObject();
		REQUIRE(object != nullptr);
		CHECK(object->GetModelInstance()->m_oPosition == TVector3(10.0f, 0.0f, 20.0f));
		// The building is turned by a quarter already.
		CHECK(object->GetModelInstance()->m_oDirection.z == doctest::Approx(-1.0f));
		flag.Play();
		flag.Update(0.1f);
		flag.Stop();
		flag.OnRenderChange(false);
		flag.SetLightingNode(nullptr);
	}
	SUBCASE("the file names no model")
	{
		ASeparateAnimation& nothing = Create<ASeparateAnimation>("Type = ASeparateAnimation; StartPlaying = 1;");
		CHECK(nothing.GetAnimatableObject() == nullptr);
		nothing.Update(0.1f);
		nothing.OnRenderChange(true);
	}
}

// What moves on buildings, with a building whose model has the animations. Each of them takes 2 seconds.

#include "game/AAnimatableObject.h"
#include "game/ABuildingAnimation.h"
#include "game/ADoorAnimation.h"
#include "game/ALiftAnimation.h"
#include "game/ALinkedAnimation.h"
#include "game/ALocator.h"
#include "game/AModel.h"
#include "game/ASeparateAnimation.h"
#include "game/ASimpleAnimation.h"
#include "game/AStationarySteer.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/SaveFixture.h"
#include "game/TestParkManagers.h"
#include "game/TestVisibleUnit.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TGFXFileObject.h"

#include <doctest/doctest.h>
#include <memory>
#include <string>

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TVector3;

namespace
{

class AnimatedBuilding : public AUnitBuilding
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
JPOG_DEFINE_CLASS(AnimatedBuilding, AUnitBuilding)

struct Fixture : jpog::test::AnimationFixture
{
	Fixture() : AnimationFixture("jpog_building_animation_tests"), manager(std::make_unique<AUnitManager>())
	{
		jpog::test::UnitManagerAccess::CreateManagers(*manager);
		jpog::test::SkeletonOptions options;
		options.moreSequences = {"bld_Lift_up",  "bld_Lift_dn", "bld_door2_up", "bld_door2_dn",
		                         "bld_wheel_lp", "bld_bell",    "bld_bell_end"};
		folder.Write("Data/Models/tower.tmd", jpog::test::MakeModel(jpog::test::MakeSkeleton(options)));
		folder.Write("Data/Models/flag.tmd", jpog::test::MakeModel(jpog::test::MakeSkeleton()));
	}
	~Fixture()
	{
		animation.reset();
		manager->DestroyAllUnits();
	}

	// Makes a building with the animation that `text` describes.
	template <class T> T& Create(const std::string& text)
	{
		WriteUnit(folder, "tower.ini",
		          "Unit { TClass = AnimatedBuilding; }\nAnimations { Model = tower; }\nAnimation { " + text + " }\n");
		building = static_cast<AUnitBuilding*>(
		    manager->CreateUnit("tower", TVector3(10.0f, 0.0f, 20.0f), TVector3(0.0f, 0.0f, 1.0f)));
		REQUIRE(building != nullptr);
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

	ASoundManager sounds;
	jpog::test::ParkManagerAccess park;
	std::unique_ptr<AUnitManager> manager;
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
		CHECK(object->GetModelInstance()->m_oDirection.x == doctest::Approx(-1.0f));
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

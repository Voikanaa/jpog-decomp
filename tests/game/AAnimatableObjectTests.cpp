// Objects with a model: the animations the game asks for, those of their movement, and their heads.

#include "game/AAnimatableObject.h"
#include "game/AAnimatableObjectType.h"
#include "game/AAnimationState.h"
#include "game/ALocator.h"
#include "game/AMoveAnimationSet.h"
#include "game/ANamedAnimation.h"
#include "game/ARandomAnimations.h"
#include "game/AnimationFixture.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/render/TGFXFileObject.h"

#include <cmath>
#include <doctest/doctest.h>
#include <memory>
#include <string>

using Toshi::TCString;
using Toshi::TVector3;

using Model = AModelInstanceData;
using Ref = AAnimationRef;

namespace
{

// All animations take two seconds.
struct Fixture : jpog::test::AnimationFixture
{
	Fixture() : AnimationFixture("jpog_animatable_object_tests")
	{
		jpog::test::SkeletonOptions options;
		options.sequenceNames[0] = "idle_brth_lp";
		options.sequenceNames[1] = "idle_nod";
		options.moreSequences = {"walk_lp",   "walk_bck_lp", "run_lp",      "turn_w_lt", "turn_w_rt",
		                         "turn_r_lt", "turn_r_rt",   "look_lt",     "look_rt",   "look_up",
		                         "look_dn",   "eat_st",      "eat_lp",      "eat_ed",    "drink_01",
		                         "shake_st",  "shake_ed",    "idle_inj_lp", "eat_02"};
		folder.Write("raptor.tmd", jpog::test::MakeModel(jpog::test::MakeSkeleton(options)));
		object.reset(AAnimatableObject::LoadAnimatableObject("raptor", AFadeDist::TYPE_COUNT, false));
		REQUIRE(object->GetModelInstance() != nullptr);
		REQUIRE(object->GetObjectType() != nullptr);
		model = object->GetModelInstance();
	}

	const Ref* Play(OBJECT_ANIM_STATES state, const char* name, float loop = 1.0f, bool notify = false)
	{
		return object->PlayAnimExplicit(state, TCString(name), 1.0f, 1.0f, loop, notify, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
	}
	// Moves the animations on and lets the object react.
	void Pass(float time)
	{
		renderer.BeginScene();
		renderer.EndScene();
		model->GetSequence()->GetModelInstance()->GetSkeletonInstance()->UpdateTime(time);
		object->UpdateAnims(0.0f, nullptr);
	}
	bool IsPlaying(OBJECT_ANIM_STATES state, const char* name)
	{
		return object->IsAnimExplicitPlaying(state, name, false);
	}
	void Update(float deltaTime, float speed, float turn = 0.0f, float turnSpeed = 0.5f)
	{
		object->Update(deltaTime, nullptr, TVector3(1.0f, 2.0f, 3.0f), TVector3(0.0f, 0.0f, 1.0f), turn, speed,
		               turnSpeed, 5.0f);
	}

	std::unique_ptr<AAnimatableObject> object;
	Model* model = nullptr;
};

} // namespace

TEST_CASE_FIXTURE(Fixture, "AAnimatableObject: looks animations up")
{
	OBJECT_ANIM_STATES state = OBJECT_ANIM_COUNT;
	unsigned int id = 0;
	CHECK(object->FindAnimation("walk_lp", state, id));
	CHECK(state == OBJECT_ANIM_WALK);
	CHECK(id == 3);
	CHECK_FALSE(object->FindAnimation("walk_xx", state, id));
	CHECK_FALSE(object->FindAnimation("nonsense_lp", state, id));
	CHECK(state == OBJECT_ANIM_COUNT);
	TCString name;
	CHECK(object->GetAnimName(OBJECT_ANIM_IDLE, 1, name));
	CHECK(name == "brth_lp");
	CHECK_FALSE(object->GetAnimName(OBJECT_ANIM_SLEEP, 1, name));
	CHECK(object->GetAnimationID(OBJECT_ANIM_EAT, "ed", id));
	CHECK(id == 16);
	CHECK_FALSE(object->GetAnimationID(OBJECT_ANIM_EAT, "xx", id));
	CHECK(id == 0);
	CHECK(object->GetRandomAnimationID(OBJECT_ANIM_RUN, "lp", id));
	CHECK(id == 5);
	CHECK(object->IsAnimLoaded(OBJECT_ANIM_RUN, "lp"));
	CHECK_FALSE(object->IsAnimLoaded(OBJECT_ANIM_SLEEP, "lp"));

	// "hat" has no animations with a known state.
	const std::unique_ptr<AAnimatableObject> hat(
	    AAnimatableObject::LoadAnimatableObject("hat", AFadeDist::TYPE_COUNT, false));
	CHECK_FALSE(hat->IsAnimLoaded(OBJECT_ANIM_RUN, "lp"));
	CHECK(hat->PlayAnimExplicit(OBJECT_ANIM_RUN, 1u, 1.0f, 1.0f, 1.0f, false, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f) == nullptr);
	CHECK(object->GetBoneByName("neck") != nullptr);
	CHECK(object->GetBoneByName("Tail") == nullptr);
}

TEST_CASE_FIXTURE(Fixture, "AAnimatableObject: plays an animation once")
{
	const Ref* nod = Play(OBJECT_ANIM_IDLE, "nod", 1.0f, true);
	REQUIRE(nod != nullptr);
	CHECK(nod->m_uiID == 2);
	CHECK(Play(OBJECT_ANIM_IDLE, "xx") == nullptr);
	CHECK((nod->m_uiFlags & Ref::FLAG_ADDED) == 0); // waits for the next update
	Pass(0.0f);
	CHECK((nod->m_uiFlags & Ref::FLAG_PLAYING) != 0);
	CHECK(object->GetAnimLength(const_cast<Ref*>(nod)) == 2.0f);
	CHECK(object->IsAnimStatePlaying(OBJECT_ANIM_IDLE, true));
	CHECK(object->GetAnimWeight(OBJECT_ANIM_IDLE, "nod") == 1.0f);
	Pass(1.5f);
	CHECK(object->GetAnimTime(OBJECT_ANIM_IDLE, "nod") == 1.5f);
	CHECK(object->GetFirstNotification() == nullptr);
	Pass(1.0f);
	Pass(0.0f);
	CHECK_FALSE(object->IsAnimStatePlaying(OBJECT_ANIM_IDLE, false));
	CHECK(object->GetAnimTime(OBJECT_ANIM_IDLE, "nod") == 0.0f);
	CHECK(object->GetAnimWeight(OBJECT_ANIM_IDLE, "nod") == 0.0f);
	REQUIRE(object->GetFirstNotification() != nullptr);
	CHECK(object->GetFirstNotification() == object->GetNotification(OBJECT_ANIM_IDLE));
	CHECK(object->GetNotification(OBJECT_ANIM_EAT) == nullptr);
	CHECK(object->GetNotificationAuto(OBJECT_ANIM_IDLE));
	CHECK_FALSE(object->GetNotificationAuto(OBJECT_ANIM_IDLE));

	const Ref* again = Play(OBJECT_ANIM_EAT, "lp");
	CHECK(again == nod); // the free one
	CHECK(again->m_uiID == 15);
}

TEST_CASE_FIXTURE(Fixture, "AAnimatableObject: a start, a loop and an end")
{
	Play(OBJECT_ANIM_EAT, "st");
	Pass(0.0f);
	Pass(2.5f);
	Pass(0.0f);
	CHECK_FALSE(IsPlaying(OBJECT_ANIM_EAT, "st"));
	REQUIRE(IsPlaying(OBJECT_ANIM_EAT, "lp"));
	Pass(5.0f); // goes on
	CHECK(IsPlaying(OBJECT_ANIM_EAT, "lp"));

	SUBCASE("ends when it is stopped")
	{
		CHECK(object->StopAnimState(OBJECT_ANIM_EAT));
		Pass(0.0f);
		Pass(2.5f);
		Pass(0.0f);
		CHECK_FALSE(IsPlaying(OBJECT_ANIM_EAT, "lp"));
		CHECK(IsPlaying(OBJECT_ANIM_EAT, "ed"));
		Pass(2.5f);
		Pass(0.0f);
		CHECK_FALSE(object->IsAnimStatePlaying(OBJECT_ANIM_EAT, false));
	}
	SUBCASE("has no end if that is turned off")
	{
		CHECK(object->SetAutoLinkOff(OBJECT_ANIM_EAT, "lp", true));
		CHECK_FALSE(object->SetAutoLinkOff(OBJECT_ANIM_EAT, "xx", true));
		CHECK(object->StopAnimExplicit(OBJECT_ANIM_EAT, "lp"));
		Pass(0.0f);
		Pass(2.5f);
		Pass(0.0f);
		CHECK_FALSE(object->IsAnimStatePlaying(OBJECT_ANIM_EAT, false));
	}
	SUBCASE("something else follows")
	{
		object->StopAnimUsingStartAnim(ANamedAnimation("eat_st"), ANamedAnimation("eat_02"));
		Pass(0.0f);
		Pass(2.5f);
		Pass(0.0f);
		CHECK(IsPlaying(OBJECT_ANIM_EAT, "02"));
		CHECK_FALSE(IsPlaying(OBJECT_ANIM_EAT, "ed"));
	}
	SUBCASE("starting again continues the loop")
	{
		object->StopAnim(ANamedAnimation("eat_lp"));
		const Ref* loop = Play(OBJECT_ANIM_EAT, "st");
		REQUIRE(loop != nullptr);
		CHECK(loop->m_uiID == 15);
		CHECK(loop->m_fLoop == -1.0f);
		CHECK((loop->m_uiFlags & Ref::FLAG_STOPPING) == 0);
	}
	SUBCASE("at once")
	{
		CHECK(object->StopAnimExplicitInstant(OBJECT_ANIM_EAT, "lp"));
		CHECK_FALSE(object->StopAnimExplicitInstant(OBJECT_ANIM_EAT, "st"));
		CHECK(object->StopAllUserAnimations(true));
		Pass(0.1f);
		CHECK_FALSE(object->IsAnimPlaying(ANamedAnimation("eat_lp")));
	}
}

TEST_CASE_FIXTURE(Fixture, "AAnimatableObject: a start that is stopped goes on to the end")
{
	Play(OBJECT_ANIM_EAT, "st");
	Pass(0.0f);
	object->StopAnimState(ANamedAnimation("eat_st"));
	Pass(2.5f);
	Pass(0.0f);
	CHECK_FALSE(IsPlaying(OBJECT_ANIM_EAT, "lp"));
	CHECK(IsPlaying(OBJECT_ANIM_EAT, "ed"));

	// Without a loop the end follows by itself.
	Play(OBJECT_ANIM_SHAKE, "st");
	Pass(0.0f);
	Pass(2.5f);
	Pass(0.0f);
	CHECK(IsPlaying(OBJECT_ANIM_SHAKE, "ed"));
}

TEST_CASE_FIXTURE(Fixture, "AAnimatableObject: linked animations")
{
	const Ref* first =
	    object->PlayAnimLinked(OBJECT_ANIM_EAT, "ed", "lp", 1.0f, 1.0f, 1.0f, false, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
	REQUIRE(first != nullptr);
	CHECK(first->m_uiLinkedAnimation == 15);
	CHECK(object->PlayAnimLinked(OBJECT_ANIM_EAT, "xx", "lp", 1.0f, 1.0f, 1.0f, false, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f) ==
	      nullptr);
	CHECK(object->StopAnimStateLinked(OBJECT_ANIM_EAT, "st", true));
	CHECK(first->m_uiLinkedAnimation == 14);
	CHECK((first->m_uiFlags & Ref::FLAG_LINK_FREEZES_ATTACHED) != 0);
	CHECK(object->StopAnimLinked(OBJECT_ANIM_EAT, "ed", "lp", false));
	CHECK((first->m_uiFlags & Ref::FLAG_LINK_FREEZES_ATTACHED) == 0);
	CHECK_FALSE(object->StopAnimLinked(OBJECT_ANIM_EAT, "xx", "lp", false));
	CHECK_FALSE(object->StopAnimStateLinked(OBJECT_ANIM_SLEEP, "lp", false));

	const Ref* instant = object->PlayAnimExplicitInstant(OBJECT_ANIM_IDLE, 2, 1.0f, 1.0f, 1.0f, false, 0.0f, 0.0f, 0.0f,
	                                                     0.0f, 0.0f, true);
	REQUIRE(instant != nullptr);
	CHECK((instant->m_uiFlags & Ref::FLAG_PLAYING) != 0);
	CHECK((instant->m_uiFlags & Ref::FLAG_FREEZE_ATTACHED) != 0);
}

TEST_CASE_FIXTURE(Fixture, "AAnimatableObject: only one animation with PlayAnim")
{
	Play(OBJECT_ANIM_EAT, "lp", -1.0f);
	Pass(0.0f);
	object->PlayAnim(OBJECT_ANIM_IDLE, "brth_lp", true, false);
	CHECK_FALSE(object->IsAutoMovementBlendOn());
	Pass(1.0f);
	CHECK_FALSE(IsPlaying(OBJECT_ANIM_EAT, "lp"));
	CHECK(IsPlaying(OBJECT_ANIM_IDLE, "brth_lp"));
	Update(0.1f, 1.0f); // doesn't walk by itself
	CHECK_FALSE(object->IsAnimStatePlaying(OBJECT_ANIM_RUN, false));
	object->SetAutoBlend(true);
	Update(0.1f, 1.0f);
	CHECK(IsPlaying(OBJECT_ANIM_RUN, "lp"));

	object->PlayAnim(ANamedAnimation("eat_lp"), false, false);
	CHECK(object->IsAnimStatePlaying(ANamedAnimation("eat_lp")));
	object->PlayAnim(ANamedAnimation(), false, false);
	CHECK_FALSE(object->IsAnimStatePlaying(ANamedAnimation()));
	Pass(0.0f);
	CHECK(object->SetLockLastPose(OBJECT_ANIM_EAT, "lp", true));
	CHECK_FALSE(object->SetLockLastPose(OBJECT_ANIM_SHAKE, "st", true));
	TCString pose;
	CHECK(object->GetLastLockedPose(pose));
	CHECK(pose == "eat_lp");
}

TEST_CASE_FIXTURE(Fixture, "AAnimatableObject: drinking needs it to stand still")
{
	Update(0.1f, 1.0f);
	CHECK((model->m_uiFlags & Model::FLAG_STATIONARY) == 0);
	const Ref* drink = Play(OBJECT_ANIM_DRINK, "01");
	REQUIRE(drink != nullptr);
	Pass(0.0f);
	CHECK((drink->m_uiFlags & Ref::FLAG_PLAYING) == 0); // still runs
	Update(0.1f, 0.0f);
	CHECK((drink->m_uiFlags & Ref::FLAG_PLAYING) != 0);
	CHECK(object->IsStationaryLockActive());
	Update(0.1f, 1.0f); // can't go
	CHECK(object->IsStationaryLockActive());
	Pass(2.5f);
	Pass(0.0f);
	CHECK_FALSE(object->IsStationaryLockActive());
	CHECK((model->m_uiFlags & Model::FLAG_STATIONARY) != 0);
}

TEST_CASE_FIXTURE(Fixture, "AAnimatableObject: moves")
{
	object->SetRunAnimSpeed(4.0f);
	object->SetWalkAnimSpeed(2.0f);
	CHECK(object->GetRunAnimSpeed() == 4.0f);
	CHECK(object->GetWalkAnimSpeed() == 2.0f);

	Update(1.0f, 0.0f); // from full speed
	CHECK(object->GetModelInstancePos() == TVector3(1.0f, 2.0f, 3.0f));
	CHECK(object->GetModelInstanceDir() == TVector3(0.0f, 0.0f, 1.0f));
	CHECK(IsPlaying(OBJECT_ANIM_IDLE, "brth_lp"));

	Update(0.5f, 1.0f); // takes up speed
	CHECK(model->m_fMoveSpeed == 0.5f);
	CHECK(IsPlaying(OBJECT_ANIM_RUN, "lp"));
	Update(0.25f, 1.0f);
	const Ref* run = Play(OBJECT_ANIM_RUN, "lp");
	CHECK(run->m_fSpeed == 1.0f);
	Update(0.25f, 1.0f);
	CHECK(model->m_fMoveSpeed == 1.0f);
	CHECK(run->m_fSpeed == 4.0f);

	object->SetMoveMode(false);
	CHECK_FALSE(object->IsMoveModeRun());
	Update(0.25f, 0.5f); // slows down
	CHECK(model->m_fMoveSpeed == 0.75f);
	CHECK(IsPlaying(OBJECT_ANIM_WALK, "lp"));
	CHECK((run->m_uiFlags & (Ref::FLAG_STOPPING | Ref::FLAG_STOPPED)) != 0);
	object->SetMoveWalkBack(true);
	Update(0.25f, 0.5f);
	CHECK(IsPlaying(OBJECT_ANIM_WALK, "bck_lp"));

	// Without a movement that changes, it keeps the animation.
	object->SetMoveInjured(true);
	CHECK(object->IsMoveInjured());
	Update(0.25f, 0.0f);
	CHECK(IsPlaying(OBJECT_ANIM_IDLE, "inj_lp"));

	object->SetTranslateLock(true);
	object->SetFacingLock(true);
	CHECK(object->IsFacingLocked());
	object->Update(0.1f, nullptr, TVector3(9.0f, 9.0f, 9.0f), TVector3(1.0f, 0.0f, 0.0f), 0.0f, 0.0f, 0.0f, 5.0f);
	CHECK(object->GetModelInstancePos() == TVector3(1.0f, 2.0f, 3.0f));
	CHECK(object->GetFacing() == TVector3(0.0f, 0.0f, 1.0f));
}

TEST_CASE_FIXTURE(Fixture, "AAnimatableObject: speeds while it turns")
{
	float animationSpeed = 0.0f;
	model->m_fRunAnimSpeed = 1.0f;
	SUBCASE("faster at half the rate, up to that of turning")
	{
		model->m_fMoveSpeed = 0.0f;
		object->SetMovementAnim(0.5f, 0.1f, animationSpeed, true, 0.5f);
		CHECK(model->m_fMoveSpeed == 0.25f);
		CHECK(animationSpeed == 0.25f);
		object->SetMovementAnim(1.0f, 0.1f, animationSpeed, true, 0.5f);
		CHECK(model->m_fMoveSpeed == 0.5f);
	}
	SUBCASE("slower at half the rate")
	{
		model->m_fMoveSpeed = 1.0f;
		object->SetMovementAnim(0.5f, 0.1f, animationSpeed, true, 0.5f);
		CHECK(model->m_fMoveSpeed == 0.75f);
	}
	SUBCASE("faster than it would turn")
	{
		object->SetMoveInjured(true); // turns at a quarter
		model->m_fMoveSpeed = 0.25f;
		object->SetMovementAnim(0.125f, 0.5f, animationSpeed, true, 0.75f);
		CHECK(model->m_fMoveSpeed == 0.375f);
	}
	SUBCASE("already fast enough")
	{
		model->m_fMoveSpeed = 0.0f;
		object->SetMovementAnim(0.5f, 0.75f, animationSpeed, true, 0.5f);
		CHECK(model->m_fMoveSpeed == 0.5f);
	}
}

TEST_CASE_FIXTURE(Fixture, "AAnimatableObject: turns")
{
	Update(0.25f, 1.0f, -0.5f);
	CHECK(model->m_fTurnWeight == -0.25f);
	CHECK(IsPlaying(OBJECT_ANIM_TURN, "r_lt"));
	CHECK(object->GetAnimWeight(OBJECT_ANIM_TURN, "r_lt") == 0.25f);
	Update(0.5f, 1.0f, 7.0f); // at most 1
	CHECK(model->m_fTurnWeight == 0.25f);
	CHECK(IsPlaying(OBJECT_ANIM_TURN, "r_rt"));
	object->SetMoveMode(false);
	Update(0.25f, 1.0f, 7.0f);
	CHECK(model->m_fTurnWeight == 0.5f);
	CHECK(IsPlaying(OBJECT_ANIM_TURN, "w_rt"));
	Update(1.0f, 1.0f, 0.2f); // less than 15 degrees
	CHECK(model->m_fTurnWeight == 0.0f);
	CHECK((model->m_uiFlags & Model::FLAG_TURN_STOPPED) != 0);
}

TEST_CASE_FIXTURE(Fixture, "AAnimatableObject: looks at something")
{
	const TVector3 ahead(0.0f, 0.0f, 1.0f);
	const TVector3 origin(0.0f, 0.0f, 0.0f);
	constexpr float WIDE = 4.0f;
	CHECK(object->SeekStart(TVector3(5.0f, 0.0f, 5.0f), origin, ahead, false, 2.0f, WIDE, WIDE));
	CHECK(object->GetSeekSpeed() == 2.0f);
	const float side = model->m_fSeekHorizontalTarget;
	CHECK(std::fabs(side) == doctest::Approx(0.5f)); // 45 of 90 degrees
	CHECK(model->m_fSeekVerticalTarget == doctest::Approx(0.0f));
	object->SeekStart(TVector3(-5.0f, 0.0f, 5.0f), origin, ahead, false, 2.0f, WIDE, WIDE);
	CHECK(model->m_fSeekHorizontalTarget == doctest::Approx(-side));
	object->SeekStart(TVector3(-5.0f, 0.0f, 5.0f), origin, ahead, false, 2.0f, Toshi::TMath::HALF_PI / 4.0f, WIDE);
	CHECK(model->m_fSeekHorizontalTarget == doctest::Approx(-side / 2.0f));
	// Straight behind: it goes on to the same side.
	object->SeekStart(TVector3(0.0f, 0.0f, -5.0f), origin, ahead, false, 2.0f, WIDE, WIDE);
	CHECK(std::fabs(model->m_fSeekHorizontalTarget) == doctest::Approx(2.0f));
	CHECK((model->m_fSeekHorizontalTarget < 0.0f) == (side > 0.0f));
	object->SeekStart(TVector3(0.0f, 5.0f, 5.0f), origin, ahead, false, 2.0f, WIDE, WIDE);
	CHECK(model->m_fSeekVerticalTarget == doctest::Approx(-1.0f));
	object->SeekStart(TVector3(0.0f, 5.0f, 5.0f), origin, ahead, false, 2.0f, WIDE, Toshi::TMath::HALF_PI / 4.0f);
	CHECK(model->m_fSeekVerticalTarget == doctest::Approx(-0.5f));

	// At the place itself there is no direction. It becomes the limits, as anything that isn't a number.
	object->SeekStart(origin, origin, ahead, false, 2.0f, WIDE, WIDE);
	CHECK(std::isfinite(model->m_fSeekHorizontalTarget));
	CHECK(std::isfinite(model->m_fSeekVerticalTarget));
	// Exactly ahead: the cosine can be a bit more than 1.
	Toshi::TRandom random;
	random.SetSeed(1);
	for (int i = 0; i < 2000; ++i)
	{
		const TVector3 direction(random.GetFloat2(), 0.0f, random.GetFloat2());
		object->SeekStart(direction * 7.0f, origin, direction, false, 2.0f, WIDE, WIDE);
		REQUIRE(std::isfinite(model->m_fSeekHorizontalTarget));
	}

	object->SeekStartHorzDirectTarget(0.5f, 1.0f);
	object->SeekStartHorzDirectDelta(9.0f);
	CHECK(model->m_fSeekHorizontalTarget == 1.0f);
	object->SeekStartHorzDirectDelta(-9.0f);
	CHECK(model->m_fSeekHorizontalTarget == -1.0f);
	object->SeekStartVertDirectTarget(0.0f, 1.0f);
	object->SeekStartVertDirectDelta(0.25f);
	CHECK(model->m_fSeekVerticalTarget == 0.25f);
	Update(0.25f, 0.0f);
	CHECK(model->m_fSeekHorizontal == -0.5f); // 0.25 seconds, at twice the distance of 1
	CHECK(model->m_fSeekVertical == 0.125f);
	CHECK(object->GetAnimWeight(OBJECT_ANIM_LOOK, "lt") == 0.5f);
	CHECK(object->GetAnimWeight(OBJECT_ANIM_LOOK, "up") == 0.125f);
	object->SeekEnd();
	for (int i = 0; i < 50; ++i)
		Update(0.25f, 0.0f);
	CHECK(model->m_fSeekHorizontal == 0.0f);
	CHECK((model->m_uiFlags & (Model::FLAG_SEEKING | Model::FLAG_SEEK_MOVING | Model::FLAG_SEEK_ENDING)) == 0);
	object->SetSeekSpeed(3.0f);
	object->SeekSetAnim(OBJECT_ANIM_EAT);
	CHECK(model->m_iSeekState == OBJECT_ANIM_EAT);
}

TEST_CASE_FIXTURE(Fixture, "AAnimatableObject: places and looks")
{
	TVector3 vector;
	object->SetTranslateDirect(TVector3(4.0f, 5.0f, 6.0f));
	object->GetTranslateDirect(vector);
	CHECK(vector == TVector3(4.0f, 5.0f, 6.0f));
	object->SetFacingDirect(TVector3(1.0f, 0.0f, 0.0f));
	CHECK(object->GetFacing() == TVector3(1.0f, 0.0f, 0.0f));
	object->SetEulerDirect(TVector3(0.0f, 0.0f, 0.0f));
	object->GetFacingDirect(vector);
	CHECK(vector == Toshi::TQuaternion::VEC3_ZERO_ROTATION);
	object->SetQuatDirect(Toshi::TQuaternion(0.0f, 0.0f, 0.0f, 1.0f));
	object->SetModelInstancePos(TVector3(1.0f, 1.0f, 1.0f));
	CHECK(object->GetModelInstancePos() == TVector3(1.0f, 1.0f, 1.0f));

	const Toshi::TTransformObject& transform = *model->GetSequence()->GetTransformObject();
	object->SetModelSize(1.5f);
	CHECK(object->GetModelSize() == 1.5f);
	object->SetModelSizeDeltaIncr(1.0f, 2.0f);
	CHECK(object->GetModelSize() == 2.0f);
	object->SetModelSizeDeltaIncr(-3.0f, 2.0f);
	CHECK(object->GetModelSize() == 0.0001f);
	object->SetModelSizeDeltaDecr(1.0f, 0.5f);
	CHECK(object->GetModelSize() == 0.5f);
	CHECK(const_cast<Toshi::TTransformObject&>(transform).GetScale() == TVector3(0.5f, 0.5f, 0.5f));

	CHECK(object->IsVisible());
	object->SetVisible(false);
	CHECK_FALSE(object->IsVisible());
	object->SetRender(true, true);
	CHECK(object->IsRender());
	signed char stages[4];
	object->SetMaterialBlend(1, 2, 3, 4);
	model->GetSequence()->GetTextureStages(stages);
	CHECK(stages[3] == 4);
	object->SetSingleMaterial(3);
	model->GetSequence()->GetTextureStages(stages);
	CHECK(stages[0] == 2);
	unsigned char alphas[4];
	object->SetMaterialBlendAlpha(5, 6, 7, 8);
	model->GetSequence()->GetTextureAlphas(alphas);
	CHECK(alphas[2] == 7);
	CHECK(&object->AttachedTransform() == &model->m_oAttachedTransform);
	CHECK(object->GetLocatorSet() == model->m_pLocators);
}

TEST_CASE_FIXTURE(Fixture, "AAnimatableObject: attached and cleared")
{
	const std::unique_ptr<AAnimatableObject> parent(
	    AAnimatableObject::LoadAnimatableObject("dino", AFadeDist::TYPE_COUNT, true));
	CHECK_FALSE(object->IsAttached());
	object->AttachToUnit(parent.get(), parent->GetLocatorSet()->GetLocator(1), nullptr);
	CHECK(object->IsAttached());
	CHECK_FALSE(object->DetachFromUnit(object.get()));
	CHECK(object->DetachFromUnit(parent.get()));
	CHECK_FALSE(object->IsAttached());
	CHECK_FALSE(object->DetachFromUnit(nullptr));

	parent->SetRender(true, true);
	parent->SetUpdateModel(false);
	parent->ClearAll();
	CHECK(parent->GetModelInstance()->m_uiFlags ==
	      (Model::FLAG_CACHED | Model::FLAG_HAS_INSTANCE | Model::FLAG_NOT_UPDATED | Model::FLAG_VISIBLE |
	       Model::FLAG_STATIONARY));
	parent->SetUpdateModel(true);

	Play(OBJECT_ANIM_EAT, "lp", -1.0f, true);
	Update(0.1f, 1.0f);
	object->GetRandAnimController().AddAnimation("nod", OBJECT_ANIM_IDLE, 0.0f, 0.0f);
	object->ClearAll();
	CHECK_FALSE(object->IsAnimStatePlaying(OBJECT_ANIM_EAT, false));
	CHECK(model->m_fMoveSpeed == 0.0f);
	CHECK(model->m_fSeekSpeed == 1.0f);
	Update(1.0f, 0.0f);
	CHECK(IsPlaying(OBJECT_ANIM_IDLE, "brth_lp"));
	CHECK_FALSE(IsPlaying(OBJECT_ANIM_IDLE, "nod"));
}

TEST_CASE_FIXTURE(Fixture, "AAnimatableObject: another set of movements")
{
	AMoveAnimationSet set(true);
	set.m_aRun[0] = "xx";
	object->ChangeMoveAnimationSet(&set);
	Update(0.1f, 1.0f);
	CHECK_FALSE(object->IsAnimStatePlaying(OBJECT_ANIM_RUN, false)); // has none of that name
	object->ChangeMoveAnimationSet(nullptr);
	Update(0.1f, 1.0f);
	CHECK(IsPlaying(OBJECT_ANIM_RUN, "lp"));
}

TEST_CASE_FIXTURE(Fixture, "ARandomAnimations: from time to time")
{
	ARandomAnimations& random = object->GetRandAnimController();
	random.AddAnimation("nod", OBJECT_ANIM_IDLE, 1.0f, 1.0f);
	random.AddAnimation("nod", OBJECT_ANIM_SLEEP, 0.0f, 0.0f); // has none
	random.Update(1.0f);
	CHECK_FALSE(IsPlaying(OBJECT_ANIM_IDLE, "nod"));
	random.Update(0.5f);
	CHECK(IsPlaying(OBJECT_ANIM_IDLE, "nod"));

	object->StopAllUserAnimations(true);
	Pass(0.0f);
	random.AddAnimation("nod", OBJECT_ANIM_IDLE, 1.0f, 1.0f);
	random.AddAnimation("nod", OBJECT_ANIM_IDLE, 2.0f, 3.0f); // changes the times
	random.Update(1.5f);
	CHECK_FALSE(IsPlaying(OBJECT_ANIM_IDLE, "nod"));
	random.Update(2.0f);
	CHECK(IsPlaying(OBJECT_ANIM_IDLE, "nod"));

	ARandomAnimations::ARANode node(3, OBJECT_ANIM_WALK, 1.0f, 1.0f);
	const ARandomAnimations::ARANode other(4, OBJECT_ANIM_RUN, 1.0f, 1.0f);
	CHECK(node.IsEqual(3, OBJECT_ANIM_WALK));
	node = other;
	CHECK(node.IsEqual(4, OBJECT_ANIM_RUN));
}

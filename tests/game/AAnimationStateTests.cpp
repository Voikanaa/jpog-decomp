// Animations by name, what follows them and what happens during them.

#include "game/AAnimBreakpoint.h"
#include "game/AAnimatableObjectType.h"
#include "game/AAnimationState.h"
#include "game/ANamedAnimation.h"
#include "game/ParkState.h"
#include "game/TestGameKernel.h"
#include "game/UnitLink.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/kernel/strings/TCString.h"

#include <doctest/doctest.h>
#include <set>
#include <string>

using Toshi::TCString;

// Stands in for the unit class, which isn't reimplemented yet and has several bases too.
struct FirstBase
{
	int m_iFirst = 0;
};
struct SecondBase
{
	int m_iSecond = 0;
};
class AVisibleUnit : public FirstBase, public SecondBase
{
public:
	void Step(const AAnimBreakpoint* breakpoint) { m_fTime = breakpoint->GetBPTime(); }
	float m_fTime = 0.0f;
};

void jpog::CallUnit(AVisibleUnit& unit, const AAnimFnPtrWrapper& method, const AAnimBreakpoint& breakpoint)
{
	(unit.*method.m_pMethod)(&breakpoint);
}

TEST_CASE("AAnimatableObjectType: sorts animations by their state")
{
	AAnimatableObjectType type;
	CHECK(type.AddAnimation("walk_st", 1));
	CHECK(type.AddAnimation("WALK_lp", 2));
	CHECK(type.AddAnimation("noblnd_01", 3));
	CHECK(type.AddAnimation("wal_ed", 4)); // the first state that begins like this
	CHECK_FALSE(type.AddAnimation("swim_01", 5));
	CHECK_FALSE(type.AddAnimation("walk", 5));
	CHECK_FALSE(type.AddAnimation("walk_", 5));

	const AAnimationState* walk = type.GetState(OBJECT_ANIM_WALK);
	REQUIRE(walk != nullptr);
	CHECK(walk->GetStateID() == OBJECT_ANIM_WALK);
	CHECK(walk->GetAnimationID("ST") == 1);
	CHECK(walk->GetAnimationID("lp") == 2);
	CHECK(walk->GetAnimationID("ed") == 4);
	CHECK(walk->GetAnimationID("walk_st") == 0);
	CHECK_FALSE(walk->NeedIdleLock());
	REQUIRE(type.GetState(OBJECT_ANIM_NOBLND) != nullptr);
	CHECK(type.GetState(OBJECT_ANIM_NOBLND)->NeedIdleLock());
	CHECK(type.GetState(OBJECT_ANIM_RUN) == nullptr);
	CHECK(type.GetState(OBJECT_ANIM_COUNT) == nullptr);
	CHECK(static_cast<const AAnimatableObjectType&>(type).GetState(OBJECT_ANIM_COUNT) == nullptr);
}

TEST_CASE("AAnimatableObjectType: finds the state in a name")
{
	TCString name("idle_look_01");
	CHECK(AAnimatableObjectType::FindState(name) == OBJECT_ANIM_IDLE);
	CHECK(name == "look_01");
	name = "swim_01";
	CHECK(AAnimatableObjectType::FindState(name) == OBJECT_ANIM_COUNT);
	CHECK(name == "01"); // without the unknown state too
	name = "swim";
	CHECK(AAnimatableObjectType::FindState(name) == OBJECT_ANIM_COUNT);
	CHECK(name == "swim");
}

TEST_CASE("AAnimationState: a start, a loop and an end")
{
	AAnimationState state;
	CHECK(state.Create(OBJECT_ANIM_CALL));
	CHECK(state.GetFirstAnimationID() == 0);
	CHECK(state.GetRandomAnimationID("") == 0);
	state.AddAnimation("angry_st", 1);
	CHECK(state.GetNextAnimation(1) == 0);
	state.AddAnimation("angry_ed", 3);
	CHECK(state.GetNextAnimation(1) == 3); // there is no loop yet
	CHECK_FALSE(state.HasMultipleEnds());
	state.AddAnimation("angry_lp", 2);
	state.AddAnimation("angry_LP", 7); // is there already
	state.AddAnimation("1", 8);
	state.AddAnimation("fast_ed", 4);
	state.AddAnimation("_01", 5);
	CHECK(state.GetAnimationID("_01") == 5);

	CHECK(state.HasStart());
	CHECK(state.HasLoop());
	CHECK(state.HasEnd());
	CHECK(state.HasMultipleEnds());
	CHECK_FALSE(state.IsModifier());
	CHECK(state.IsStart(1));
	CHECK(state.IsLoop(2));
	CHECK(state.IsEnd(4));
	CHECK_FALSE(state.IsEnd(8));
	CHECK_FALSE(state.IsStart(7));
	CHECK(state.GetNextAnimation(1) == 2);
	CHECK(state.GetNextAnimation(2) == 3);
	CHECK(state.GetNextAnimation(3) == 0);
	CHECK(state.GetNextAnimation(99) == 0);
	CHECK(state.GetFirstAnimationID() == 1);
	CHECK(state.GetLastAnimationID() == 5);
	CHECK(std::string(state.GetAnimName(4)) == "fast_ed");
	CHECK(state.GetAnimName(99) == nullptr);

	std::set<unsigned int> found;
	for (int i = 0; i < 200; ++i)
		found.insert(state.GetRandomAnimationID("angry"));
	CHECK(found == std::set<unsigned int>{1, 2, 3});
	CHECK(state.GetRandomAnimationID("slow") == 0);
}

TEST_CASE("AAnimBreakpoint: things that happen during an animation")
{
	CHECK(AAnimBreakpoint::GetTypeForName("generic") == 0);
	CHECK(AAnimBreakpoint::GetTypeForName("Footstep") == 1);
	CHECK(AAnimBreakpoint::GetTypeForName("sound") == 2);
	CHECK(AAnimBreakpoint::GetTypeForName("foot") == 3);

	AParams data(1);
	data.SetParam(0, AParam(42));
	AAnimationState state;
	state.Create(OBJECT_ANIM_WALK);
	state.AddAnimation("lp", 1);
	CHECK(state.GetAnimBreakpoints(1) == nullptr);
	CHECK(state.GetAnimBreakpoints(2) == nullptr);
	const auto add = [&](unsigned char type, float time)
	{
		AAnimBreakpoint breakpoint;
		AAnimFnPtrWrapper callback;
		callback.m_pMethod = &AVisibleUnit::Step;
		breakpoint.SetBPData(type, time, data, callback);
		CHECK_FALSE(state.AddAnimBreakpoint("st", &breakpoint));
		CHECK(state.AddAnimBreakpoint("LP", &breakpoint));
	};
	add(1, 0.5f);
	add(1, 0.25f);
	add(1, 0.75f);
	add(2, 0.5f);
	add(1, 0.5f); // is there already
	const auto* breakpoints = state.GetAnimBreakpoints(1);
	REQUIRE(breakpoints != nullptr);
	std::string order;
	for (const auto* it = breakpoints->Begin(); it != breakpoints->End(); it = it->Next())
	{
		order += std::to_string(static_cast<int>(it->GetBPTime() * 100.0f)) + ":" + std::to_string(it->GetType()) + " ";
		CHECK(it->GetUserData().GetParam(0).GetInt32() == 42);
	}
	CHECK(order == "25:1 50:1 50:2 75:1 ");
	AVisibleUnit unit;
	breakpoints->Last()->ExecuteCallback(unit);
	CHECK(unit.m_fTime == 0.75f);

	AAnimBreakpoint copy;
	copy = *breakpoints->Begin();
	CHECK(copy.GetBPTime() == 0.25f);
	CHECK(copy.List() == nullptr);
	state.RemoveAllAnimBreakpoints();
	CHECK(state.GetAnimBreakpoints(1) == nullptr);
}

TEST_CASE("ANamedAnimation: names and what follows the start")
{
	CHECK_FALSE(ANamedAnimation().IsStateValid());
	CHECK_FALSE(ANamedAnimation("swim_st").IsStateValid());
	const ANamedAnimation start("obj_umb_st");
	CHECK(start.IsStateValid());
	CHECK(start.m_eState == OBJECT_ANIM_OBJ);
	CHECK(start.m_sName == "umb_st");
	CHECK(start.IsStartAnimation());
	const ANamedAnimation loop = start.GetLoopAnimFromStartName();
	CHECK(loop.m_eState == OBJECT_ANIM_OBJ);
	CHECK(loop.m_sName == "umb_lp");
	CHECK_FALSE(loop.IsStartAnimation());
	const ANamedAnimation shortStart("sit_st");
	CHECK_FALSE(shortStart.IsStartAnimation()); // only "st" is left of the name
	CHECK(shortStart.GetLoopNameFromStartName() == "lp");
	ANamedAnimation copy;
	copy = start;
	CHECK(copy.m_sName == "umb_st");
	CHECK(copy.IsStateValid());
}

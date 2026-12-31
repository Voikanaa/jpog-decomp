// A path whose users stop at its end to play an animation. Expected values are worked out by hand.

#include "game/AAnimatableObject.h"
#include "game/AAnimatableObjectType.h"
#include "game/ABuildingSteer.h"
#include "game/AInteriorAnimatingPath.h"
#include "game/AInteriorNetwork.h"
#include "game/BuildingFixture.h"
#include "game/TestVisibleUnit.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/render/DefineClass.h"

#include <doctest/doctest.h>
#include <string>

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TVector3;

namespace
{

// Lets the tests set the length of a frame, which the scheduler otherwise measures.
template <auto member> struct FrameTimeAccess
{
	friend void SetFrameTime(Toshi::TScheduler& scheduler, float time) { scheduler.*member = time; }
};
template struct FrameTimeAccess<&Toshi::TScheduler::m_fCurrentTimeDelta>;
void SetFrameTime(Toshi::TScheduler& scheduler, float time);

std::string g_sLog; // what the component heard

class WaitingComponent : public AUnitComponent
{
public:
	TClass& GetClass() const override;
	int GetPathCodeForName(const TPCString& name) override { return name.GetCString() == "Wait" ? 7 : -1; }
	bool IsPathExitUnlocked(const AUnit&, int) override { return m_bUnlocked; }
	void UnitEnteredPath(AUnit&, int) override { g_sLog += "enter "; }
	void UnitExitedPath(AUnit&, int) override { g_sLog += "exit "; }
	void UnitEnqueuedPath(AUnit&, int) override { g_sLog += "queue "; }
	void UnitDequeuedPath(AUnit&, int) override { g_sLog += "dequeue "; }
	void UnitPathAnimationStart(AUnit&, int path) override { g_sLog += "start" + std::to_string(path) + " "; }
	void UnitPathAnimationEnd(AUnit&, int path) override { g_sLog += "end" + std::to_string(path) + " "; }

	static TClass m_sClass;
	bool m_bUnlocked = false;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_DEFINE_CLASS(WaitingComponent, AUnitComponent)

struct Fixture : jpog::test::BuildingFixture
{
	Fixture() : BuildingFixture("jpog_animating_path_tests")
	{
		g_sLog.clear();
		REQUIRE(AInteriorAnimatingPathData::m_sClass.IsA(
		    AInteriorPathData::m_sClass)); // links the class, which the files name
		WriteUnit(folder, "walker.ini", "Unit { TClass = TestVisibleUnit; }\nAnimations { Model = tower; }\n");
	}

	// `path` is what else the file of the path has.
	AnimatedBuilding& Create(const std::string& path)
	{
		return CreateBuilding("Building { Capacity = 3; NumExits = 2; NumComponents = 1;\n"
		                      "Component[0] { Type = WaitingComponent; }\n"
		                      "Exit[0] { Type = Interior; SnapToStart = 1; }\nExit[1] { Type = Interior; }\n"
		                      "NumInteriorNetworks = 1;\n"
		                      "Network[0] { Name = vis; NumPaths = 1;\n"
		                      "Path[0] { FromExit = 0; ToExit = 1; Type = AInteriorAnimatingPath; ComponentNum = 0;\n"
		                      "PathCode = Wait; StartDelayPeriod = 0.3; EndDelayPeriod = 0.3;\n" +
		                      path + " } } }\n");
	}
	static WaitingComponent& GetComponent(AnimatedBuilding& building)
	{
		return static_cast<WaitingComponent&>(*building.GetComponent(1));
	}
	AVisibleUnit& Enter(AnimatedBuilding& building)
	{
		AUnit* unit = manager->CreateUnit("walker", TVector3(0.0f, 0.0f, 0.0f), TVector3(0.0f, 0.0f, 1.0f));
		REQUIRE(unit != nullptr);
		REQUIRE(building.UnitEnterBuildingNetwork(*unit, AInteriorNetworkNames::NETWORK_VISITORS, 0));
		return static_cast<AVisibleUnit&>(*unit);
	}
	void Update(AnimatedBuilding& building, AVisibleUnit& unit, float seconds)
	{
		constexpr float STEP = 0.05f;
		for (float time = 0.0f; time < seconds && unit.GetSteer().IsInBuilding(building); time += STEP)
		{
			park.time.IncrementTime(STEP, true);
			SetFrameTime(*kernel->GetScheduler(), STEP);
			unit.GetSteer().Update(STEP);
		}
	}
};

} // namespace

TEST_CASE_FIXTURE(Fixture, "AInteriorAnimatingPath: a user waits at the end and turns")
{
	AnimatedBuilding& building = Create("AnimatingFlags = 1; AnimStartFacing = {0,1,0}; AnimEndFacing = {0,1,0};\n"
	                                    "AnimFinishFacing = {-1,0,0};");
	CHECK(building.GetInteriorNetworkForIndex(0).GetPath(0)->IsA(AInteriorAnimatingPath::m_sClass));
	AVisibleUnit& unit = Enter(building);
	Update(building, unit, 10.0f);
	CHECK(unit.GetSteer().IsInBuilding(building));
	CHECK(g_sLog == "enter start7 "); // it isn't told of the queue
	const float length = unit.GetSteer().GetFacingDir().Magnitude();
	CHECK(length == doctest::Approx(1.0f));

	GetComponent(building).m_bUnlocked = true;
	Update(building, unit, 5.0f);
	CHECK_FALSE(unit.GetSteer().IsInBuilding(building));
	CHECK(g_sLog == "enter start7 end7 exit ");
}

TEST_CASE_FIXTURE(Fixture, "AInteriorAnimatingPath: the animation of the first in the queue")
{
	AnimatedBuilding& building =
	    Create("HeadAnimChance = 1.0; AnimationHead { Anim[0] { StartAnim = bld_wheel_lp; Weight = 5;\n"
	           "PlayGeneral = 1; LoopForever = 1; } }");
	AVisibleUnit& unit = Enter(building);
	AAnimatableObject& object = *unit.GetAnimatableObject();
	Toshi::TCString name("bld_wheel_lp");
	const OBJECT_ANIM_STATES state = AAnimatableObjectType::FindState(name);
	REQUIRE(state != OBJECT_ANIM_COUNT);
	CHECK_FALSE(object.IsAnimStatePlaying(state, false));
	Update(building, unit, 10.0f);
	CHECK(object.IsAnimStatePlaying(state, false));
	CHECK(g_sLog == "enter start7 ");

	GetComponent(building).m_bUnlocked = true;
	for (int i = 0; i < 100 && unit.GetSteer().IsInBuilding(building); ++i)
	{
		Update(building, unit, 0.05f);
		Animate(unit, 0.05f);
	}
	CHECK_FALSE(object.IsAnimStatePlaying(state, false));
	CHECK_FALSE(unit.GetSteer().IsInBuilding(building));
	CHECK(g_sLog == "enter start7 end7 exit ");
}

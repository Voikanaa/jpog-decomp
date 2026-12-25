#include "game/ALODRoadSteer.h"
#include "game/ARoadAddonInteraction.h"
#include "game/ASteerKinematics.h"
#include "game/AVisibleUnit.h"
#include "game/RoadPark.h"
#include "game/TestParkManagers.h"
#include "game/TestVisitors.h"
#include "ppropertyparser/PProperties.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/render/DefineClass.h"

#include <doctest/doctest.h>
#include <memory>

using jpog::test::g_eWeather;
using jpog::test::RoadPark;
using Toshi::TClass;
using Toshi::TObject;
using Toshi::TVector3;

// Only its drives and its model matter here.
class BenchVisitor : public TestVisitor
{
public:
	TClass& GetClass() const override;
	void InitialiseUnit(const TVector3& position, const TVector3& facing) override
	{
		AUnit::InitialiseUnit(position, facing);
	}
	void SetState(int state) { m_iState = static_cast<signed char>(state); }
	void SetFatigue(float fatigue) { m_afDrives[DRIVE_FATIGUE] = fatigue; }

	static TClass m_sClass;

protected:
	TClass& GetSteerClass() const override { return ALODRoadSteer::m_sClass; }
	void LoadINX() override {}
	bool OnCreate() override { return AVisibleUnit::OnCreate(); }
	void OnPostCreate() override {}
	void OnDestroy() override { AVisibleUnit::OnDestroy(); }

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};
JPOG_DEFINE_CLASS(BenchVisitor, AVisitorInterface)

namespace
{

// A road from (4, 4) to (28, 4) with a bench at its start.
struct BenchPark : RoadPark
{
	BenchPark() : RoadPark("jpog_bench")
	{
		const std::string text = "FloatConstants { VisRoadBenchRestRate = 0.25; VisRoadBenchStartFatigueLevel = 0.5; "
		                         "VisRoadBenchFatigueDropForFinish = 0.5; }\nIntConstants { }\n";
		folder.Write("Data/Constant.ini", jpog::test::Bytes(text.begin(), text.end()));
		AConstants::Initialise();
		jpog::test::SkeletonOptions options;
		options.sequenceNames[0] = "sit_st";
		options.sequenceNames[1] = "idle_brth_lp";
		folder.Write("Data/Models/guest.tmd", jpog::test::MakeModel(jpog::test::MakeSkeleton(options)));
		jpog::test::WriteUnit(folder, "guest.ini",
		                      "Unit { TClass = BenchVisitor; }\nAnimations { Model = guest; }\n"
		                      "Traits { Mass = 1.0; Radius = 0.5; Speed = 8.0; NHRate = 1000.0; }\n"
		                      "UnitSpecific { UnitsAllowed = 20; }\n");
		Build(4.0f, 4.0f, 28.0f, 4.0f);
		At(4, 4)->SetAddonPiece(network->GetBenchRoadAddonIndex(), nullptr);

		PProperties properties;
		properties.PutProperty(jpog::test::Pooled("Animation"), PPropertyValue(jpog::test::Pooled("sit_st")));
		CHECK(node.Initialise(&properties));
	}
	~BenchPark()
	{
		manager->DestroyAllUnits();
		g_eWeather = AWeatherManager::WEATHER_NORMAL;
	}

	// On its way to the bench.
	BenchVisitor& CreateVisitor()
	{
		AUnit* unit = manager->CreateUnit("guest", TVector3(12.0f, 0.0f, 4.0f), TVector3(-1.0f, 0.0f, 0.0f));
		REQUIRE(unit);
		auto& visitor = static_cast<BenchVisitor&>(*unit);
		visitor.SetState(0);
		visitor.SetFatigue(0.75f);
		REQUIRE(visitor.GetSteer().Command_SetTargetRoadSegment(*At(4, 4)->GetSegmentForRoadPoint(At(12, 4))));
		return visitor;
	}

	ARoadRestAddonInteractionNode node;
};

} // namespace

TEST_SUITE("ARoadAddonInteraction" * doctest::skip(JPOG_TEST_TERRAIN == 0))
{
	TEST_CASE("who sits down")
	{
		BenchPark park;
		BenchVisitor& visitor = park.CreateVisitor();
		ASteer& steer = visitor.GetSteer();
		REQUIRE(steer.GetNextRoadPoint() == park.At(4, 4));
		const auto wantsToSit = [&]
		{
			std::unique_ptr<ASteerInteraction> interaction(park.node.CheckForNewInteraction(&steer));
			return interaction != nullptr;
		};
		CHECK(wantsToSit());
		visitor.SetFatigue(0.5f);
		CHECK_FALSE(wantsToSit());
		visitor.SetFatigue(0.75f);
		g_eWeather = AWeatherManager::WEATHER_LIGHT_RAIN;
		CHECK_FALSE(wantsToSit());
		g_eWeather = AWeatherManager::WEATHER_HEAT;
		CHECK(wantsToSit());
		visitor.SetState(1);
		CHECK_FALSE(wantsToSit());
		visitor.SetState(0);

		// Only one at a time.
		BenchVisitor& other = park.CreateVisitor();
		REQUIRE(other.GetSteer().AssignSteerInteraction(park.node.CheckForNewInteraction(&other.GetSteer())));
		CHECK_FALSE(wantsToSit());
		other.GetSteer().CancelSteerInteraction();
		CHECK(wantsToSit());
		park.At(4, 4)->SetAddonPiece(park.network->GetBinRoadAddonIndex(), nullptr);
		CHECK_FALSE(wantsToSit());
	}

	TEST_CASE("resting")
	{
		BenchPark park;
		BenchVisitor& visitor = park.CreateVisitor();
		ASteer& steer = visitor.GetSteer();
		REQUIRE(steer.AssignSteerInteraction(park.node.CheckForNewInteraction(&steer)));
		for (int i = 0; i < 100 && steer.GetSteerKinematics()->IsSeekingConstant(); ++i)
			steer.Update(0.1f);
		steer.Update(0.0f);
		// Half a unit in front of the bench, which is at (1, 4) and looks along x.
		CHECK((steer.GetPosition() - TVector3(1.5f, 0.0f, 4.0f)).Magnitude() < 0.001f);
		CHECK(steer.GetFacingDir().x == doctest::Approx(1.0f));
		CHECK(visitor.GetAnimatableObject()->IsAnimStatePlaying(ANamedAnimation("sit_st")));
		const float fatigue = visitor.GetVisitorDrive(AVisitorInterface::DRIVE_FATIGUE);
		steer.Update(0.5f);
		CHECK(visitor.GetVisitorDrive(AVisitorInterface::DRIVE_FATIGUE) == fatigue - 0.125f);

		SUBCASE("until it is over")
		{
			for (int i = 0; i < 20 && steer.GetCurrentSteerInteraction(); ++i)
			{
				steer.Update(0.25f);
				park.Animate(visitor, 0.25f);
			}
			CHECK_FALSE(steer.GetCurrentSteerInteraction());
			CHECK_FALSE(visitor.GetAnimatableObject()->IsAnimStatePlaying(ANamedAnimation("sit_st")));
		}
		SUBCASE("something else is more important")
		{
			CHECK(steer.CancelSteerInteraction());
			CHECK_FALSE(steer.GetCurrentSteerInteraction());
		}
	}
}

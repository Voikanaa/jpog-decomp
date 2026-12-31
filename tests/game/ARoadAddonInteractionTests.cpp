#include "game/ALODRoadSteer.h"
#include "game/AParkInfo.h"
#include "game/AParkManager.h"
#include "game/AParkTime.h"
#include "game/ARoadAddonInteraction.h"
#include "game/ARoadPairInteraction.h"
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
	void SetSatisfaction(float satisfaction) { m_afDrives[DRIVE_SATISFACTION] = satisfaction; }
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

	// On its way to the bench, or away from it.
	BenchVisitor& CreateVisitor(bool isLeaving = false)
	{
		AUnit* unit = manager->CreateUnit("guest", TVector3(isLeaving ? 4.0f : 12.0f, 0.0f, 4.0f),
		                                  TVector3(isLeaving ? 1.0f : -1.0f, 0.0f, 0.0f));
		REQUIRE(unit);
		auto& visitor = static_cast<BenchVisitor&>(*unit);
		visitor.SetState(0);
		visitor.SetFatigue(0.75f);
		REQUIRE(visitor.GetSteer().Command_SetTargetRoadSegment(*At(4, 4)->GetSegmentForRoadPoint(At(12, 4))));
		return visitor;
	}

	ARoadRestAddonInteractionNode node;
};

// With the types of visitors, and some of them in the park.
struct BusyPark : BenchPark, VisitorTypes
{
	BusyPark() : VisitorTypes(folder) {}

	static void Enter(BenchVisitor& visitor, int count)
	{
		for (int i = 0; i < count; ++i)
			AParkManager::GetParkInfo()->VisitorEnteredPark(visitor);
	}
	template <class Node> static void Initialise(Node& node, int maxInstances = 0)
	{
		PProperties properties;
		const auto put = [&](const char* name, const PPropertyValue& value)
		{ properties.PutProperty(jpog::test::Pooled(name), value); };
		put("Animation", PPropertyValue(jpog::test::Pooled("idle_brth_lp")));
		put("MaxInstances", PPropertyValue(maxInstances));
		put("SpawnPeriod", PPropertyValue(20.0f));
		put("SpawnChance", PPropertyValue(1.0f));
		put("LowPopulationCount", PPropertyValue(5));
		put("AllowedWeather", PPropertyValue(17)); // normal and hot
		CHECK(node.Initialise(&properties));
	}
	static bool Starts(ASteerInteractionNode& node, BenchVisitor& visitor)
	{
		std::unique_ptr<ASteerInteraction> interaction(node.CheckForNewInteraction(&visitor.GetSteer()));
		return interaction != nullptr;
	}
	static void Wait(float time) { AParkManager::GetParkTime()->IncrementTime(time, true); }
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

TEST_SUITE("AVisitorInteractionNode" * doctest::skip(JPOG_TEST_TERRAIN == 0))
{
	TEST_CASE("when a visitor starts one")
	{
		BusyPark park;
		BenchVisitor& visitor = park.CreateVisitor();
		ASingleVisitorAnimInteractionNode node;
		park.Initialise(node, 1);
		park.Wait(100.0f);
		park.Enter(visitor, 5);
		CHECK_FALSE(park.Starts(node, visitor));
		park.Enter(visitor, 5);
		g_eWeather = AWeatherManager::WEATHER_LIGHT_RAIN;
		CHECK_FALSE(park.Starts(node, visitor));
		g_eWeather = AWeatherManager::WEATHER_HEAT;
		visitor.SetState(1);
		CHECK_FALSE(park.Starts(node, visitor));
		visitor.SetState(0);

		std::unique_ptr<ASteerInteraction> interaction(node.CheckForNewInteraction(&visitor.GetSteer()));
		REQUIRE(interaction != nullptr);
		park.Wait(20.0f);
		CHECK_FALSE(park.Starts(node, visitor)); // one at a time
		interaction.reset();
		CHECK(park.Starts(node, visitor));
		park.Wait(19.0f);
		CHECK_FALSE(park.Starts(node, visitor)); // too soon
		park.Wait(1.0f);
		CHECK(park.Starts(node, visitor));
	}

	TEST_CASE("looking at a dinosaur")
	{
		BusyPark park;
		jpog::test::WriteUnit(park.folder, "dino.ini", "Unit { TClass = TestUnit; }\nFlags { UnitFlags = 2048; }\n");
		BenchVisitor& visitor = park.CreateVisitor();
		AVisitorDinoAnimInteractionNode node;
		park.Initialise(node);
		park.Wait(100.0f);
		park.Enter(visitor, 10);
		CHECK_FALSE(park.Starts(node, visitor));
		REQUIRE(park.manager->CreateUnit("dino", TVector3(12.0f, 0.0f, 24.0f), TVector3(1.0f, 0.0f, 0.0f)));
		CHECK(park.Starts(node, visitor));
	}

	TEST_CASE("two that meet on a road")
	{
		BusyPark park;
		BenchVisitor& visitor = park.CreateVisitor();
		BenchVisitor& other = park.CreateVisitor(true);
		REQUIRE(visitor.GetSteer().GetCurrentRoadSegment() == other.GetSteer().GetCurrentRoadSegment());
		REQUIRE(visitor.GetSteer().GetCurrentRoadPoint() != other.GetSteer().GetCurrentRoadPoint());
		ARoadPairInteractionNode node;
		park.Initialise(node);
		park.Wait(100.0f);
		park.Enter(visitor, 10);
		visitor.SetSatisfaction(0.3f);
		other.SetSatisfaction(0.5f);
		CHECK_FALSE(park.Starts(node, visitor)); // the other one isn't sad
		other.SetSatisfaction(0.3f);

		ASteerInteraction* interaction = node.CheckForNewInteraction(&visitor.GetSteer());
		REQUIRE(interaction != nullptr);
		CHECK(other.GetSteer().GetCurrentSteerInteraction() == interaction);
		REQUIRE(visitor.GetSteer().AssignSteerInteraction(interaction));
		interaction->CancelInteraction(&visitor.GetSteer());
		CHECK(visitor.GetSteer().GetCurrentSteerInteraction() == nullptr);
		other.GetSteer().Update(0.1f); // the other one stops too
		CHECK(other.GetSteer().GetCurrentSteerInteraction() == nullptr);
	}
}

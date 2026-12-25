// What visitors need, think and carry, and how they choose where to go in.

#include "game/ASteer.h"
#include "game/AVisComponent.h"
#include "game/AWeatherManager.h"
#include "game/TestVisitors.h"

#include <doctest/doctest.h>
#include <set>

using Toshi::TVector3;
using Data = AVisitorData;
using Visitor = AVisitorInterface;

namespace
{

class Guest : public TestVisitor
{
public:
	Guest()
	{
		SwitchToSteering(new AStationarySteer());
		REQUIRE(m_pSteer->Create(TVector3(0.0f, 0.0f, 0.0f), *this, 0));
		m_afDrives[DRIVE_SATISFACTION] = 0.5f;
		m_afDrives[DRIVE_SECURITY] = 0.5f;
		m_uiCash = 1000;
	}
	~Guest() override
	{
		delete m_pSteer;
		m_pSteer = nullptr;
	}

	bool IsUnitDead() const override { return AVisitorInterface::IsUnitDead(); }
	const ASteerTraits* GetUnitSteerTraits() override { return &m_oSteerTraits; }

	using AVisitorInterface::IncreaseWanderRandomCount;
	using AVisitorInterface::m_afDrives;
	using AVisitorInterface::m_iState;
	using AVisitorInterface::m_uiCash;
	using AVisitorInterface::m_uiEntryFee;
	using AVisitorInterface::m_uiIgnoreDinoTime;

private:
	ASteerTraits m_oSteerTraits;
};

struct Fixture : VisitorPark
{
	Fixture()
	{
		AddConstants("VisHighHungerThreshold = .7; VisHighWasteThreshold = .7; VisHighFatigueThreshold = .7; "
		             "VisHighHungerBadThreshold = .9; VisHighWasteBadThreshold = .9; VisHighFatigueBadThreshold = .9; "
		             "VisHighSatThreshold = .95; VisLowSatThreshold = .1; VisLowSecThreshold = .1; "
		             "VisStateThoughtMinTime = 0; VisStateThoughtMaxTime = 0; VisBehavDinoExpPathWeight = 2; "
		             "VisDinoAttractionHighWeight = 1.5; VisDinoAttractionVeryHighWeight = 3; "
		             "VisSouvenirBehavMinSat = .2; VisSouvenirBehavHighMoney = 500; VisSouvenirBehavOverall = .5; "
		             "VisMaxDurationInPark = 5000; VisMaxDurationInParkFullParkRating = 6000; VisATMCashFactor = 2; ",
		             "VisDinoAttractionIgnoreTime = 10; VisDinoAttractionNormalTime = 30; "
		             "VisDinoAttractionHighTime = 50; VisWanderCountMaximum = 10; VisWanderCountTriggerStart = 6; "
		             "VisWanderCountTriggerStop = 3; ");
		park.time.IncrementTime(1.0f, true);
		park.info.Create();
	}
};

} // namespace

TEST_SUITE("AVisitorInterface")
{
	TEST_CASE_FIXTURE(Fixture, "drives stay between 0 and 1")
	{
		Guest guest;
		guest.ChangeVisitorDrive(Visitor::DRIVE_HUNGER, 0.25f, Data::VTHOUGHTS_NONE);
		CHECK(guest.GetVisitorDrive(Visitor::DRIVE_HUNGER) == 0.25f);
		CHECK(guest.GetVisitorDriveThresholded(Visitor::DRIVE_HUNGER, 0.25f) == 0.25f);
		CHECK(guest.GetVisitorDriveThresholded(Visitor::DRIVE_HUNGER, 0.5f) == 0.0f);
		CHECK_FALSE(guest.IsAnyDriveVeryHigh());
		guest.ChangeVisitorDrive(Visitor::DRIVE_HUNGER, 5.0f, Data::VTHOUGHTS_NONE);
		CHECK(guest.GetVisitorDrive(Visitor::DRIVE_HUNGER) == 1.0f);
		CHECK(guest.IsAnyDriveVeryHigh());
		CHECK(guest.GetCurrentThought() == Data::VTHOUGHTS_HIGH_HUNGER);
		guest.ChangeVisitorDrive(Visitor::DRIVE_HUNGER, -5.0f, Data::VTHOUGHTS_NONE);
		CHECK(guest.GetVisitorDrive(Visitor::DRIVE_HUNGER) == 0.0f);
	}

	TEST_CASE_FIXTURE(Fixture, "who has paid much is harder to please")
	{
		Guest guest;
		guest.ChangeVisitorDrive(Visitor::DRIVE_SATISFACTION, 0.25f, Data::VTHOUGHTS_NONE);
		CHECK(guest.GetVisitorDrive(Visitor::DRIVE_SATISFACTION) == 0.75f);
		guest.m_afDrives[Visitor::DRIVE_SATISFACTION] = 0.5f;
		guest.m_uiEntryFee = 5000; // the highest
		guest.ChangeVisitorDrive(Visitor::DRIVE_SATISFACTION, 0.25f, Data::VTHOUGHTS_NONE);
		CHECK(guest.GetVisitorDrive(Visitor::DRIVE_SATISFACTION) == 0.5625f);
		guest.ChangeVisitorDrive(Visitor::DRIVE_SATISFACTION, -0.0625f, Data::VTHOUGHTS_NONE);
		CHECK(guest.GetVisitorDrive(Visitor::DRIVE_SATISFACTION) == 0.5f);

		// Only eight beautiful things count, each one less.
		guest.m_uiEntryFee = 0;
		float expected = 0.5f;
		for (int i = 1; i <= 10; ++i)
		{
			guest.ApplyAestheticBoost(0.125f);
			if (i <= 8)
				expected += 0.125f * (1.0f / static_cast<float>(i));
		}
		CHECK(guest.GetVisitorDrive(Visitor::DRIVE_SATISFACTION) == expected);
	}

	TEST_CASE_FIXTURE(Fixture, "wandering without an aim")
	{
		Guest guest;
		guest.IncreaseWanderRandomCount(5);
		CHECK_FALSE(guest.IsWanderingRandomly());
		guest.IncreaseWanderRandomCount(100); // at most 10
		CHECK(guest.IsWanderingRandomly());
		for (int i = 0; i < 6; ++i)
			guest.DecrementWanderRandomCount();
		CHECK(guest.IsWanderingRandomly());
		guest.DecrementWanderRandomCount();
		CHECK_FALSE(guest.IsWanderingRandomly());
	}

	TEST_CASE_FIXTURE(Fixture, "the wish to see dinosaurs grows with time")
	{
		Guest guest;
		const auto getWeight = [&guest](int time)
		{
			guest.m_uiIgnoreDinoTime = static_cast<unsigned char>(time);
			return guest.GetWantToVisitDinosaurWeight();
		};
		CHECK(getWeight(9) == 0.0f);
		CHECK(getWeight(10) == 0.0f);
		CHECK(getWeight(15) == 1.0f);
		CHECK(getWeight(20) == 2.0f);
		CHECK(getWeight(29) == 2.0f);
		CHECK(getWeight(30) == 3.0f);
		CHECK(getWeight(50) == 6.0f);
		guest.m_afDrives[Visitor::DRIVE_WASTE] = 0.75f;
		CHECK(getWeight(50) == 0.0f);
		CHECK(guest.IsIgnoringDinoAttractions());
	}

	TEST_CASE_FIXTURE(Fixture, "time in the park")
	{
		Guest guest;
		guest.SetTimeInPark(5.0f);
		CHECK(guest.GetShortTimeInParkModifier() == 0.0f);
		guest.SetTimeInPark(15.0f);
		CHECK(guest.GetShortTimeInParkModifier() == 0.5f);
		guest.SetTimeInPark(25.0f);
		CHECK(guest.GetShortTimeInParkModifier() == 1.0f);
		CHECK_FALSE(guest.ConsiderLeavingPark());
		guest.SetTimeInPark(5001.0f);
		CHECK(guest.ConsiderLeavingPark());
		CHECK(guest.GetCurrentState() == Data::VSTATE_WANT_LEAVEPARK);
	}

	TEST_CASE_FIXTURE(Fixture, "reasons to leave the park")
	{
		Guest unhappy;
		unhappy.m_afDrives[Visitor::DRIVE_SATISFACTION] = 0.0f;
		CHECK(unhappy.ConsiderLeavingPark());
		CHECK(unhappy.GetCurrentState() == Data::VSTATE_WANT_LEAVEPARK_UNHAPPY);
		Guest tired;
		tired.m_afDrives[Visitor::DRIVE_FATIGUE] = 1.0f;
		CHECK(tired.ConsiderLeavingPark());
		CHECK(tired.GetCurrentState() == Data::VSTATE_WANT_LEAVEPARK);
		Guest poor;
		poor.SpendCash(995);
		CHECK(poor.GetCash() == 5);
		CHECK(poor.ConsiderLeavingPark());
		CHECK(poor.GetCurrentState() == Data::VSTATE_WANT_LEAVEPARK_LOWCASH);
		poor.ApplyATMEffect();
		CHECK(poor.GetCash() == 10);
		poor.SpendCash(100);
		CHECK(poor.GetCash() == 0);
		Guest forced;
		forced.ForceLeavePark();
		CHECK(forced.DoesVisitorWantToLeavePark());
	}

	TEST_CASE_FIXTURE(Fixture, "souvenirs")
	{
		Guest guest;
		CHECK(guest.GetSouvenirType() == Visitor::SOUVENIR_NONE);
		// (0.6 - 0.2) / 0.8 * 0.5, and half of it with half of the money.
		guest.m_afDrives[Visitor::DRIVE_SATISFACTION] = 0.6f;
		CHECK(guest.GetVisitorSouvenirDesire() == doctest::Approx(0.25f));
		guest.m_uiCash = 250;
		CHECK(guest.GetVisitorSouvenirDesire() == doctest::Approx(0.125f));
		guest.m_afDrives[Visitor::DRIVE_SATISFACTION] = 0.1f;
		CHECK(guest.GetVisitorSouvenirDesire() == 0.0f);

		guest.BuySouvenirType(Visitor::SOUVENIR_BALLOON, false);
		CHECK(guest.GetSouvenirType() == Visitor::SOUVENIR_BALLOON);
		guest.BuySouvenirType(Visitor::SOUVENIR_BAG, false);
		std::set<int> souvenirs;
		for (int i = 0; i < 50; ++i)
			souvenirs.insert(guest.GetSouvenirType());
		CHECK(souvenirs == std::set<int>{Visitor::SOUVENIR_BALLOON, Visitor::SOUVENIR_BAG});
		CHECK(guest.GetVisitorSouvenirDesire() == 0.0f);
		CHECK_FALSE(guest.HasAttachment());
		guest.SetHasUmbrella(true);
		CHECK(guest.DoesHaveUmbrella());

		Guest wet;
		wet.m_afDrives[Visitor::DRIVE_SATISFACTION] = 0.0f;
		jpog::test::g_eWeather = AWeatherManager::WEATHER_HEAVY_RAIN;
		CHECK(wet.IsRainingAndNeedUmbrella());
		CHECK_FALSE(guest.IsRainingAndNeedUmbrella());
		CHECK(wet.GetVisitorSouvenirDesire() == 1.0f);
	}

	TEST_CASE("states and thoughts have indices")
	{
		constexpr int NORMAL_STATE = Data::VTHOUGHTS_COUNT; // shows the thought instead
		for (int i = 0; i < NORMAL_STATE + static_cast<int>(Data::VSTATE_COUNT); ++i)
		{
			auto state = Data::VSTATE_NORMAL;
			auto thought = Data::VTHOUGHTS_NONE;
			Visitor::ConvertIndexToStateThought(i, state, thought);
			if (i != NORMAL_STATE)
				CHECK(Visitor::ConvertStateThoughtToIndex(state, thought) == i);
		}
	}

	TEST_CASE_FIXTURE(Fixture, "panic")
	{
		Guest guest;
		CHECK_FALSE(guest.IsInPanicState());
		CHECK_FALSE(guest.IsOffRoad());
		guest.m_iState = Data::VSTATE_OFFROAD_PANIC;
		CHECK(guest.IsInPanicState());
		CHECK(guest.IsOffRoad());
		CHECK_FALSE(guest.IsUnitDead());
		guest.m_iState = Data::VSTATE_DEAD;
		CHECK(guest.IsUnitDead());
	}
}

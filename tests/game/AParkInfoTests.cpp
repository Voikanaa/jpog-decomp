#include "game/AHeadOfficePerformanceData.h"
#include "game/AParkInfo.h"
#include "game/OriginalSaves.h"
#include "game/SaveFixture.h"
#include "game/SpeciesPark.h"
#include "game/TestRoads.h"
#include "game/TestSoundManager.h"
#include "game/TestVisitors.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/math/TMath.h"

#include <algorithm>
#include <doctest/doctest.h>

using jpog::test::g_aEventDialogs;
using jpog::test::g_aEvents;
using jpog::test::g_aShown;
using jpog::test::SpeciesPark;
using jpog::test::TestRoads;
using Events = std::vector<int>;

namespace
{

// Counts what the park's emitters throw.
struct ParkListener
{
	explicit ParkListener(AParkInfo& info)
	{
		ratingListener.Connect(&info.GetParkRatingChangeEmitter(), this, &OnRating, 0);
		fatalityListener.Connect(&info.GetFatalityEmitter(), this, &OnFatality, 0);
	}
	~ParkListener()
	{
		ratingListener.Disconnect();
		fatalityListener.Disconnect();
	}

	static bool TSTDCALL OnRating(ParkListener* listener, AParkInfo*, AParkInfo::ParkRatingChangeEvent* event)
	{
		listener->ratings.push_back(event->GetOld10Rating() * 100 + event->GetNew10Rating());
		return true;
	}
	static bool TSTDCALL OnFatality(ParkListener* listener, AParkInfo*, AParkInfo::HumanFatalityEvent* event)
	{
		const AParkInfo::HumanFatalityEvent copy(*event);
		listener->costs.push_back(event->GetMoneyCost());
		CHECK(event->GetHumanType() == AParkInfo::HumanFatalityEvent::HUMAN_VISITOR);
		CHECK(event->GetUnit() == nullptr); // the test's visitors have no proxy
		return true;
	}

	std::vector<int> ratings; // old * 100 + new
	std::vector<int> costs;
	Toshi::TListener<ParkListener, AParkInfo, AParkInfo::ParkRatingChangeEvent> ratingListener;
	Toshi::TListener<ParkListener, AParkInfo, AParkInfo::HumanFatalityEvent> fatalityListener;
};

// Puts units in the park while it exists.
template <class Unit> class InPark
{
public:
	template <class... Args>
	explicit InPark(SpeciesPark& park, Args... args) : unit(new Unit(args...)), units(park.units->GetUnitList())
	{
		units.InsertTail(unit.get());
	}
	~InPark() { units.Remove(unit.get()); }
	InPark(const InPark&) = delete;
	InPark& operator=(const InPark&) = delete;

	Unit* operator->() { return unit.get(); }
	Unit& operator*() { return *unit; }

private:
	std::unique_ptr<Unit> unit;
	Toshi::TNodeList<AUnit>& units;
};

float Total(SpeciesPark& park, AParkStatistics::StatisticType type)
{
	return park.park.statistics.GetStatistic(type).GetTotal();
}

PPropertyValue Get(AParkInfo& info, const char* name)
{
	PPropertyValue value;
	ABaseAccessor* accessor = info.GetAccessorTable()->FindAccessor(Toshi::TSystem::GetCStringPool()->Get(name));
	REQUIRE(accessor);
	CHECK(accessor->CallAccessGet(&info, value));
	return value;
}

} // namespace

TEST_SUITE("AParkInfo")
{
	TEST_CASE("the original's saves")
	{
		if (!jpog::test::OriginalPark::IsAvailable())
			return;
		SpeciesPark park;
		AParkInfo info;
		park.park.player.ModifyEntryFee(200 - static_cast<int>(park.park.player.GetEntryFee()));
		// No visitors come without dinosaurs, which are not in this part of the saves. The next arrival is moved a bit,
		// as the saved period is rounded.
		CHECK(jpog::test::CheckOriginalSaves(
		          "AParkInfo", [&](ASaveData& data) { info.Deserialise(data); },
		          [&](ASaveData& data) { info.Serialise(data); }, "NextArrivalTime", "VisitorThroughput = 0f;") > 0);
	}

	TEST_CASE("stars change a bit later than the rating")
	{
		SpeciesPark park;
		AParkInfo& info = park.park.info;
		ParkListener listener(info);
		CHECK(AParkInfo::ConvertTo10Rating(0.449f) == 4);
		CHECK(AParkInfo::ConvertTo10Rating(0.451f) == 5);
		info.ForceSetEsat(0.06f);
		CHECK(info.GetCurrent10Rating() == 0);
		CHECK(info.GetCurrentESAT() == 0.0f);
		CHECK(listener.ratings.empty());
		CHECK(g_aEvents.empty());
		info.ForceSetEsat(0.07f);
		CHECK(info.GetCurrent10Rating() == 1);
		CHECK(info.GetCurrentESAT() == 0.07f);
		CHECK(g_aEvents == Events{0x96, 0x5C});
		info.ForceSetEsat(0.2f); // the first star
		info.ForceSetEsat(0.6f);
		CHECK(g_aEvents == Events{0x96, 0x5C, 0x96, 0x5C, 0x96, 0x5C});
		g_aEvents.clear();
		info.ForceModifyEsat(-0.2f);
		CHECK(g_aEvents == Events{0x96, 0x5D});
		info.ForceModifyEsat(5.0f);
		CHECK(info.GetCurrentESAT() == 1.0f);
		CHECK(g_aEventDialogs == std::vector<int>{2});
		info.ForceSetEsat(0.0f);
		info.ForceSetEsat(1.0f);
		CHECK(g_aEventDialogs == std::vector<int>{2}); // only once
		CHECK(info.GetHighest10Rating() == 10);
		CHECK(listener.ratings == std::vector<int>{1, 102, 206, 604, 410, 1000, 10});
	}

	TEST_CASE("visitors come by helicopter" * doctest::skip(JPOG_TEST_TERRAIN == 0))
	{
		SpeciesPark park;
		AParkInfo& info = park.park.info;
		TestRoads roads(park.park, park.folder);
		roads.Build(4.0f, 4.0f, 28.0f, 4.0f);
		AUnitFactoryUnitType* type = park.units->GetUnitType("steg");
		TestBuilding building(type, 0, 10, 1.0f);
		building.PlaceAt(Toshi::TVector3(4.0f, 0.0f, 20.0f));
		TestEntrance first;
		TestEntrance second;
		CHECK_FALSE(info.DoesParkEntranceExist());
		for (TestEntrance* entrance : {&first, &second})
		{
			entrance->AUnitComponent::Initialise(building, type->GetProperties());
			entrance->HaveDeparted(); // nobody comes yet
			info.AddParkEntrance(entrance);
		}
		CHECK(info.GetNumParkEntrances() == 2);
		info.UpdateParkState(AParkManager::PARK_OPEN);
		CHECK(first.m_iParkState == AParkManager::PARK_OPEN);
		CHECK(second.m_iParkState == AParkManager::PARK_OPEN);

		// (0.1 - 0.2 * 200 / 5000) * 87500 / 900 = 8.944 visitors per month, four at a time.
		park.park.player.ModifyEntryFee(200 - static_cast<int>(park.park.player.GetEntryFee()));
		CHECK(info.GetNextArrivalTime() == doctest::Approx(0.4f * 134.161f));
		CHECK_FALSE(info.IsAnyArrivalOccurring());
		CHECK_FALSE(second.FreeForArrival()); // there is no road
		jpog::test::BuildingAccess::SetRoadPoint(building, roads.At(4, 4));
		CHECK(second.FreeForArrival());
		first.InitiateArrival(1, 0);
		CHECK(info.IsAnyArrivalOccurring());
		info.TimeUpdate(50.0f, AParkManager::PARK_OPEN);
		info.TimeUpdate(55.0f, AParkManager::PARK_CLOSED);
		CHECK(second.m_iNumArrivals == 0);
		info.TimeUpdate(55.0f, AParkManager::PARK_OPEN);
		CHECK(first.m_iNumArrivals == 1);
		CHECK(second.m_iNumArrivals == 1);
		{
			TestEntrance loaded;
			const std::string text = jpog::test::CheckSaved(second, loaded);
			CHECK(text.find("CurrentNumVis = 4") != std::string::npos);
			CHECK(text.find("CurrentEFEE = 200") != std::string::npos);
		}
		CHECK(info.GetNextArrivalTime() == doctest::Approx(55.0f + 134.161f));
		info.TimeUpdate(300.0f, AParkManager::PARK_OPEN);
		CHECK(second.m_iNumArrivals == 1);

		// Nobody comes without dinosaurs.
		park.SetConstant("ParkThroughputModifierNoDinos", "0");
		info.UpdateThroughput();
		CHECK(info.GetNextArrivalTime() == Toshi::TMath::MAXFLOAT);

		info.RemoveParkEntrance(&first);
		info.RemoveParkEntrance(&first);
		CHECK(info.GetNumParkEntrances() == 1);
		info.RemoveParkEntrance(&second);
		CHECK_FALSE(info.IsAnyArrivalOccurring());
		building.GetBuildingExitForIndex(0)->SetRoadPoint(&building, nullptr, false);
	}

	TEST_CASE("the best price for the gate")
	{
		SpeciesPark park;
		AParkInfo& info = park.park.info;
		APlayerInfo& player = park.park.player;
		const auto setFee = [&player](int fee) { player.ModifyEntryFee(fee - static_cast<int>(player.GetEntryFee())); };
		info.Create();
		// Without a rating, the income is highest at a fee of about 940.
		setFee(500);
		CHECK_FALSE(info.IsGatePriceTooExpensive(100));
		CHECK(info.IsGatePriceTooCheap(100));
		setFee(1500);
		CHECK(info.IsGatePriceTooExpensive(100));
		CHECK_FALSE(info.IsGatePriceTooCheap(100));
		setFee(100);
		CHECK_FALSE(info.IsGatePriceTooExpensive(100));

		bool canDecrease = false;
		bool canIncrease = false;
		info.CanModifyParkEntryFee(canDecrease, canIncrease);
		CHECK(canDecrease);
		CHECK(canIncrease);
		const auto modify = [&](int fee, int change)
		{
			setFee(fee);
			info.ModifyParkEntryFee(PPropertyValue(change));
			return static_cast<int>(player.GetEntryFee()) - fee;
		};
		CHECK(modify(390, 1) == 10);
		CHECK(modify(400, 1) == 20);
		CHECK(modify(1000, 1) == 50);
		CHECK(modify(400, -1) == -10);
		CHECK(modify(1000, -1) == -20);
		CHECK(modify(1010, -1) == -50);
		CHECK(Get(info, "ParkFee").GetInteger() == 960);
	}

	TEST_CASE("the rating follows the visitors that leave")
	{
		VisitorPark park;
		AParkInfo& info = park.park.info;
		ParkListener listener(info);
		TestVisitor happy(0.8f, 0.9f, 1.0f, 200);
		info.VisitorEnteredPark(happy);
		info.VisitorEnteredPark(happy);
		CHECK(info.GetVisitorPopulation() == 2);
		CHECK(Total(park, AParkStatistics::STATISTIC_VISITOR_POPULATION) == 2.0f);
		CHECK(info.GetVisitorViolentPopulation() == 2);
		// The bonus of the fee is 0.2, the score (0.2 + 0.8 * 0.8 + 0.9) * 0.45, and half of it without a dinosaur.
		// It counts for all here, usually for 0.3 / 10.
		park.SetConstant("ParkEsatDelta", "10");
		info.VisitorLeavingPark(happy, 0);
		CHECK(info.GetVisitorPopulation() == 1);
		CHECK(info.GetCurrentESAT() == doctest::Approx(0.39150f));
		CHECK(listener.ratings == std::vector<int>{4});
		park.SetConstant("ParkEsatDelta", ".3");
		g_aEvents.clear();
		info.VisitorLeavingPark(happy, 0);
		CHECK(g_aEvents.empty());

		// They complain about one thing.
		TestVisitor scared(0.0f, 0.0f, 0.05f, 0);
		info.VisitorLeavingPark(scared, 0);
		TestVisitor unhappy(0.0f, 0.05f, 1.0f, 0);
		info.VisitorLeavingPark(unhappy, 0);
		TestVisitor bored(0.05f, 1.0f, 1.0f, 0);
		info.VisitorLeavingPark(bored, 0);
		TestVisitor early(1.0f, 1.0f, 1.0f, 0);
		early.SetTimeInPark(15.0f);
		info.VisitorLeavingPark(early, 0);
		TestVisitor rescued(0.0f, 0.0f, 0.0f, 0);
		rescued.m_bIsRescued = true;
		info.VisitorLeavingPark(rescued, 0);
		CHECK(Total(park, AParkStatistics::STATISTIC_VISITOR_RESCUES) == 1.0f);
		CHECK(g_aEvents == Events{131, 132, 130, 133});

		info.CauseMessage(AParkInfo::MESSAGE_FATALITY);
		CHECK(g_aEvents.back() == 136);
	}

	TEST_CASE("dead visitors are expensive")
	{
		VisitorPark park;
		AParkInfo& info = park.park.info;
		APlayerInfo& player = park.park.player;
		ParkListener listener(info);
		info.Create();
		player.SetInitialMoney(20000);
		info.ForceSetEsat(0.5f);
		info.SetAverageSec(0.8f);
		TestVisitor visitor(1.0f, 1.0f, 1.0f, 0);
		visitor.m_bIsDead = true;
		info.VisitorLeavingPark(visitor, 0);
		CHECK(info.GetCurrentESAT() == doctest::Approx(0.4f));
		CHECK(info.GetAverageSec() == doctest::Approx(0.3f));
		CHECK(player.GetPlayerMoney() == 15000);
		CHECK(Get(info, "VisFatalityTotal").GetInteger() == 1);
		CHECK(Get(info, "StaffFatalityTotal").GetInteger() == 0);

		// Nobody pays for those in an emergency.
		park.park.SetParkState(AParkManager::PARK_EMERGENCY);
		info.VisitorLeavingPark(visitor, 0);
		park.park.SetParkState(AParkManager::PARK_OPEN);
		info.ToggleCheatNoFatalityCost();
		info.VisitorLeavingPark(visitor, 0);
		CHECK(info.GetCurrentESAT() == doctest::Approx(0.4f));
		CHECK(info.GetAverageSec() == 0.0f);
		CHECK(player.GetPlayerMoney() == 15000);
		CHECK(listener.costs == std::vector<int>{5000, 0, 0});

		CHECK(info.CanHaveVisitorFatalityMailTime(0.0f));
		info.SetVisitorFatalityMailTime(10.0f);
		CHECK_FALSE(info.CanHaveVisitorFatalityMailTime(12.5f));
		CHECK(info.CanHaveVisitorFatalityMailTime(13.0f));
	}

	TEST_CASE("what visitors feel and think")
	{
		VisitorPark park;
		AParkInfo& info = park.park.info;
		info.Create();
		InPark<TestVisitor> first(park, 0.5f, 0.25f, 1.0f, 200u);
		InPark<TestVisitor> second(park, 1.0f, 0.75f, 0.5f, 200u);
		InPark<TestBuilding> half(park, park.units->GetUnitType("steg"), 4, 8, 0.5f);
		InPark<TestBuilding> open(park, park.units->GetUnitType("steg"), 10, 0, 1.0f);
		info.VisitorEnteredPark(*first);
		info.VisitorEnteredPark(*second);
		info.VisitorChangedThought(0, 3, *first); // the other thinks nothing
		jpog::test::g_oRangers.UpdateServiceTarget(&*first, AServiceTarget::TARGET_VACCINATE);
		jpog::test::g_oRangers.UpdateServiceTarget(&*second, AServiceTarget::TARGET_VACCINATE);

		info.SetAverageSec(0.0f);
		park.park.time.IncrementTime(1.0f, true);
		info.TimeUpdate(1.0f, AParkManager::PARK_CLOSED);
		CHECK(info.GetVisitorViolentSat() == 0.5f);
		CHECK(info.GetVisitorViolentSec() == 0.75f);
		CHECK(info.GetVisitorViolentDExp() == 0.75f);
		CHECK(info.GetVisitorNeutralSat() == 0.0f);
		CHECK(Total(park, AParkStatistics::STATISTIC_VISITOR_AVERAGE_SEC) == 0.75f);
		// The buildings' health is 1 / 2, as only the last counts.
		CHECK(info.GetAverageSec() == doctest::Approx((0.75f * 0.9f + 0.5f * 0.1f) * 0.01f));
		// (4 * 4 / 8 + 10 * 10 / 50) / 2 * 2 / 12, without roads.
		CHECK(info.GetParkDensity() == doctest::Approx(4.0f / 12.0f));
		CHECK(Get(info, "ParkDensity").GetFloat() == info.GetParkDensity());

		const auto isThought = [](const PPropertyValue& value, int thought)
		{
			return value.GetTLString() ==
			       Toshi::TSystem::GetLocale()->Get(AVisitorData::sm_caVisitorThoughtData[thought].m_oComment.m_iText);
		};
		CHECK(isThought(Get(info, "VisitorThoughtDesc0"), 3));
		CHECK(isThought(Get(info, "VisitorViolentThoughtDesc"), 3));
		CHECK(Get(info, "VisitorViolentPopulation").GetInteger() == 2);
		CHECK(Get(info, "VisitorNeutralDExp").GetFloat() == 0.0f);
		CHECK(Get(info, "NumWaitingTasksRanger").GetInteger() == 2);
		CHECK(Get(info, "ParkCapacity").GetInteger() == 100);
	}

	TEST_CASE("types of visitors")
	{
		SpeciesPark park;
		AParkInfo info;
		info.Create();
		int counts[4] = {};
		for (int i = 0; i < 600; ++i)
			++counts[info.GetRandomVisitorExperienceType()];
		// The weights are 1, 1, 1 and 3.
		CHECK(counts[AVisitorTypeInfo::EXPERIENCE_VIOLENT] > 60);
		CHECK(counts[AVisitorTypeInfo::EXPERIENCE_NONVIOLENT] > 60);
		CHECK(counts[AVisitorTypeInfo::EXPERIENCE_ENVIRONMENTAL] > 60);
		CHECK(counts[AVisitorTypeInfo::EXPERIENCE_NEUTRAL] > 240);
	}

	TEST_CASE("cleaners")
	{
		VisitorPark park;
		AParkInfo& info = park.park.info;
		const std::string things = "Types { Type { Model = Bin; Style = Straight; Weight = 0; } }\n";
		park.folder.Write("Data/RoadAdd.ini", jpog::test::Bytes(things.begin(), things.end()));
		jpog::test::WriteUnit(park.folder, "bin.ini", "Unit { TClass = TestUnit; }\n");
		ARoadNetwork roads;
		jpog::test::ParkManagerAccess::SetRoadNetwork(&roads);
		TestVisitor visitor;
		for (int i = 0; i < 16; ++i)
			info.VisitorEnteredPark(visitor);
		// 16 visitors need two.
		for (int staff = 0; staff < 5; ++staff)
		{
			jpog::test::g_oCleaners.Set(1, staff);
			CHECK(info.GetCleanerVisitorLevel() == std::max(4 - staff, 0));
		}
		jpog::test::ParkManagerAccess::SetRoadNetwork(&park.park.roads);
	}

	TEST_CASE("one institute and five entrances")
	{
		SpeciesPark park;
		AParkInfo& info = park.park.info;
		Toshi::TLString reason;
		CHECK(info.CanBuildType("jpi", reason));
		CHECK_FALSE(info.DoesJPIBuildingExist());
		std::vector<TestEntrance> entrances(5);
		CHECK(info.CanBuildType("welccntr", reason));
		for (TestEntrance& entrance : entrances)
			info.AddParkEntrance(&entrance);
		CHECK_FALSE(info.CanBuildType("welccntr", reason));
		CHECK(info.CanBuildType("hatchery", reason));
		for (TestEntrance& entrance : entrances)
			info.RemoveParkEntrance(&entrance);
	}

	TEST_CASE("mail for new players")
	{
		SpeciesPark park;
		AParkInfo& info = park.park.info;
		park.Dino(0).SetDNA(60);
		info.TimeUpdate(1.0f, AParkManager::PARK_CLOSED);
		CHECK(g_aEvents == Events{0, 0x5E, 0x6A});
		info.TimeUpdate(2.0f, AParkManager::PARK_CLOSED);
		CHECK(g_aEvents.size() == 3);

		// Every month: the park has no hatchery, and the second building is damaged.
		g_aEvents.clear();
		InPark<TestBuilding> good(park, park.units->GetUnitType("steg"), 0, 0, 1.0f);
		InPark<TestBuilding> damaged(park, park.units->GetUnitType("steg"), 0, 0, 0.5f);
		park.park.time.IncrementTime(AParkManager::GAMEMONTHS_TO_ACTUALSECONDS + 1.0f, false);
		REQUIRE(park.park.time.IsNewMonth());
		info.TimeUpdate(3.0f, AParkManager::PARK_CLOSED);
		CHECK(std::count(g_aEvents.begin(), g_aEvents.end(), 1) == 1);
		CHECK(std::count(g_aEvents.begin(), g_aEvents.end(), 0x18) == 1); // damaged

		// The park's birthday.
		g_aShown.clear();
		info.SetParkOpened(static_cast<int>(park.park.time.GetCalanderMonth()),
		                   static_cast<int>(park.park.time.GetCalanderYear()));
		info.TimeUpdate(4.0f, AParkManager::PARK_CLOSED);
		info.TimeUpdate(4.0f, AParkManager::PARK_CLOSED);
		CHECK(g_aShown == std::vector<std::string>{"movie 2"});
	}

	TEST_CASE("opening the park")
	{
		SpeciesPark park;
		AParkInfo& info = park.park.info;
		bool canClose = true;
		bool canOpen = false;
		info.CanModifyParkStatus(canClose, canOpen);
		CHECK_FALSE(canClose);
		CHECK(canOpen);
		park.park.SetParkState(AParkManager::PARK_OPEN);
		info.CanModifyParkStatus(canClose, canOpen);
		CHECK(canClose);
		CHECK_FALSE(canOpen);
		info.ModifyParkStatus(PPropertyValue(1));
		CHECK(park.park.manager.GetParkState() == AParkManager::PARK_STATE_3);
	}
}

TEST_SUITE("AHeadOfficePerformanceData")
{
	// The message at the end of a quarter, with the park's own object.
	int GetMessage(SpeciesPark & park)
	{
		park.park.info.UpdateFinancialQuarter();
		return park.park.info.GetHeadOfficePerformanceData()->GetCurrentMessageId();
	}

	TEST_CASE("a warning before the end")
	{
		SpeciesPark park;
		AHeadOfficePerformanceData& data = *park.park.info.GetHeadOfficePerformanceData();
		CHECK(data.GetCurrentMessageId() == 0x2063);
		g_aShown.clear();
		park.park.player.SetInitialMoney(-10);
		CHECK(GetMessage(park) == 0x2097);
		CHECK(data.IsCurrentlyMoneyWarning());
		CHECK(g_aShown == std::vector<std::string>{"event 2"});
		CHECK(g_aEvents == Events{0x1C});
		CHECK(GetMessage(park) == 0x2083);
		CHECK(data.IsCurrentlyMoneyGameOver());
		CHECK(g_aEventDialogs == std::vector<int>{3});
		park.park.player.SetInitialMoney(10);
		CHECK(GetMessage(park) == 0x2098);
		CHECK(GetMessage(park) == 0x2063); // in the first quarter
		CHECK(data.GetCurrentFaceType() == AHeadOfficePerformanceData::FACE_HAMMOND);

		data.Clear();
		park.park.player.SetInitialMoney(-100001);
		CHECK(GetMessage(park) == 0x2084);
	}

	TEST_CASE("what happened in the last quarter")
	{
		SpeciesPark park;
		AParkInfo& info = park.park.info;
		park.park.player.SetInitialMoney(5000);
		float time = 0.0f;
		for (int i = 0; i < 12; ++i)
			park.park.statistics.TimeUpdate(time += AParkManager::GAMEWEEKS_TO_ACTUALSECONDS);
		REQUIRE(park.park.statistics.GetCurrentQuartersCount() == 1);
		CHECK(GetMessage(park) == 0x2085);
		park.park.SetParkState(AParkManager::PARK_OPEN);
		info.HaveHadHerbivoreSlaughter();
		info.HaveHadTornado();
		info.HaveHadTornadoFatality();
		CHECK(GetMessage(park) == 0x2088);
		info.HaveHadTornado();
		CHECK(GetMessage(park) == 0x2089);
		info.HaveHadHerbivoreSlaughter();
		CHECK(GetMessage(park) == 0x208D);
		info.SetAverageSec(0.1f);
		CHECK(GetMessage(park) == 0x207B);
		info.ForceSetEsat(1.0f);
		CHECK(GetMessage(park) == 0x2099);
	}
}

TEST_SUITE("AParkManager")
{
	TEST_CASE("opening, closing and emergencies")
	{
		SpeciesPark park;
		AParkManager& manager = park.park.manager;
		const auto isSirenOn = []
		{
			return std::any_of(jpog::test::g_aChannels.begin(), jpog::test::g_aChannels.end(),
			                   [](const auto& channel) { return channel.second.sound == 7; });
		};
		Toshi::TLString heading;
		Toshi::TLString question;
		Toshi::TLString action;
		CHECK_FALSE(manager.ToggleParkEmergencyMode()); // not in a closed park
		CHECK_FALSE(manager.GetToggleParkEmergencyInfo(heading, question, action));
		CHECK(manager.GetToggleParkOpenClosedInfo(heading, question, action));

		CHECK(manager.ToggleParkOpenClosed());
		CHECK(manager.GetParkState() == AParkManager::PARK_OPEN);
		CHECK_FALSE(manager.SetParkState(AParkManager::PARK_OPEN));
		CHECK(manager.GetToggleParkEmergencyInfo(heading, question, action));
		CHECK(manager.ToggleParkEmergencyMode());
		CHECK(manager.IsEmergencyMode());
		CHECK(isSirenOn());
		CHECK(manager.GetToggleParkOpenClosedState() == AParkManager::PARK_OPEN);
		CHECK(manager.ToggleParkEmergencyMode());
		CHECK(manager.GetParkState() == AParkManager::PARK_OPEN);
		CHECK_FALSE(isSirenOn());
		CHECK(manager.ToggleParkOpenClosed());
		CHECK(manager.GetParkState() == AParkManager::PARK_STATE_3);
		CHECK(manager.GetToggleParkEmergencyState() == AParkManager::PARK_EMERGENCY);
	}
}

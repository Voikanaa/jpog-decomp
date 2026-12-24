#include "game/ACorporateInfo.h"
#include "game/AParkStatistics.h"
#include "game/APlayerInfo.h"
#include "game/OriginalSaves.h"
#include "game/SaveFixture.h"
#include "game/SpeciesPark.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TSystem.h"

#include <doctest/doctest.h>
#include <string>
#include <vector>

using jpog::test::g_aFloatingTexts;
using jpog::test::SpeciesPark;
using Statistic = AParkStatistics::Statistic;

namespace
{

struct MoneyListener
{
	explicit MoneyListener(APlayerInfo& player)
	{
		listener.Connect(&player.GetMoneyChangeEmitter(), this, OnChange, 0);
	}

	static bool TSTDCALL OnChange(MoneyListener* self, APlayerInfo*, APlayerInfo::MoneyChangeEvent* event)
	{
		self->changes.push_back(event->m_iChange);
		return false;
	}

	std::vector<int> changes;
	Toshi::TListener<MoneyListener, APlayerInfo, APlayerInfo::MoneyChangeEvent> listener;
};

struct PreviewListener
{
	explicit PreviewListener(APlayerInfo& player)
	{
		listener.Connect(&player.GetMoneyPreviewEmitter(), this, OnPreview, 0);
	}

	static bool TSTDCALL OnPreview(PreviewListener* self, APlayerInfo*, APlayerInfo::MoneyPreviewEvent* event)
	{
		self->values.push_back(event->IsActive() ? event->GetPreviewValue() : -1);
		return false;
	}

	std::vector<int> values;
	Toshi::TListener<PreviewListener, APlayerInfo, APlayerInfo::MoneyPreviewEvent> listener;
};

float Total(SpeciesPark& park, AParkStatistics::StatisticType type)
{
	return park.park.statistics.GetStatistic(type).GetTotal();
}

} // namespace

TEST_SUITE("APlayerInfo")
{
	TEST_CASE("paying and earning")
	{
		SpeciesPark park;
		APlayerInfo& player = park.park.player;
		MoneyListener listener(player);
		player.SetInitialMoney(100);
		CHECK(player.CanCost(100, APlayerInfo::MONEY_RESEARCH));
		CHECK_FALSE(player.CanCost(101, APlayerInfo::MONEY_BUILDING));
		CHECK_FALSE(player.CanCost(1, APlayerInfo::MONEY_VISITORS)); // not something to pay for
		CHECK_FALSE(player.HaveCost(101, APlayerInfo::MONEY_DINOSAURS));
		CHECK(player.HaveCost(40, APlayerInfo::MONEY_DINOSAURS));
		CHECK(player.HaveCost(-10, APlayerInfo::MONEY_BUILDING));
		CHECK(player.HaveCost(100, APlayerInfo::MONEY_UPKEEP));
		CHECK(player.GetPlayerMoney() == -30);
		player.EarnProfit(50, APlayerInfo::MONEY_VISITORS);
		player.EarnProfit(0, APlayerInfo::MONEY_VISITORS);
		player.EarnProfit(-5, APlayerInfo::MONEY_VISITORS);
		CHECK(player.GetPlayerMoney() == 15);
		CHECK(listener.changes == std::vector<int>{0, -40, 10, -100, 50, 5});
		CHECK(Total(park, AParkStatistics::STATISTIC_DINO_EXPENSE) == 40.0f);
		CHECK(Total(park, AParkStatistics::STATISTIC_DINO_AND_FATALITY_EXPENSE) == 40.0f);
		CHECK(Total(park, AParkStatistics::STATISTIC_INFRASTRUCTURE_EXPENSE) == -10.0f);
		CHECK(Total(park, AParkStatistics::STATISTIC_STRUCTURE_INCOME) == 55.0f);
		CHECK(Total(park, AParkStatistics::STATISTIC_TOTAL_PROFIT) == -85.0f);
		CHECK(Total(park, AParkStatistics::STATISTIC_TOTAL_INCOME) == 50.0f);
		CHECK(Total(park, AParkStatistics::STATISTIC_TOTAL_EXPENSE) == 135.0f);

		jpog::test::g_bMoneyIgnored = true;
		CHECK(player.HaveCost(1000, APlayerInfo::MONEY_BUILDING));
		jpog::test::g_bMoneyIgnored = false;
		player.SetMoneySystemEnabled(false);
		CHECK_FALSE(player.HaveCost(1, APlayerInfo::MONEY_BUILDING));
		player.EarnProfit(1, APlayerInfo::MONEY_VISITORS);
		CHECK(player.GetPlayerMoney() == 15);
		player.CheatHalveMoney();
		CHECK(player.GetPlayerMoney() == 7);
	}

	TEST_CASE("previews and floating amounts")
	{
		SpeciesPark park;
		APlayerInfo& player = park.park.player;
		PreviewListener listener(player);
		player.SetInitialMoney(10);
		CHECK(player.SetMoneyPreview(10, APlayerInfo::MONEY_BUILDING, Toshi::TLString()));
		CHECK_FALSE(player.SetMoneyPreview(11, APlayerInfo::MONEY_BUILDING, Toshi::TLString()));
		player.ClearMoneyPreview();
		CHECK(listener.values == std::vector<int>{10, 11, -1});

		g_aFloatingTexts.clear();
		const Toshi::TVector3 position(1.0f, 2.0f, 3.0f);
		player.AddMoneyChange(position, 0, false);
		player.AddMoneyChange(position, 5, false);
		player.AddMoneyChange(position, 5, true);
		player.AddMoneyChange(position, 5, true);
		player.Update(0.0f);
		player.AddMoneyChange(position, 5, true);
		jpog::test::g_bMissionSiteB = true;
		player.AddMoneyChange(position, 5, true);
		REQUIRE(g_aFloatingTexts.size() == 4);
		CHECK(g_aFloatingTexts[0].height == -3.0f);
		CHECK(g_aFloatingTexts[1].height == -3.0f);
		CHECK(g_aFloatingTexts[2].height == -3.2f);
		CHECK(g_aFloatingTexts[3].height == -3.0f);
	}

	TEST_CASE("types and saving")
	{
		SpeciesPark park;
		CHECK(APlayerInfo::IsMoneyTypeIncome(APlayerInfo::MONEY_FOSSILS_SOLD));
		CHECK_FALSE(APlayerInfo::IsMoneyTypeIncome(APlayerInfo::MONEY_UPKEEP));
		CHECK(APlayerInfo::IsMoneyTypeExpense(APlayerInfo::MONEY_FATALITIES));
		CHECK_FALSE(APlayerInfo::IsMoneyTypeExpense(APlayerInfo::MONEY_PARK_GATE));
		park.park.player.SetInitialMoney(1234);
		park.park.player.SetEntryFee(20);
		APlayerInfo other;
		jpog::test::CheckSaved(park.park.player, other);
		CHECK(other.GetPlayerMoney() == 1234);
		CHECK(other.GetEntryFee() == 20);
		other.ModifyEntryFee(-30);
		CHECK(other.GetEntryFee() == 0);
	}

	TEST_CASE("the original's saves")
	{
		if (!jpog::test::OriginalPark::IsAvailable())
			return;
		const jpog::test::OriginalPark park;
		APlayerInfo player;
		CHECK(jpog::test::CheckOriginalSaves(
		          "APlayerInfo", [&](ASaveData& data) { player.Deserialise(data); },
		          [&](ASaveData& data) { player.Serialise(data); }) > 0);
	}
}

TEST_SUITE("AParkStatistics")
{
	TEST_CASE("the kinds of values")
	{
		SpeciesPark park;
		AParkStatistics& statistics = park.park.statistics;
		statistics.AccumulateStatistic(AParkStatistics::STATISTIC_TAX_PAID, 3.0f);
		statistics.AccumulateStatistic(AParkStatistics::STATISTIC_TAX_PAID, 4.0f);
		statistics.SetStatistic(AParkStatistics::STATISTIC_VISITOR_SATISFACTION, 12.0f);
		statistics.AccumulateStatistic(AParkStatistics::STATISTIC_DINO_POPULATION, 2.0f);
		statistics.AccumulateStatistic(AParkStatistics::STATISTIC_DINO_POPULATION, -1.0f);
		const Statistic& sum = statistics.GetStatistic(AParkStatistics::STATISTIC_TAX_PAID);
		CHECK(sum.GetValue(Statistic::NEW_WEEK, 0) == 7.0f);
		CHECK(sum.GetValue(Statistic::NEW_YEAR, 0) == 7.0f);
		CHECK(sum.GetTotal() == 7.0f);
		const Statistic& average = statistics.GetStatistic(AParkStatistics::STATISTIC_VISITOR_SATISFACTION);
		CHECK(average.GetValue(Statistic::NEW_WEEK, 0) == 12.0f);
		CHECK(average.GetValue(Statistic::NEW_MONTH, 0) == 3.0f);
		CHECK(average.GetValue(Statistic::NEW_QUARTER, 0) == 1.0f);
		const Statistic& maximum = statistics.GetStatistic(AParkStatistics::STATISTIC_DINO_POPULATION);
		CHECK(maximum.GetValue(Statistic::NEW_MONTH, 0) == 1.0f);

		using Toshi::TSystem;
		CHECK(statistics.FindStatisticType(TSystem::GetCStringPool()->Get("TaxPaid")) ==
		      AParkStatistics::STATISTIC_TAX_PAID);
		ABaseAccessor* accessor =
		    statistics.GetAccessorTable()->FindAccessor(TSystem::GetCStringPool()->Get("TaxPaidNewMonth"));
		REQUIRE(accessor != nullptr);
		PPropertyValue value;
		CHECK(accessor->CallAccessGet(&statistics, value));
		CHECK(value.GetFloat() == 7.0f);
		CHECK_FALSE(accessor->CallAccessSet(&statistics, value));
	}

	TEST_CASE("weeks, months and quarters")
	{
		SpeciesPark park;
		AParkStatistics& statistics = park.park.statistics;
		const Statistic& sum = statistics.GetStatistic(AParkStatistics::STATISTIC_TAX_PAID);
		float time = 0.0f;
		const auto addWeek = [&]
		{
			time += AParkManager::GAMEWEEKS_TO_ACTUALSECONDS;
			statistics.TimeUpdate(time);
		};
		statistics.AccumulateStatistic(AParkStatistics::STATISTIC_TAX_PAID, 5.0f);
		addWeek();
		CHECK(statistics.GetCurrentWeeksCount() == 1);
		CHECK(sum.GetValue(Statistic::NEW_WEEK, 0) == 0.0f);
		CHECK(sum.GetValue(Statistic::LAST_WEEK, 0) == 5.0f);
		CHECK(sum.GetValue(Statistic::NEW_MONTH, 0) == 5.0f);
		statistics.TimeUpdate(time);
		CHECK(statistics.GetCurrentWeeksCount() == 1);
		for (int i = 0; i < 11; ++i)
		{
			CHECK_FALSE(statistics.IsNewQuarter());
			addWeek();
		}
		CHECK(statistics.IsNewQuarter());
		CHECK(jpog::test::g_aEvents.back() == 0x1C); // the head office's report about the closed park
		CHECK(statistics.GetCurrentWeeksCount() == 0);
		CHECK(statistics.GetCurrentMonthsCount() == 0);
		CHECK(statistics.GetCurrentQuartersCount() == 1);
		CHECK(sum.GetValue(Statistic::NEW_QUARTER, 1) == 0.0f);
		CHECK(sum.GetValue(Statistic::LAST_QUARTER, 1) == 5.0f);
		CHECK(sum.GetValue(Statistic::NEW_HALF_YEAR, 1) == 5.0f);

		AParkStatistics other;
		jpog::test::CheckSaved(statistics, other);
		CHECK(other.GetCurrentQuartersCount() == 1);
	}

	TEST_CASE("the original's saves")
	{
		if (!jpog::test::OriginalPark::IsAvailable())
			return;
		const jpog::test::OriginalPark park;
		AParkStatistics statistics;
		CHECK(jpog::test::CheckOriginalSaves(
		          "AParkStatistics", [&](ASaveData& data) { statistics.Deserialise(data); },
		          [&](ASaveData& data) { statistics.Serialise(data); }) > 0);
	}
}

TEST_CASE("ACorporateInfo: opinion and saving")
{
	SpeciesPark park;
	ACorporateInfo corporate;
	corporate.ForceSetCphil(0.6f);
	CHECK(corporate.GetCurrentCEO() == ACorporateInfo::CEO_PLEASED);
	corporate.ForceSetCphil(0.5f);
	CHECK(corporate.GetCurrentCEO() == ACorporateInfo::CEO_DISPLEASED);
	CHECK(corporate.GetCurrentTaxRate() == 0.0f);
	corporate.TimeUpdate(1.0f, 1.0f);
	ACorporateInfo other;
	jpog::test::CheckSaved(corporate, other);
	CHECK(other.GetCurrentCPHIL() == corporate.GetCurrentCPHIL());

	if (!jpog::test::OriginalPark::IsAvailable())
		return;
	CHECK(jpog::test::CheckOriginalSaves(
	          "ACorporateInfo", [&](ASaveData& data) { other.Deserialise(data); },
	          [&](ASaveData& data) { other.Serialise(data); }) > 0);
}

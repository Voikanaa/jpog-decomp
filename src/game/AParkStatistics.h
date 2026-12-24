#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "game/AAccessor.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/strings/TCStringPool.h"

#include <memory>

class ASaveData;
class PPropertyValue;

// Counts what happens in the park, by week, month and quarter (SimJP.exe).
class AParkStatistics : public Toshi::TObject
{
public:
	enum StatisticType : int // our names, after those that missions use
	{
		STATISTIC_VISITOR_ARRIVALS,
		STATISTIC_VISITOR_POPULATION,
		STATISTIC_VISITOR_SATISFACTION,
		STATISTIC_VISITOR_FATALITIES_COUNT,
		STATISTIC_VISITOR_FATALITIES_EXPENSE,
		STATISTIC_VISITOR_RESCUES,
		STATISTIC_VISITOR_AVERAGE_SEC,
		STATISTIC_VISITOR_AVERAGE_SAT,
		STATISTIC_VISITOR_AVERAGE_D_EXP,
		STATISTIC_DINO_BREAKOUTS,
		STATISTIC_DINO_SPECIES,
		STATISTIC_DINO_POPULATION,
		STATISTIC_DINO_POP_SMALL_HERBIVORES,
		STATISTIC_DINO_POP_LARGE_HERBIVORES,
		STATISTIC_DINO_POP_SMALL_CARNIVORES,
		STATISTIC_DINO_POP_LARGE_CARNIVORES,
		STATISTIC_STRUCTURE_COUNT,
		STATISTIC_STRUCTURE_INCOME,
		STATISTIC_STRUCTURE_EXPENSE,
		STATISTIC_INFRASTRUCTURE_EXPENSE,
		STATISTIC_DINO_EXPENSE,
		STATISTIC_DINO_INCOME,
		STATISTIC_DINO_AND_FATALITY_EXPENSE,
		STATISTIC_RESEARCH_EXPENSE,
		STATISTIC_STAFF_FATALITIES_COUNT,
		STATISTIC_PARK_GATE_INCOME,
		STATISTIC_PLAYER_CASH,
		STATISTIC_STRUCTURE_PROFIT,
		STATISTIC_PARK_RATING,
		STATISTIC_CPHIL,
		STATISTIC_TAX_RATE,
		STATISTIC_TAX_PAID,
		STATISTIC_TOTAL_PROFIT,
		STATISTIC_TOTAL_INCOME,
		STATISTIC_TOTAL_EXPENSE,
		STATISTIC_STAFF_POPULATION,
		STATISTIC_CLEANER_POPULATION,
		STATISTIC_RANGER_HELICOPTER_POPULATION,
		STATISTIC_COUNT
	};

	// The values of the last weeks, months and quarters, the newest first (our names, except for the class).
	class Statistic
	{
	public:
		enum Kind : int // how to get the value of a longer time from shorter ones
		{
			KIND_SUM,
			KIND_OLDEST,
			KIND_AVERAGE,
			KIND_MAX
		};
		enum Period : int
		{
			NEW_WEEK,
			NEW_MONTH,
			NEW_QUARTER,
			NEW_HALF_YEAR,
			NEW_YEAR,
			LAST_WEEK,
			LAST_MONTH,
			LAST_QUARTER,
			LAST_HALF_YEAR,
			LAST_YEAR,
			TOTAL,
			PERIOD_COUNT
		};

		Statistic();
		~Statistic();
		Statistic(const Statistic&) = delete;
		Statistic& operator=(const Statistic&) = delete;

		void Create(const char* name, Kind kind);
		void Set(float value);
		void Accumulate(float amount);
		void StartWeek();
		void StartMonth();
		void StartQuarter();
		void Serialise(ASaveData& data);
		void Deserialise(ASaveData& data);

		const Toshi::TPCString& GetName() const { return m_sName; }
		// `quarter` is the number of the current one since the park started.
		float GetValue(Period period, int quarter) const;
		float GetQuarter(int quartersAgo) const { return m_pQuarters[quartersAgo]; }
		float GetTotal() const { return m_fTotal; }

	private:
		float Combine(const float* values, int count) const;

		static constexpr int NUM_VALUES = 24;

		Kind m_eKind;
		signed char m_iNumWeeks;
		signed char m_iNumMonths;
		signed char m_iNumQuarters;
		float* m_pWeeks;
		float* m_pMonths;
		float* m_pQuarters;
		float m_fTotal;
		Toshi::TPCString m_sName;
	};

	// At the end of a quarter (our description).
	struct ParkStatisticsEvent
	{
	};

	AParkStatistics();
	~AParkStatistics() override;

	Toshi::TClass& GetClass() const override;

	void TimeUpdate(float time); // of the park
	bool Serialise(ASaveData& data);
	bool Deserialise(ASaveData& data);

	// Both do nothing while a game is loaded.
	void SetStatistic(StatisticType type, float value);
	void AccumulateStatistic(StatisticType type, float amount);

	const Statistic& GetStatistic(StatisticType type) const;
	StatisticType FindStatisticType(const Toshi::TPCString& name) const; // the last one if there is none
	int GetCurrentWeeksCount();                                          // of the month
	int GetCurrentMonthsCount();                                         // of the quarter
	int GetCurrentQuartersCount();
	bool IsNewQuarter(); // since the last update

	// The values by names such as "ParkRatingNewWeek".
	AAccessorTable* GetAccessorTable();
	void AccessGet(int* const indices, int count, PPropertyValue& value);

	Toshi::TEmitter<AParkStatistics, ParkStatisticsEvent>& GetEventEmitter();

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Statistic m_aStatistics[STATISTIC_COUNT];
	int m_iCurrentWeeks;
	int m_iCurrentMonths;
	int m_iCurrentQuarters;
	Statistic m_aUnused[10];
	float m_fNextWeek;
	AAccessorTable m_oAccessorTable;
	bool m_bIsNewQuarter;
	Toshi::TEmitter<AParkStatistics, ParkStatisticsEvent> m_oEventEmitter;
};

JPOG_ASSERT_SIZE(AParkStatistics::Statistic, 0x1C);
JPOG_ASSERT_SIZE(AParkStatistics, 0x574);

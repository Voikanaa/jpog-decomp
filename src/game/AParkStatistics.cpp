#include "game/AParkStatistics.h"

#include "game/AMissionController.h"
#include "game/AParkInfo.h"
#include "game/AParkManager.h"
#include "game/ASaveData.h"
#include "game/ParkState.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <string>

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_CLASS(AParkStatistics, TObject)

namespace
{

constexpr int WEEKS_IN_MONTH = 4;
constexpr int MONTHS_IN_QUARTER = 3;

using Statistic = AParkStatistics::Statistic;

const struct
{
	const char* name;
	Statistic::Kind kind;
} STATISTICS[AParkStatistics::STATISTIC_COUNT] = {{"VisitorArrivals", Statistic::KIND_SUM},
                                                  {"VisitorPopulation", Statistic::KIND_MAX},
                                                  {"VisitorSatisfaction", Statistic::KIND_AVERAGE},
                                                  {"VisitorFatalitiesCount", Statistic::KIND_SUM},
                                                  {"VisitorFatalitiesExpense", Statistic::KIND_SUM},
                                                  {"VisitorRescues", Statistic::KIND_SUM},
                                                  {"VisitorAverageSec", Statistic::KIND_AVERAGE},
                                                  {"VisitorAverageSat", Statistic::KIND_AVERAGE},
                                                  {"VisitorAverageDExp", Statistic::KIND_AVERAGE},
                                                  {"DinosaurBreakouts", Statistic::KIND_SUM},
                                                  {"DinosaurSpecies", Statistic::KIND_MAX},
                                                  {"DinosaurPopulation", Statistic::KIND_MAX},
                                                  {"DinosaurPopSmallHerbivores", Statistic::KIND_MAX},
                                                  {"DinosaurPopLargeHerbivores", Statistic::KIND_MAX},
                                                  {"DinosaurPopSmallCarnivores", Statistic::KIND_MAX},
                                                  {"DinosaurPopLargeCarnivores", Statistic::KIND_MAX},
                                                  {"StructureCount", Statistic::KIND_MAX},
                                                  {"StructureIncome", Statistic::KIND_SUM},
                                                  {"StructureExpense", Statistic::KIND_SUM},
                                                  {"InfrastructureExpense", Statistic::KIND_SUM},
                                                  {"DinosaurExpense", Statistic::KIND_SUM},
                                                  {"DinosaurIncome", Statistic::KIND_SUM},
                                                  {"DinosaurAndFatalityExpense", Statistic::KIND_SUM},
                                                  {"ResearchExpense", Statistic::KIND_SUM},
                                                  {"StaffFatalitiesCount", Statistic::KIND_SUM},
                                                  {"ParkGateIncome", Statistic::KIND_SUM},
                                                  {"PlayerCash", Statistic::KIND_SUM},
                                                  {"StructureProfit", Statistic::KIND_SUM},
                                                  {"ParkRating", Statistic::KIND_SUM},
                                                  {"CPHIL", Statistic::KIND_SUM},
                                                  {"TaxRate", Statistic::KIND_MAX},
                                                  {"TaxPaid", Statistic::KIND_SUM},
                                                  {"TotalProfit", Statistic::KIND_SUM},
                                                  {"TotalIncome", Statistic::KIND_SUM},
                                                  {"TotalExpense", Statistic::KIND_SUM},
                                                  {"StaffPopulation", Statistic::KIND_MAX},
                                                  {"CleanerPopulation", Statistic::KIND_MAX},
                                                  {"RangerHelicopterPopulation", Statistic::KIND_MAX}};

const char* const PERIOD_NAMES[Statistic::PERIOD_COUNT] = {"NewWeek",      "NewMonth", "NewQuarter", "NewHalfYear",
                                                           "NewYear",      "LastWeek", "LastMonth",  "LastQuarter",
                                                           "LastHalfYear", "LastYear", "Total"};

// Meant to make room for a new value, but the original copies the first one into all others.
void Shift(float* values, int count)
{
	for (int i = 1; i < count; ++i)
		values[i] = values[i - 1];
}

} // namespace

AParkStatistics::Statistic::Statistic()
    : m_eKind(KIND_SUM), m_iNumWeeks(0), m_iNumMonths(0), m_iNumQuarters(0), m_pWeeks(nullptr), m_pMonths(nullptr),
      m_pQuarters(nullptr), m_fTotal(0.0f)
{
}

AParkStatistics::Statistic::~Statistic()
{
	delete[] m_pWeeks;
	delete[] m_pMonths;
	delete[] m_pQuarters;
}

void AParkStatistics::Statistic::Create(const char* name, Kind kind)
{
	m_eKind = kind;
	m_iNumWeeks = m_iNumMonths = m_iNumQuarters = NUM_VALUES;
	m_pWeeks = new float[NUM_VALUES]();
	m_pMonths = new float[NUM_VALUES]();
	m_pQuarters = new float[NUM_VALUES]();
	m_sName = Toshi::TSystem::GetCStringPool()->Get(name);
}

float AParkStatistics::Statistic::Combine(const float* values, int count) const
{
	if (m_eKind == KIND_OLDEST)
		return values[count - 1];
	float result = 0.0f;
	for (int i = 0; i < count; ++i)
		result = m_eKind == KIND_MAX ? std::max(result, values[i]) : result + values[i];
	return m_eKind == KIND_AVERAGE ? result / static_cast<float>(count) : result;
}

void AParkStatistics::Statistic::Set(float value)
{
	m_pWeeks[0] = value;
	m_pMonths[0] = Combine(m_pWeeks, WEEKS_IN_MONTH);
	m_pQuarters[0] = Combine(m_pMonths, MONTHS_IN_QUARTER);
	m_fTotal = value;
}

void AParkStatistics::Statistic::Accumulate(float amount)
{
	if (m_eKind != KIND_SUM)
	{
		Set(amount + m_fTotal);
		return;
	}
	m_pWeeks[0] += amount;
	m_pMonths[0] += amount;
	m_pQuarters[0] += amount;
	m_fTotal += amount;
}

void AParkStatistics::Statistic::StartWeek()
{
	Shift(m_pWeeks, m_iNumWeeks);
	m_pWeeks[0] = 0.0f;
}

void AParkStatistics::Statistic::StartMonth()
{
	Shift(m_pMonths, m_iNumMonths);
	m_pMonths[0] = m_eKind == KIND_SUM ? 0.0f : Combine(m_pWeeks, WEEKS_IN_MONTH);
}

void AParkStatistics::Statistic::StartQuarter()
{
	Shift(m_pQuarters, m_iNumQuarters);
	m_pQuarters[0] = m_eKind == KIND_SUM ? 0.0f : Combine(m_pMonths, MONTHS_IN_QUARTER);
}

void AParkStatistics::Statistic::Serialise(ASaveData& data)
{
	data.PutValue("WeeklyValues", m_pWeeks, m_iNumWeeks);
	data.PutValue("MonthlyValues", m_pMonths, m_iNumMonths);
	data.PutValue("QuarterlyValues", m_pQuarters, m_iNumQuarters);
	data.PutValue("LifetimeValue", m_fTotal);
}

void AParkStatistics::Statistic::Deserialise(ASaveData& data)
{
	data.GetValue("WeeklyValues", m_pWeeks, m_iNumWeeks);
	data.GetValue("MonthlyValues", m_pMonths, m_iNumMonths);
	data.GetValue("QuarterlyValues", m_pQuarters, m_iNumQuarters);
	data.GetValue("LifetimeValue", m_fTotal);
}

float AParkStatistics::Statistic::GetValue(Period period, int quarter) const
{
	const int quartersInHalfYear = quarter % 2 + 1; // that have started
	const int quartersInYear = quarter % 4 + 1;
	switch (period)
	{
	case NEW_WEEK:
		return m_pWeeks[0];
	case NEW_MONTH:
		return m_pMonths[0];
	case NEW_QUARTER:
		return m_pQuarters[0];
	case NEW_HALF_YEAR:
		return Combine(m_pQuarters, quartersInHalfYear);
	case NEW_YEAR:
		return Combine(m_pQuarters, quartersInYear);
	case LAST_WEEK:
		return m_pWeeks[1];
	case LAST_MONTH:
		return m_pMonths[1];
	case LAST_QUARTER:
		return m_pQuarters[1];
	case LAST_HALF_YEAR:
		return Combine(m_pQuarters + quartersInHalfYear, 2);
	case LAST_YEAR:
		return Combine(m_pQuarters + quartersInYear, 4);
	case TOTAL:
		return m_fTotal;
	default:
		return 0.0f;
	}
}

AParkStatistics::AParkStatistics()
    : m_iCurrentWeeks(0), m_iCurrentMonths(0), m_iCurrentQuarters(0),
      m_fNextWeek(AParkManager::GAMEWEEKS_TO_ACTUALSECONDS), m_bIsNewQuarter(false), m_oEventEmitter(this)
{
	for (int i = 0; i < STATISTIC_COUNT; ++i)
	{
		m_aStatistics[i].Create(STATISTICS[i].name, STATISTICS[i].kind);
		for (int period = 0; period < Statistic::PERIOD_COUNT; ++period)
		{
			int indices[] = {i, period};
			m_oAccessorTable.AddAccessor(new AIndexedAccessor(
			    (std::string(STATISTICS[i].name) + PERIOD_NAMES[period]).c_str(), indices, 2,
			    static_cast<AIndexedAccessor::GetMethod>(&AParkStatistics::AccessGet), nullptr, nullptr, nullptr));
		}
	}
}

AParkStatistics::~AParkStatistics() = default;

void AParkStatistics::TimeUpdate(float time)
{
	m_bIsNewQuarter = false;
	if (time < m_fNextWeek)
		return;
	m_fNextWeek = time + AParkManager::GAMEWEEKS_TO_ACTUALSECONDS;
	if (++m_iCurrentWeeks == WEEKS_IN_MONTH)
	{
		m_iCurrentWeeks = 0;
		if (++m_iCurrentMonths == MONTHS_IN_QUARTER)
		{
			m_iCurrentMonths = 0;
			++m_iCurrentQuarters;
			m_bIsNewQuarter = true;
			for (Statistic& statistic : m_aStatistics)
				statistic.StartQuarter();
		}
		for (Statistic& statistic : m_aStatistics)
			statistic.StartMonth();
	}
	for (Statistic& statistic : m_aStatistics)
		statistic.StartWeek();

	AMissionController& missions = *AMissionController::GetInstance();
	if (m_bIsNewQuarter && missions.IsWorldBuilderGame() && !missions.IsMissionSiteB(-1))
	{
		AParkManager::GetParkInfo()->UpdateFinancialQuarter();
		ParkStatisticsEvent event;
		m_oEventEmitter.Throw(&event);
	}
}

bool AParkStatistics::Serialise(ASaveData& data)
{
	data.PutValue("StatCount", static_cast<int>(STATISTIC_COUNT));
	for (Statistic& statistic : m_aStatistics)
		statistic.Serialise(data);
	data.PutValue("CurrentWeeks", m_iCurrentWeeks);
	data.PutValue("CurrentMonths", m_iCurrentMonths);
	data.PutValue("CurrentQuarters", m_iCurrentQuarters);
	data.PutValue("NextWeek", m_fNextWeek);
	return true;
}

bool AParkStatistics::Deserialise(ASaveData& data)
{
	int count;
	data.GetValue("StatCount", count);
	for (Statistic& statistic : m_aStatistics)
		statistic.Deserialise(data);
	data.GetValue("CurrentWeeks", m_iCurrentWeeks);
	data.GetValue("CurrentMonths", m_iCurrentMonths);
	data.GetValue("CurrentQuarters", m_iCurrentQuarters);
	data.GetValue("NextWeek", m_fNextWeek);
	return true;
}

void AParkStatistics::SetStatistic(StatisticType type, float value)
{
	if (!jpog::IsLoadingGame())
		m_aStatistics[type].Set(value);
}

void AParkStatistics::AccumulateStatistic(StatisticType type, float amount)
{
	if (!jpog::IsLoadingGame())
		m_aStatistics[type].Accumulate(amount);
}

const AParkStatistics::Statistic& AParkStatistics::GetStatistic(StatisticType type) const
{
	return m_aStatistics[type];
}

AParkStatistics::StatisticType AParkStatistics::FindStatisticType(const Toshi::TPCString& name) const
{
	int type = 0;
	while (type < STATISTIC_COUNT - 1 && m_aStatistics[type].GetName() != name)
		++type;
	return static_cast<StatisticType>(type);
}

int AParkStatistics::GetCurrentWeeksCount()
{
	return m_iCurrentWeeks;
}

int AParkStatistics::GetCurrentMonthsCount()
{
	return m_iCurrentMonths;
}

int AParkStatistics::GetCurrentQuartersCount()
{
	return m_iCurrentQuarters;
}

bool AParkStatistics::IsNewQuarter()
{
	return m_bIsNewQuarter;
}

AAccessorTable* AParkStatistics::GetAccessorTable()
{
	return &m_oAccessorTable;
}

void AParkStatistics::AccessGet(int* const indices, int, PPropertyValue& value)
{
	value = m_aStatistics[indices[0]].GetValue(static_cast<Statistic::Period>(indices[1]),
	                                           AParkManager::GetParkStats()->GetCurrentQuartersCount());
}

Toshi::TEmitter<AParkStatistics, AParkStatistics::ParkStatisticsEvent>& AParkStatistics::GetEventEmitter()
{
	return m_oEventEmitter;
}

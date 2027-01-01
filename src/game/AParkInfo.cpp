#include "game/AParkInfo.h"

#include "game/ACleanerControllerList.h"
#include "game/ACommonBuildingComponent.h"
#include "game/AConstants.h"
#include "game/ADNAManager.h"
#include "game/AFeatureInfo.h"
#include "game/AFossilHuntManager.h"
#include "game/AHeadOfficeGameEventDialog.h"
#include "game/AHeadOfficePerformanceData.h"
#include "game/ALocale.h"
#include "game/AMessagePopupState.h"
#include "game/AMissionController.h"
#include "game/AParkEntranceComponent.h"
#include "game/AParkEventSystem.h"
#include "game/AParkStatistics.h"
#include "game/AParkTime.h"
#include "game/APlayerInfo.h"
#include "game/ARangerControllerList.h"
#include "game/AResearchItem.h"
#include "game/AResearchManager.h"
#include "game/ARoadNetwork.h"
#include "game/ARootStateController.h"
#include "game/ASaveData.h"
#include "game/ASoundManager.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "game/AVisitorCommentData.h"
#include "game/AVisitorInterface.h"
#include "game/ParkState.h"
#include "game/SaveSection.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/kernel/strings/TCStringPool.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <cmath>

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TSystem;

JPOG_DEFINE_CLASS_WITH_VERSION(AParkInfo, TObject, 0x10005)

const float AParkInfo::sm_fFatalityMailPeriod = 3.0f;
const int AParkInfo::MAX_BUILDING_ENTRANCES_ALLOWED = 5;
int AParkInfo::sm_cpszEvent[7] = {130, 132, 131, 133, 134, 135, 136};

namespace
{

// The park's events; our names.
enum Event
{
	EVENT_CREATE_DINOSAUR = 0,
	EVENT_BUILD_HATCHERY = 1,
	EVENT_OPEN_PARK = 2,
	EVENT_HAMMOND_REPORT = 0x1B,
	EVENT_LUDLOW_REPORT = 0x1C,
	EVENT_NO_RANGERS = 0x1D,
	EVENT_RATING_UP = 0x5C,
	EVENT_RATING_DOWN = 0x5D,
	EVENT_FOSSIL_HUNT_READY = 0x5E,
	EVENT_FOSSIL_TEAM_IDLE = 0x5F,
	EVENT_MORE_FOSSIL_TEAMS = 0x60,
	EVENT_RESEARCH_READY = 0x6A,
	EVENT_RESEARCH_IDLE = 0x6B,
	EVENT_RATING_CHANGED = 0x96
};

constexpr int NO_COMMENT = 0x30C4; // the text of thoughts that aren't shown

AUnitBuilding& GetBuilding(AUnit& unit)
{
	return static_cast<AUnitBuilding&>(unit);
}

// Rounds down, or up with a chance of the fraction.
int RoundRandomly(float value)
{
	const float fraction = value - static_cast<float>(static_cast<int>(value));
	const int whole = static_cast<int>(value);
	return jpog::GetGameRandom().GetFloat() < fraction ? whole + 1 : whole;
}

const AParkStatistics::Statistic& GetStatistic(AParkStatistics::StatisticType type)
{
	return AParkManager::GetParkStats()->GetStatistic(type);
}

void SetTotal(PPropertyValue& value, AParkStatistics::StatisticType type)
{
	value = TMath::RoundToInt(GetStatistic(type).GetTotal());
}

void SetRecent(PPropertyValue& value, AParkStatistics::StatisticType type)
{
	value = TMath::RoundToInt(GetStatistic(type).GetQuarter(0));
}

// Without visitors, there is no thought.
void SetThought(PPropertyValue& value, int thought, int population)
{
	Toshi::TLocale* locale = TSystem::GetLocale();
	value = population == 0 ? locale->GetTemporary(Toshi::TWString())
	                        : locale->Get(AVisitorInterface::GetCommentDataForIndex(thought).m_iText);
}

} // namespace

AParkInfo::ParkRatingChangeEvent::ParkRatingChangeEvent(int newRating, int oldRating)
    : m_iNewRating(newRating), m_iOldRating(oldRating)
{
}

AParkInfo::ParkRatingChangeEvent& AParkInfo::ParkRatingChangeEvent::operator=(const ParkRatingChangeEvent& other) =
    default;

int AParkInfo::ParkRatingChangeEvent::GetOld10Rating()
{
	return m_iOldRating;
}

int AParkInfo::ParkRatingChangeEvent::GetNew10Rating()
{
	return m_iNewRating;
}

AParkInfo::HumanFatalityEvent::HumanFatalityEvent(const Toshi::TManagedPtr<AUnitProxy>& unit, int moneyCost,
                                                  HumanType type)
    : m_pUnit(unit), m_iMoneyCost(moneyCost), m_eHumanType(type)
{
}

AParkInfo::HumanFatalityEvent::HumanFatalityEvent(const HumanFatalityEvent& other) = default;

AParkInfo::HumanFatalityEvent& AParkInfo::HumanFatalityEvent::operator=(const HumanFatalityEvent& other) = default;

AParkInfo::HumanFatalityEvent::~HumanFatalityEvent() = default;

AUnit* AParkInfo::HumanFatalityEvent::GetUnit()
{
	return m_pUnit ? m_pUnit->GetUnit() : nullptr;
}

int AParkInfo::HumanFatalityEvent::GetMoneyCost()
{
	return m_iMoneyCost;
}

AParkInfo::HumanFatalityEvent::HumanType AParkInfo::HumanFatalityEvent::GetHumanType()
{
	return m_eHumanType;
}

AParkInfo::AParkInfo()
    : m_fEsat(AConstants::GetFloatConstant(AConstantTypes::ParkStartEsat)), m_fDisplayedEsat(m_fEsat),
      m_iVisitorPopulation(0), m_aiTypePopulation{}, m_fVisitorThroughput(0.0f), m_fAverageSec(0.5f),
      m_fAveragePop(0.0f), m_fHeliLoading(0.0f), m_fHeliPeriod(TMath::MAXFLOAT), m_fNextArrivalTime(TMath::MAXFLOAT),
      m_bHaveHadArrival(false), m_fTerrainScore(0.0f), m_fDensityScore(0.0f), m_fNextVDistUpdateTime(0.0f),
      m_afVDistWeights{}, m_afVDistWeightsFinal{}, m_afVDistOffsetAdv{}, m_piThoughtCounts(new int[NUM_THOUGHTS]()),
      m_aiTopThoughts{}, m_aiTypeTopThought{}, m_afTypeSatisfaction{}, m_afTypeSecurity{}, m_afTypeDinoExperience{},
      m_fNextFossilMarketTime(AConstants::GetFloatConstant(AConstantTypes::FossilMarketAfterParkOpenDelay)),
      m_oRatingChangeEmitter(this), m_oFatalityEmitter(this), m_bBirthdayEvent(false), m_bFatalityEvent(false),
      m_bOneStarEvent(false), m_bThreeStarEvent(false), m_bFiveStarEvent(false), m_bHasFinancialWarning(false),
      m_bInitialMailSent(false), m_iParkOpenedMonth(-1), m_iParkOpenedYear(-1),
      m_pPerformanceData(new AHeadOfficePerformanceData), m_bCheatNoFatalityCost(false), m_iCurrent10Rating(0),
      m_iHighest10Rating(0), m_fLastFatalityMailTime(-sm_fFatalityMailPeriod)
{
	for (int*& counts : m_apiTypeThoughtCounts)
		counts = new int[NUM_THOUGHTS]();
}

AParkInfo::~AParkInfo()
{
	delete[] m_piThoughtCounts;
	for (int* counts : m_apiTypeThoughtCounts)
		delete[] counts;
	// They belong to their buildings.
	while (!m_oParkEntrances.IsEmpty())
		m_oParkEntrances.Remove(m_oParkEntrances.Begin());
	delete m_pPerformanceData;
}

void AParkInfo::Create()
{
	m_afVDistWeights[AVisitorTypeInfo::EXPERIENCE_VIOLENT] =
	    AConstants::GetFloatConstant(AConstantTypes::ParkVDistStartViolent);
	m_afVDistWeightsFinal[AVisitorTypeInfo::EXPERIENCE_VIOLENT] =
	    AConstants::GetFloatConstant(AConstantTypes::ParkVDistBaseViolent);
	m_afVDistWeights[AVisitorTypeInfo::EXPERIENCE_NONVIOLENT] =
	    AConstants::GetFloatConstant(AConstantTypes::ParkVDistStartNonViolent);
	m_afVDistWeightsFinal[AVisitorTypeInfo::EXPERIENCE_NONVIOLENT] =
	    AConstants::GetFloatConstant(AConstantTypes::ParkVDistBaseNonViolent);
	m_afVDistWeights[AVisitorTypeInfo::EXPERIENCE_ENVIRONMENTAL] =
	    AConstants::GetFloatConstant(AConstantTypes::ParkVDistStartEnvironmental);
	m_afVDistWeightsFinal[AVisitorTypeInfo::EXPERIENCE_ENVIRONMENTAL] =
	    AConstants::GetFloatConstant(AConstantTypes::ParkVDistBaseEnvironmental);
	m_afVDistWeights[AVisitorTypeInfo::EXPERIENCE_NEUTRAL] =
	    AConstants::GetFloatConstant(AConstantTypes::ParkVDistStartNeutral);
	m_afVDistWeightsFinal[AVisitorTypeInfo::EXPERIENCE_NEUTRAL] =
	    AConstants::GetFloatConstant(AConstantTypes::ParkVDistBaseNeutral);
	UpdateVDistFinalWeights();
	ChangeESAT(m_fEsat, false);

	AAccessorTable& table = m_oAccessorTable;
	table.Initialise(nullptr);
	const auto add = [&table](const char* name, void (AParkInfo::*get)(PPropertyValue&),
	                          void (AParkInfo::*canModify)(bool&, bool&) = nullptr,
	                          void(AParkInfo::* modify)(const PPropertyValue&) = nullptr)
	{
		table.AddAccessor(name, static_cast<AAccessor::GetMethod>(get), nullptr,
		                  static_cast<AAccessor::CanModifyMethod>(canModify),
		                  static_cast<AAccessor::SetMethod>(modify));
	};
	const auto addInt = [&table](const char* name, int (AParkInfo::*get)())
	{ table.AddAccessor(new jpog::GetAccessor<AParkInfo, int>(name, get)); };
	const auto addFloat = [&table](const char* name, float (AParkInfo::*get)())
	{ table.AddAccessor(new jpog::GetAccessor<AParkInfo, float>(name, get)); };

	add("ParkFee", &AParkInfo::GetParkEntryFee, &AParkInfo::CanModifyParkEntryFee, &AParkInfo::ModifyParkEntryFee);
	add("ParkStatus", &AParkInfo::GetParkStatus, &AParkInfo::CanModifyParkStatus, &AParkInfo::ModifyParkStatus);
	add("ParkPopulation", &AParkInfo::GetParkPopulation);
	add("ParkCapacity", &AParkInfo::GetParkCapacity);
	add("ParkDensity", &AParkInfo::GetParkDensity);
	add("BreakoutsTotal", &AParkInfo::GetBreakoutsTotal);
	add("BreakoutsRecent", &AParkInfo::GetBreakoutsRecent);
	add("VisFatalityTotal", &AParkInfo::GetVisFatalityTotal);
	add("VisFatalityRecent", &AParkInfo::GetVisFatalityRecent);
	add("StaffFatalityTotal", &AParkInfo::GetStaffFatalityTotal);
	add("StaffFatalityRecent", &AParkInfo::GetStaffFatalityRecent);
	add("SecurityRating", &AParkInfo::GetParkSecurityRating);
	addInt("NumWaitingTasksCleaner", &AParkInfo::GetNumWaitingTasksCleaner);
	addInt("NumWaitingTasksRanger", &AParkInfo::GetNumWaitingTasksRanger);
	static const char* const s_apThoughtNames[NUM_TOP_THOUGHTS] = {"VisitorThoughtDesc0", "VisitorThoughtDesc1",
	                                                               "VisitorThoughtDesc2"};
	for (int i = 0; i < NUM_TOP_THOUGHTS; ++i)
	{
		table.AddAccessor(new AIndexedAccessor(
		    s_apThoughtNames[i], i, static_cast<AIndexedAccessor::GetMethod>(&AParkInfo::GetTopVisitorThought), nullptr,
		    nullptr, nullptr));
	}
	addInt("VisitorNeutralPopulation", &AParkInfo::GetVisitorNeutralPopulation);
	add("VisitorNeutralThoughtDesc", &AParkInfo::GetVisitorNeutralThoughtDesc);
	addFloat("VisitorNeutralSat", &AParkInfo::GetVisitorNeutralSat);
	addFloat("VisitorNeutralSec", &AParkInfo::GetVisitorNeutralSec);
	addFloat("VisitorNeutralDExp", &AParkInfo::GetVisitorNeutralDExp);
	addInt("VisitorViolentPopulation", &AParkInfo::GetVisitorViolentPopulation);
	add("VisitorViolentThoughtDesc", &AParkInfo::GetVisitorViolentThoughtDesc);
	addFloat("VisitorViolentSat", &AParkInfo::GetVisitorViolentSat);
	addFloat("VisitorViolentSec", &AParkInfo::GetVisitorViolentSec);
	addFloat("VisitorViolentDExp", &AParkInfo::GetVisitorViolentDExp);
	addInt("VisitorNonViolentPopulation", &AParkInfo::GetVisitorNonViolentPopulation);
	add("VisitorNonViolentThoughtDesc", &AParkInfo::GetVisitorNonViolentThoughtDesc);
	addFloat("VisitorNonViolentSat", &AParkInfo::GetVisitorNonViolentSat);
	addFloat("VisitorNonViolentSec", &AParkInfo::GetVisitorNonViolentSec);
	addFloat("VisitorNonViolentDExp", &AParkInfo::GetVisitorNonViolentDExp);
	addInt("VisitorEnvironmentalPopulation", &AParkInfo::GetVisitorEnvironmentalPopulation);
	add("VisitorEnvironmentalThoughtDesc", &AParkInfo::GetVisitorEnvironmentalThoughtDesc);
	addFloat("VisitorEnvironmentalSat", &AParkInfo::GetVisitorEnvironmentalSat);
	addFloat("VisitorEnvironmentalSec", &AParkInfo::GetVisitorEnvironmentalSec);
	addFloat("VisitorEnvironmentalDExp", &AParkInfo::GetVisitorEnvironmentalDExp);
}

bool AParkInfo::OnMovieFinished(AParkInfo*, AGameController*, AGameController::MovieFinishedEvent*)
{
	return true;
}

bool AParkInfo::Serialise(ASaveData& data)
{
	data.PutValue("BdayEvent", m_bBirthdayEvent);
	data.PutValue("FatalityEvent", m_bFatalityEvent);
	data.PutValue("m_bOneTimeOneStarParkRatingEvent", m_bOneStarEvent);
	data.PutValue("m_bOneTimeThreeStarParkRatingEvent", m_bThreeStarEvent);
	data.PutValue("m_bOneTimeFiveStarParkRatingEvent", m_bFiveStarEvent);
	data.PutValue("HasFinancialWarning", m_bHasFinancialWarning);
	data.PutValue("NextFossilMarketTime", m_fNextFossilMarketTime);
	data.PutValue("Esat", m_fEsat);
	data.PutValue("VisitorThroughput", m_fVisitorThroughput);
	data.PutValue("AverageSec", m_fAverageSec);
	data.PutValue("AveragePop", m_fAveragePop);
	data.PutValue("HeliLoading", m_fHeliLoading);
	data.PutValue("HeliPeriod", m_fHeliPeriod);
	data.PutValue("NextArrivalTime", m_fNextArrivalTime);
	data.PutValue("HaveHadArrival", m_bHaveHadArrival);
	data.PutValue("TerrainScore", m_fTerrainScore);
	data.PutValue("DensityScore", m_fDensityScore);
	data.PutValue("NextVDistUpdateTime", m_fNextVDistUpdateTime);
	data.PutValue("VDistWeights", m_afVDistWeights, NUM_VISITOR_TYPES);
	data.PutValue("VDistWeightsFinal", m_afVDistWeightsFinal, NUM_VISITOR_TYPES);
	data.PutValue("VDistOffsetAdv", m_afVDistOffsetAdv, NUM_VISITOR_TYPES);
	jpog::SerialiseSection(data, *m_pPerformanceData);
	data.PutValue("Highest10Rating", m_iHighest10Rating);
	data.PutValue("DisplayedEsat", m_fDisplayedEsat);
	data.PutValue("Current10Rating", m_iCurrent10Rating);
	return true;
}

bool AParkInfo::Deserialise(ASaveData& data)
{
	const unsigned int version = data.GetClassVersionMinor(m_sClass);
	if (version >= 1)
	{
		data.GetValue("BdayEvent", m_bBirthdayEvent);
		data.GetValue("FatalityEvent", m_bFatalityEvent);
		data.GetValue("m_bOneTimeOneStarParkRatingEvent", m_bOneStarEvent);
		data.GetValue("m_bOneTimeThreeStarParkRatingEvent", m_bThreeStarEvent);
		data.GetValue("m_bOneTimeFiveStarParkRatingEvent", m_bFiveStarEvent);
		data.GetValue("HasFinancialWarning", m_bHasFinancialWarning);
	}
	if (version >= 2)
		data.GetValue("NextFossilMarketTime", m_fNextFossilMarketTime);
	data.GetValue("Esat", m_fEsat);
	data.GetValue("VisitorThroughput", m_fVisitorThroughput);
	data.GetValue("AverageSec", m_fAverageSec);
	data.GetValue("AveragePop", m_fAveragePop);
	data.GetValue("HeliLoading", m_fHeliLoading);
	data.GetValue("HeliPeriod", m_fHeliPeriod);
	data.GetValue("NextArrivalTime", m_fNextArrivalTime);
	data.GetValue("HaveHadArrival", m_bHaveHadArrival);
	data.GetValue("TerrainScore", m_fTerrainScore);
	data.GetValue("DensityScore", m_fDensityScore);
	data.GetValue("NextVDistUpdateTime", m_fNextVDistUpdateTime);
	data.GetValue("VDistWeights", m_afVDistWeights, NUM_VISITOR_TYPES);
	data.GetValue("VDistWeightsFinal", m_afVDistWeightsFinal, NUM_VISITOR_TYPES);
	data.GetValue("VDistOffsetAdv", m_afVDistOffsetAdv, NUM_VISITOR_TYPES);
	// Older saves also have the visitors' thoughts, but the visitors count theirs again when they are loaded.
	std::fill_n(m_piThoughtCounts, NUM_THOUGHTS, 0);
	if (data.GetClassVersionMajor(AHeadOfficePerformanceData::m_sClass) >= 1)
		jpog::DeserialiseSection(data, *m_pPerformanceData);
	if (version >= 4)
		data.GetValue("Highest10Rating", m_iHighest10Rating);
	if (version >= 5)
	{
		data.GetValue("DisplayedEsat", m_fDisplayedEsat);
		data.GetValue("Current10Rating", m_iCurrent10Rating);
	}
	else
	{
		m_fDisplayedEsat = m_fEsat;
		m_iCurrent10Rating = ConvertTo10Rating(m_fEsat);
	}
	m_bInitialMailSent = true;
	ChangeESAT(m_fEsat, false);
	m_fLastFatalityMailTime = -sm_fFatalityMailPeriod;
	ParkRatingChangeEvent event(m_iCurrent10Rating, m_iCurrent10Rating);
	m_oRatingChangeEmitter.Throw(&event);
	return true;
}

void AParkInfo::TimeUpdate(float time, AParkManager::ParkState parkState)
{
	const AParkTime& parkTime = *AParkManager::GetParkTime();
	if (parkState == AParkManager::PARK_OPEN && time > m_fNextArrivalTime)
		NewVisitorArrival(time);
	if (time > m_fNextFossilMarketTime)
	{
		Toshi::TRandom& random = jpog::GetGameRandom();
		const float minPeriod = AConstants::GetFloatConstant(AConstantTypes::ParkAcquisitionMinPeriod);
		const float maxPeriod = AConstants::GetFloatConstant(AConstantTypes::ParkAcquisitionMaxPeriod);
		const float period = random.GetFloat() * (maxPeriod - minPeriod) + minPeriod;
		m_fNextFossilMarketTime = period + time;
		const int minItems = AConstants::GetIntConstant(AConstantTypes::ParkAcquisitionMinItems);
		const int maxItems = AConstants::GetIntConstant(AConstantTypes::ParkAcquisitionMaxItems);
		const float items = random.GetFloat() * static_cast<float>(maxItems - minItems) + static_cast<float>(minItems);
		AParkManager::GetDNAManager()->UpdateFossilMarket(TMath::RoundToInt(items));
	}
	if (!m_bInitialMailSent)
	{
		m_bInitialMailSent = true;
		SendInitialMail();
	}
	if (AParkManager::GetParkTime()->IsNewMonth())
	{
		UpdateMonthStats();
		SendHintMail();
	}
	if (AParkManager::GetParkTime()->IsNewSecond())
	{
		UpdateAverageVisitorDrives();
		UpdateDensity();
		if (m_iVisitorPopulation == 0)
		{
			const float esat = m_fEsat - AConstants::GetFloatConstant(AConstantTypes::ParkRatingNoVisitorLeech);
			ChangeESAT(esat >= 0.0f ? esat : 0.0f, true);
		}
		const float rate = AConstants::GetFloatConstant(AConstantTypes::ParkVDistChangeRate);
		for (int i = 0; i < NUM_VISITOR_TYPES; ++i)
			m_afVDistWeights[i] = m_afVDistWeightsFinal[i] * rate + (1.0f - rate) * m_afVDistWeights[i];
		UpdateTopVisitorThoughts();
	}
	if (parkTime.GetTotalParkTime() > m_fNextVDistUpdateTime)
		UpdateVDistFinalWeights();
}

void AParkInfo::UpdateParkState(AParkManager::ParkState parkState)
{
	for (AParkEntranceComponent* entrance = m_oParkEntrances.Begin(); entrance != m_oParkEntrances.End();
	     entrance = entrance->Next())
		entrance->UpdateParkState(parkState);
}

void AParkInfo::UpdateFinancialQuarter()
{
	m_pPerformanceData->RecalculateMessage();
	if (m_pPerformanceData->IsCurrentlyMoneyWarning())
		jpog::QueueGameEvent(jpog::GAME_EVENT_MONEY_WARNING);
	else if (m_pPerformanceData->IsCurrentlyMoneyGameOver())
		jpog::FadeInHeadOfficeEvent(AHeadOfficeGameEventDialog::EVENT_MONEY_GAME_OVER);
	const bool isHammond = m_pPerformanceData->GetCurrentFaceType() == AHeadOfficePerformanceData::FACE_HAMMOND;
	AParkManager::GetParkEventSystem()->AddEvent(isHammond ? EVENT_HAMMOND_REPORT : EVENT_LUDLOW_REPORT, false, 0,
	                                             0.0f);
}

void AParkInfo::UpdateThroughput()
{
	const float throughput = CalculateThroughput(AParkManager::GetPlayerInfo()->GetEntryFee());
	float visitors = throughput * (1.0f - m_fDensityScore);
	if (AParkManager::GetDNAManager()->GetDinoList()->GetDinoPop() == 0)
		visitors = visitors * AConstants::GetFloatConstant(AConstantTypes::ParkThroughputModifierNoDinos);
	if (m_fVisitorThroughput == visitors)
		return;
	m_fVisitorThroughput = visitors;

	// Helicopters are both fuller and more frequent if more visitors come.
	const float maxLoading = AConstants::GetFloatConstant(AConstantTypes::ParkMaxHelicopterLoading);
	const float ratio =
	    visitors / (maxLoading * AConstants::GetFloatConstant(AConstantTypes::ParkMaxHelicopterFrequency));
	const float root = static_cast<float>(std::sqrt(static_cast<double>(ratio)));
	m_fHeliLoading = static_cast<float>(std::max(TMath::FloorToInt(root * maxLoading), 1));
	const float frequency = m_fVisitorThroughput / m_fHeliLoading;
	if (frequency < 0.0001f)
	{
		m_fNextArrivalTime = TMath::MAXFLOAT;
		m_fHeliPeriod = TMath::MAXFLOAT;
		return;
	}
	const float period = AParkManager::GAMEMONTHS_TO_ACTUALSECONDS / frequency;
	if (m_fHeliPeriod == period)
		return;
	if (m_fHeliPeriod >= 1e10f)
	{
		const float wait = m_bHaveHadArrival ? period : 0.4f * period;
		m_fNextArrivalTime = wait + AParkManager::GetParkTime()->GetOpenParkTime();
	}
	else
		m_fNextArrivalTime = (period - m_fHeliPeriod) + m_fNextArrivalTime;
	m_fHeliPeriod = period;
}

float AParkInfo::CalculateThroughput(unsigned int entryFee)
{
	const float fee = static_cast<float>(entryFee);
	const float minSatisfaction = AConstants::GetFloatConstant(AConstantTypes::ParkKSatMin);
	const float maxSatisfaction = AConstants::GetFloatConstant(AConstantTypes::ParkKSatMax);
	const float maxFee = static_cast<float>(AConstants::GetIntConstant(AConstantTypes::ParkMaxEntryFee));
	const float base = maxSatisfaction - ((maxSatisfaction - minSatisfaction) * fee) / maxFee;
	return ((base + (1.0f - base) * m_fEsat) * AConstants::GetFloatConstant(AConstantTypes::ParkKValue)) /
	       (fee + AConstants::GetFloatConstant(AConstantTypes::ParkKFee));
}

float AParkInfo::GetCurrentESAT() const
{
	return m_fDisplayedEsat;
}

void AParkInfo::ForceSetEsat(float esat)
{
	ChangeESAT(esat, true);
}

void AParkInfo::ForceModifyEsat(float change)
{
	float esat = m_fEsat + change;
	TMath::Clip(esat, 0.0f, 1.0f);
	ChangeESAT(esat, true);
}

int AParkInfo::ConvertTo10Rating(float esat)
{
	return static_cast<int>(esat * 10.0f + 0.5f);
}

int AParkInfo::GetCurrent10Rating() const
{
	return m_iCurrent10Rating;
}

int AParkInfo::GetHighest10Rating() const
{
	return m_iHighest10Rating;
}

Toshi::TEmitter<AParkInfo, AParkInfo::ParkRatingChangeEvent>& AParkInfo::GetParkRatingChangeEmitter()
{
	return m_oRatingChangeEmitter;
}

void AParkInfo::ChangeESAT(float esat, bool isShown)
{
	constexpr float STARS_CHANGE = 0.065f; // how far from the stars the rating has to be before they change
	m_fEsat = esat;
	const int oldRating = m_iCurrent10Rating;
	const float oldEsat = static_cast<float>(oldRating) / 10.0f;
	const float difference = std::fabs(oldEsat - esat);
	const int rating = ConvertTo10Rating(m_fEsat);
	if (rating != oldRating && difference < STARS_CHANGE)
	{
		m_fDisplayedEsat = oldEsat;
		UpdateThroughput();
		return;
	}

	m_fDisplayedEsat = m_fEsat;
	if (isShown)
	{
		ParkRatingChangeEvent event(rating, oldRating);
		m_oRatingChangeEmitter.Throw(&event);
		AParkEventSystem& events = *AParkManager::GetParkEventSystem();
		if (!m_bFiveStarEvent && rating == 10)
		{
			m_bFiveStarEvent = true;
			m_bThreeStarEvent = true;
			m_bOneStarEvent = true;
			jpog::FadeInHeadOfficeEvent(AHeadOfficeGameEventDialog::EVENT_FIVE_STARS);
		}
		else if (!m_bThreeStarEvent && rating >= 6)
		{
			m_bThreeStarEvent = true;
			m_bOneStarEvent = true;
			events.AddEvent(EVENT_RATING_CHANGED, false, 0, 0.0f);
			events.AddEvent(EVENT_RATING_UP, PPropertyValue(rating), true, 6, 60.0f);
		}
		else if (!m_bOneStarEvent && rating == 2)
		{
			m_bOneStarEvent = true;
			events.AddEvent(EVENT_RATING_CHANGED, false, 0, 0.0f);
			events.AddEvent(EVENT_RATING_UP, PPropertyValue(rating), true, 5, 60.0f);
		}
		else if (rating != oldRating)
		{
			events.AddEvent(EVENT_RATING_CHANGED, false, 0, 0.0f);
			events.AddEvent(rating > oldRating ? EVENT_RATING_UP : EVENT_RATING_DOWN, PPropertyValue(rating), false, 0,
			                0.0f);
		}
	}
	m_iCurrent10Rating = rating;
	m_iHighest10Rating = std::max(m_iHighest10Rating, rating);
	UpdateThroughput();
}

float AParkInfo::GetAverageSec() const
{
	return m_fAverageSec;
}

void AParkInfo::SetAverageSec(float security)
{
	m_fAverageSec = security;
}

void AParkInfo::ChangeSecurity(float security)
{
	m_fAverageSec = security;
	TMath::Clip(m_fAverageSec, 0.0f, 1.0f);
}

float AParkInfo::GetAveragePop() const
{
	return m_fAveragePop;
}

float AParkInfo::GetParkDensity()
{
	return m_fDensityScore;
}

void AParkInfo::UpdateDensity()
{
	m_fDensityScore = CalculateDensity();
	UpdateThroughput();
}

float AParkInfo::CalculateDensity()
{
	if (m_iVisitorPopulation == 0)
		return 0.0f;
	const float roads = AParkManager::GetRoadNetwork()->GetRoadDensityScore();
	float buildings = 0.0f;
	Toshi::TNodeList<AUnit>& units = AUnitManager::GetUnitManager()->GetUnitList();
	for (AUnit* unit = units.Begin(); unit != units.End(); unit = unit->Next())
	{
		if (unit->IsDying() || !unit->IsBuilding())
			continue;
		const ACommonBuildingComponent& component = *GetBuilding(*unit).GetCommonBuildingComponent();
		const int population = component.GetPopulation();
		const int capacity = component.GetCapacity();
		const float squared = static_cast<float>(population * population);
		const float score = capacity == 0 ? squared / 50.0f : squared / static_cast<float>(capacity);
		buildings = score + buildings;
	}
	const float visitors = static_cast<float>(static_cast<unsigned int>(m_iVisitorPopulation));
	const float score = roads + buildings;
	float density = score / visitors;
	const int lowPopulation = AConstants::GetIntConstant(AConstantTypes::ParkDensityLowPopulationScaleOff);
	if (m_iVisitorPopulation < lowPopulation)
		density = density * (visitors / static_cast<float>(lowPopulation));
	return density < 1.0f ? density : 1.0f;
}

void AParkInfo::UpdateAverageVisitorDrives()
{
	for (int i = 0; i < NUM_VISITOR_TYPES; ++i)
	{
		m_afTypeSatisfaction[i] = 0.0f;
		m_afTypeSecurity[i] = 0.0f;
		m_afTypeDinoExperience[i] = 0.0f;
	}
	float satisfaction = 0.0f;
	float security = 0.0f;
	float dinoExperience = 0.0f;
	int visitorCount = 0;
	float health =
	    0.0f; // Quirk `park-building-health`: the original only keeps the last building's instead of adding them
	int buildingCount = 0;
	Toshi::TNodeList<AUnit>& units = AUnitManager::GetUnitManager()->GetUnitList();
	for (AUnit* unit = units.Begin(); unit != units.End(); unit = unit->Next())
	{
		if (unit->IsDying() || unit->IsUnitDead())
			continue;
		if (unit->IsVisitor())
		{
			AVisitorInterface& visitor = static_cast<AVisitorInterface&>(*unit);
			const int type = visitor.GetVisitorTypeInfo().GetExperienceType();
			const float visitorSatisfaction = visitor.GetVisitorDrive(AVisitorInterface::DRIVE_SATISFACTION);
			const float visitorSecurity = visitor.GetVisitorDrive(AVisitorInterface::DRIVE_SECURITY);
			const float visitorExperience = visitor.GetVisitorDrive(AVisitorInterface::DRIVE_DINO_EXPERIENCE);
			++visitorCount;
			satisfaction += visitorSatisfaction;
			security += visitorSecurity;
			dinoExperience += visitorExperience;
			m_afTypeSatisfaction[type] += visitorSatisfaction;
			m_afTypeSecurity[type] += visitorSecurity;
			m_afTypeDinoExperience[type] += visitorExperience;
		}
		else if (unit->IsBuilding())
		{
			health = GetBuilding(*unit).GetHealthRatio();
			++buildingCount;
		}
	}
	float averageHealth = 0.0f;
	if (buildingCount > 0)
	{
		const float scale = 1.0f / static_cast<float>(buildingCount);
		averageHealth = health * scale;
	}

	float healthWeight = AConstants::GetFloatConstant(AConstantTypes::ParkSecNoVisitorBuildingWeight);
	float maxSecurity = AConstants::GetFloatConstant(AConstantTypes::ParkSecNoVisitorMaxScore);
	if (visitorCount > 0)
	{
		const float scale = 1.0f / static_cast<float>(visitorCount);
		satisfaction = satisfaction * scale;
		dinoExperience = dinoExperience * scale;
		security = security * scale;
		healthWeight = AConstants::GetFloatConstant(AConstantTypes::ParkSecBuildingHealthWeight);
		maxSecurity = 1.0f;
	}
	else
		security = AConstants::GetFloatConstant(AConstantTypes::ParkSecNoVisitorDefaultScore);

	float parkSecurity = averageHealth * healthWeight + (1.0f - healthWeight) * security;
	if (AParkManager::GetParkManager()->GetRangerControllerList()->GetNumControllers() == 0 &&
	    AParkManager::GetDNAManager()->GetDinoList()->GetDinoPop() > 0)
		parkSecurity = 0.5f * parkSecurity;
	if (parkSecurity > maxSecurity)
		parkSecurity = maxSecurity;
	else if (!(parkSecurity >= 0.0f))
		parkSecurity = 0.0f;
	const float rate = AConstants::GetFloatConstant(AConstantTypes::ParkSecChangeRate);
	m_fAverageSec = parkSecurity * rate + (1.0f - rate) * m_fAverageSec;

	for (int i = 0; i < NUM_VISITOR_TYPES; ++i)
	{
		if (m_aiTypePopulation[i] == 0)
			continue;
		const float scale = 1.0f / static_cast<float>(m_aiTypePopulation[i]);
		m_afTypeSatisfaction[i] = m_afTypeSatisfaction[i] * scale;
		m_afTypeSecurity[i] = m_afTypeSecurity[i] * scale;
		m_afTypeDinoExperience[i] = m_afTypeDinoExperience[i] * scale;
	}

	AParkStatistics& statistics = *AParkManager::GetParkStats();
	statistics.SetStatistic(AParkStatistics::STATISTIC_VISITOR_AVERAGE_SAT, satisfaction);
	statistics.SetStatistic(AParkStatistics::STATISTIC_VISITOR_AVERAGE_SEC, security);
	statistics.SetStatistic(AParkStatistics::STATISTIC_VISITOR_AVERAGE_D_EXP, dinoExperience);
}

void AParkInfo::VisitorEnteredPark(AVisitorInterface& visitor)
{
	const int type = visitor.GetVisitorTypeInfo().GetExperienceType();
	++m_iVisitorPopulation;
	++m_aiTypePopulation[type];
	++m_piThoughtCounts[0];
	++m_apiTypeThoughtCounts[type][0];
	AParkStatistics& statistics = *AParkManager::GetParkStats();
	statistics.SetStatistic(AParkStatistics::STATISTIC_VISITOR_POPULATION,
	                        static_cast<float>(static_cast<unsigned int>(m_iVisitorPopulation)));
	statistics.AccumulateStatistic(AParkStatistics::STATISTIC_VISITOR_ARRIVALS, 1.0f);
}

void AParkInfo::VisitorLeavingPark(AVisitorInterface& visitor, int thought)
{
	constexpr float LOW_DRIVE = 0.1f; // below it, visitors complain
	const int type = visitor.GetVisitorTypeInfo().GetExperienceType();
	const bool isDead = visitor.IsUnitDead();
	const bool isRescued = visitor.HasBeenRescued();
	const float shortTime = visitor.GetShortTimeInParkModifier();
	float satisfaction = visitor.GetVisitorDrive(AVisitorInterface::DRIVE_SATISFACTION);
	const float dinoExperience = visitor.GetVisitorDrive(AVisitorInterface::DRIVE_DINO_EXPERIENCE);
	const float bestDino = static_cast<float>(visitor.GetDinoExperienceQualities()->GetBestDinoSeenWorth()) / 5.0f;

	bool hasMessage = true;
	if (isDead)
		satisfaction = 0.0f;
	else if (isRescued)
	{
	}
	else if (visitor.GetVisitorDrive(AVisitorInterface::DRIVE_SECURITY) < LOW_DRIVE)
		CauseMessage(MESSAGE_SECURITY);
	else if (satisfaction < LOW_DRIVE)
		CauseMessage(MESSAGE_SATISFACTION);
	else if (dinoExperience < LOW_DRIVE)
		CauseMessage(MESSAGE_DINO_EXPERIENCE);
	else
		hasMessage = false;
	if (shortTime < 1.0f - TMath::FLOATEPSILON)
	{
		if (!hasMessage)
			CauseMessage(MESSAGE_LEFT_SOON);
		satisfaction = shortTime * satisfaction;
	}

	--m_iVisitorPopulation;
	--m_aiTypePopulation[type];
	VisitorChangedThought(thought, -1, visitor);
	AParkStatistics& statistics = *AParkManager::GetParkStats();
	statistics.SetStatistic(AParkStatistics::STATISTIC_VISITOR_POPULATION,
	                        static_cast<float>(static_cast<unsigned int>(m_iVisitorPopulation)));
	if (isRescued)
		statistics.AccumulateStatistic(AParkStatistics::STATISTIC_VISITOR_RESCUES, 1.0f);

	float esat = m_fEsat;
	if (isDead)
	{
		int cost = 0;
		if (!m_bCheatNoFatalityCost && AParkManager::GetParkManager()->GetParkState() != AParkManager::PARK_EMERGENCY)
		{
			esat = esat + AConstants::GetFloatConstant(AConstantTypes::VisEsatModifyVisitorFatality);
			cost = AConstants::GetIntConstant(AConstantTypes::VisitorFatalityPayout);
		}
		AParkManager::GetPlayerInfo()->HaveCost(cost, APlayerInfo::MONEY_FATALITIES);
		statistics.AccumulateStatistic(AParkStatistics::STATISTIC_VISITOR_FATALITIES_COUNT, 1.0f);
		const float security = m_fAverageSec - AConstants::GetFloatConstant(AConstantTypes::ParkSecVisFatalityDrop);
		m_fAverageSec = security >= 0.0f ? security : 0.0f;
		HumanFatalityEvent event(jpog::GetUnitProxy(visitor), cost, HumanFatalityEvent::HUMAN_VISITOR);
		m_oFatalityEmitter.Throw(&event);
	}
	else
	{
		// Visitors that paid less are a bit happier.
		const float fee = static_cast<float>(visitor.GetVisitorEntryFee());
		const float halfFee = AConstants::GetFloatConstant(AConstantTypes::ParkSBonusEhalf);
		const float maxBonus = AConstants::GetFloatConstant(AConstantTypes::ParkSBonusMax);
		const float bonus = (halfFee * maxBonus) / (halfFee + fee);
		const float terrainWeight = AConstants::GetFloatConstant(AConstantTypes::ParkTScoreWeight);
		float score = (bonus + ((1.0f - bonus) * dinoExperience + satisfaction)) * ((1.0f - terrainWeight) * 0.5f) +
		              terrainWeight * m_fTerrainScore;

		// The best dinosaur they saw pulls the score closer to its worth.
		if (bestDino < score)
			score = bestDino +
			        (score - bestDino) * AConstants::GetFloatConstant(AConstantTypes::ScaleBackDSATOverBestWorth);
		else if (score < bestDino)
			score =
			    score + (bestDino - score) * AConstants::GetFloatConstant(AConstantTypes::ScaleUpDSATUnderBestWorth);
		const float timeBoost = AConstants::GetFloatConstant(AConstantTypes::DSATBonusBoostWithTime) *
		                        AParkManager::GetParkTime()->GetTotalParkTime();
		score = score + std::min(timeBoost, AConstants::GetFloatConstant(AConstantTypes::MaxDSATBonusBoost));
		const int stars = AParkManager::GetDNAManager()->GetDinoList()->GetTotalDinoStarRatingInPark();
		const float compensation = AParkManager::GetFossilHuntManager()->GetBonusCompensationFactor();
		const float dinoBoost =
		    compensation *
		    (static_cast<float>(stars) * AConstants::GetFloatConstant(AConstantTypes::DSATDinoBoostWithStarTotal));
		score = std::min(dinoBoost, AConstants::GetFloatConstant(AConstantTypes::MaxDSATDinoBoost)) + score;
		if (visitor.IsInPanicState() && score > esat)
			score = esat;

		const float throughput = std::max(CalculateThroughput(visitor.GetVisitorEntryFee()), 10.0f);
		const float change = AConstants::GetFloatConstant(AConstantTypes::ParkEsatDelta) / throughput;
		esat = score * change + (1.0f - change) * esat;
	}
	TMath::Clip(esat, 0.0f, 1.0f);
	ChangeESAT(esat, true);
}

void AParkInfo::VisitorChangedThought(int oldThought, int newThought, AVisitorInterface& visitor)
{
	int* typeCounts = m_apiTypeThoughtCounts[visitor.GetVisitorTypeInfo().GetExperienceType()];
	if (typeCounts[oldThought] > 0)
		--typeCounts[oldThought];
	if (m_piThoughtCounts[oldThought] > 0)
		--m_piThoughtCounts[oldThought];
	if (newThought >= 0)
	{
		++m_piThoughtCounts[newThought];
		++typeCounts[newThought];
	}
}

int AParkInfo::GetVisitorPopulation()
{
	return m_iVisitorPopulation;
}

int AParkInfo::GetCurrentMaxPopulation()
{
	return AConstants::GetIntConstant(AConstantTypes::ParkMaxPopulationCap);
}

void AParkInfo::CauseMessage(MsgTypes type)
{
	AParkEventSystem& events = *AParkManager::GetParkEventSystem();
	if (type == MESSAGE_FATALITY && !m_bFatalityEvent)
	{
		m_bFatalityEvent = true;
		events.AddEvent(sm_cpszEvent[MESSAGE_FATALITY], true, 3, 60.0f);
	}
	else
		events.AddEvent(sm_cpszEvent[type], false, 0, 0.0f);
}

Toshi::TEmitter<AParkInfo, AParkInfo::HumanFatalityEvent>& AParkInfo::GetFatalityEmitter()
{
	return m_oFatalityEmitter;
}

void AParkInfo::ToggleCheatNoFatalityCost()
{
	m_bCheatNoFatalityCost = !m_bCheatNoFatalityCost;
}

bool AParkInfo::CanHaveVisitorFatalityMailTime(float time)
{
	return m_fLastFatalityMailTime + sm_fFatalityMailPeriod <= time;
}

void AParkInfo::SetVisitorFatalityMailTime(float time)
{
	m_fLastFatalityMailTime = time;
}

AVisitorTypeInfo::VisitorExperienceType AParkInfo::GetRandomVisitorExperienceType()
{
	float total = 0.0f;
	for (const float weight : m_afVDistWeights)
		total = total + weight;
	const float chosen = jpog::GetGameRandom().GetFloat() * total;
	float sum = 0.0f;
	for (int i = 0; i < NUM_VISITOR_TYPES; ++i)
	{
		sum = sum + m_afVDistWeights[i];
		if (sum >= chosen)
			return static_cast<AVisitorTypeInfo::VisitorExperienceType>(i);
	}
	return AVisitorTypeInfo::EXPERIENCE_VIOLENT;
}

AParkInfo::CleanerVisitorLevel AParkInfo::GetCleanerVisitorLevel()
{
	const int cleaners = AParkManager::GetParkManager()->GetCleanerControllerList()->GetTotalNumStaff();
	ARoadNetwork& roads = *AParkManager::GetRoadNetwork();
	const float bins =
	    static_cast<float>(roads.GetRoadAddonType(roads.GetBinRoadAddonIndex())->GetUnitFactoryType()->GetNumUnits());
	const float binWeight = bins * AConstants::GetFloatConstant(AConstantTypes::BinCleanerWeight);
	const float ratio = AConstants::GetFloatConstant(AConstantTypes::RoadDirtVisitorToCleanerRatio);
	// How many cleaners are missing.
	const float missing = (static_cast<float>(m_iVisitorPopulation) / ratio - static_cast<float>(cleaners)) - binWeight;
	if (missing < -1.0f)
		return CLEANERS_MANY_TOO_MANY;
	if (missing < 0.0f)
		return CLEANERS_TOO_MANY;
	if (missing < 1.0f)
		return CLEANERS_ENOUGH;
	return missing < 2.0f ? CLEANERS_TOO_FEW : CLEANERS_MUCH_TOO_FEW;
}

bool AParkInfo::IsGatePriceTooExpensive(int change)
{
	const int fee = static_cast<int>(AParkManager::GetPlayerInfo()->GetEntryFee());
	const int minFee = fee - change;
	if (minFee <= 0)
		return false;
	// Whether the income never goes down on the way there.
	float lastIncome = -1.0f;
	for (int newFee = fee; newFee >= minFee; newFee -= 10)
	{
		const float income = CalculateThroughput(newFee) * static_cast<float>(newFee);
		if (lastIncome > income)
			return false;
		lastIncome = income;
	}
	return true;
}

bool AParkInfo::IsGatePriceTooCheap(int change)
{
	const APlayerInfo& player = *AParkManager::GetPlayerInfo();
	const int fee = static_cast<int>(player.GetEntryFee());
	const int maxFee = fee + change;
	if (static_cast<int>(player.GetMaxEntryFee()) <= maxFee)
		return false;
	float lastIncome = -1.0f;
	for (int newFee = fee; newFee <= maxFee; newFee += 10)
	{
		const float income = CalculateThroughput(newFee) * static_cast<float>(newFee);
		if (lastIncome > income)
			return false;
		lastIncome = income;
	}
	return true;
}

void AParkInfo::AddParkEntrance(AParkEntranceComponent* entrance)
{
	m_oParkEntrances.InsertTail(entrance);
}

void AParkInfo::RemoveParkEntrance(AParkEntranceComponent* entrance)
{
	for (AParkEntranceComponent* other = m_oParkEntrances.Begin(); other != m_oParkEntrances.End();
	     other = other->Next())
	{
		if (other == entrance)
		{
			m_oParkEntrances.Remove(entrance);
			return;
		}
	}
}

int AParkInfo::GetNumParkEntrances()
{
	return m_oParkEntrances.Count();
}

bool AParkInfo::DoesParkEntranceExist()
{
	return GetNumParkEntrances() > 0;
}

bool AParkInfo::IsAnyArrivalOccurring() const
{
	for (const AParkEntranceComponent* entrance = m_oParkEntrances.Begin(); entrance != m_oParkEntrances.End();
	     entrance = entrance->Next())
		if (entrance->IsArrivalInProgress())
			return true;
	return false;
}

AParkEntranceComponent* AParkInfo::ChooseFreeParkEntrance()
{
	int count = 0;
	for (AParkEntranceComponent* entrance = m_oParkEntrances.Begin(); entrance != m_oParkEntrances.End();
	     entrance = entrance->Next())
		if (entrance->FreeForArrival())
			++count;
	if (count == 0)
		return nullptr;
	int chosen = jpog::GetGameRandom().GetInt(0, count);
	for (AParkEntranceComponent* entrance = m_oParkEntrances.Begin(); entrance != m_oParkEntrances.End();
	     entrance = entrance->Next())
		if (entrance->FreeForArrival() && chosen-- == 0)
			return entrance;
	return nullptr;
}

float AParkInfo::GetNextArrivalTime() const
{
	return m_fNextArrivalTime;
}

void AParkInfo::SetNextArrivalTime(float time)
{
	m_fNextArrivalTime = time;
}

void AParkInfo::NewVisitorArrival(float time)
{
	m_bHaveHadArrival = true;
	m_fNextArrivalTime = m_fHeliPeriod + time;
	const int space = AConstants::GetIntConstant(AConstantTypes::ParkMaxPopulationCap) - m_iVisitorPopulation;
	const int visitors = std::min(RoundRandomly(m_fHeliLoading), space);
	if (visitors <= 0 || m_oParkEntrances.IsEmpty())
		return;
	if (AParkEntranceComponent* entrance = ChooseFreeParkEntrance())
		entrance->InitiateArrival(visitors, AParkManager::GetPlayerInfo()->GetEntryFee());
}

void AParkInfo::AddJPIBuilding(AUnitBuilding* building)
{
	m_pJPIBuilding = jpog::GetUnitProxy(*building);
	jpog::GetFeatureInfo().SetFeatureAvailable(TSystem::GetCStringPool()->Get("ParkManager_JPInstitute"), true);
}

void AParkInfo::RemoveJPIBuilding()
{
	m_pJPIBuilding.Release();
	jpog::GetFeatureInfo().SetFeatureAvailable(TSystem::GetCStringPool()->Get("ParkManager_JPInstitute"), false);
}

AUnitBuilding* AParkInfo::GetJPIBuilding()
{
	return m_pJPIBuilding ? static_cast<AUnitBuilding*>(m_pJPIBuilding->GetUnit()) : nullptr;
}

bool AParkInfo::DoesJPIBuildingExist()
{
	return GetJPIBuilding() != nullptr;
}

bool AParkInfo::CanBuildType(const Toshi::TCString& type, Toshi::TLString& reason)
{
	if (type.Compare("jpi", -1) == 0)
	{
		if (!GetJPIBuilding())
			return true;
		reason = TSystem::GetLocale()->Get(0x203B);
		return false;
	}
	if (type.Compare("welccntr", -1) == 0 && m_oParkEntrances.Count() >= MAX_BUILDING_ENTRANCES_ALLOWED)
	{
		reason = TSystem::GetLocale()->Get(0x203C);
		return false;
	}
	return true;
}

float AParkInfo::CalculateParkVDistStaticAnalysisOffset(int)
{
	return 0.0f;
}

void AParkInfo::UpdateVDistFinalWeights()
{
	static const AConstantTypes::eFloatConstants s_aeBase[NUM_VISITOR_TYPES] = {
	    AConstantTypes::ParkVDistBaseViolent, AConstantTypes::ParkVDistBaseNonViolent,
	    AConstantTypes::ParkVDistBaseEnvironmental, AConstantTypes::ParkVDistBaseNeutral};
	m_fNextVDistUpdateTime = AParkManager::GetParkTime()->GetTotalParkTime() +
	                         AConstants::GetFloatConstant(AConstantTypes::ParkVDistUpdatePeriod);
	for (int i = 0; i < NUM_VISITOR_TYPES; ++i)
	{
		const float noise =
		    jpog::GetGameRandom().GetFloat2() * AConstants::GetFloatConstant(AConstantTypes::ParkVDistNoiseLevel);
		const float weight = (noise + AConstants::GetFloatConstant(s_aeBase[i])) + m_afVDistOffsetAdv[i];
		m_afVDistWeightsFinal[i] = CalculateParkVDistStaticAnalysisOffset(i) + weight;
	}
}

void AParkInfo::UpdateMonthStats()
{
	const AParkTime& time = *AParkManager::GetParkTime();
	if (m_iParkOpenedMonth == -1 || m_bBirthdayEvent ||
	    static_cast<int>(time.GetCalanderMonth()) + 1 < m_iParkOpenedMonth ||
	    static_cast<int>(time.GetCalanderYear()) != m_iParkOpenedYear)
		return;
	m_bBirthdayEvent = true;
	jpog::QueueMovie(jpog::GAME_MOVIE_BIRTHDAY, 5.0f);
}

void AParkInfo::SetParkOpened(const int& month, const int& year)
{
	m_iParkOpenedMonth = month;
	m_iParkOpenedYear = year;
}

void AParkInfo::SendInitialMail()
{
	AMissionController& missions = *AMissionController::GetInstance();
	if (!missions.IsWorldBuilderGame())
		return;
	if (missions.IsMissionSiteB(-1))
	{
		jpog::ShowHintMessage(ALocale::FormatTags(0x381E));
		return;
	}
	const ADinoList& dinos = *AParkManager::GetDNAManager()->GetDinoList();
	AParkEventSystem& events = *AParkManager::GetParkEventSystem();
	const ADinoInfo* available = nullptr;
	for (int i = 0; i < dinos.GetNumDinoTypes(); ++i)
		if (!dinos.GetDinoInfo(i)->IsSpecial() && dinos.GetDinoInfo(i)->GetDNALevel() >= 50)
			available = dinos.GetDinoInfo(i);
	if (available)
		events.AddEvent(EVENT_CREATE_DINOSAUR, PPropertyValue(available->GetScreenName()), false, 0, 0.0f);
	events.AddEvent(EVENT_FOSSIL_HUNT_READY, false, 0, 0.0f);
	events.AddEvent(EVENT_RESEARCH_READY, false, 0, 0.0f);
}

void AParkInfo::SendHintMail()
{
	AMissionController& missions = *AMissionController::GetInstance();
	if (!missions.IsWorldBuilderGame() || missions.IsMissionSiteB(-1))
		return;
	AParkEventSystem& events = *AParkManager::GetParkEventSystem();
	Toshi::TNodeList<AUnit>& units = AUnitManager::GetUnitManager()->GetUnitList();
	ADinoList& dinos = *AParkManager::GetDNAManager()->GetDinoList();
	AFossilHuntManager& fossilHunt = *AParkManager::GetFossilHuntManager();
	AResearchManager& research = *AParkManager::GetResearchManager();
	const auto add = [&events](Event event) { events.AddEvent(event, false, 0, 0.0f); };

	const bool hasFossils = !fossilHunt.AreAllUnlockedSitesExhausted() && dinos.GetNumIncompleteDinoTypes() > 0;
	if (fossilHunt.GetAllocatedTeams() < fossilHunt.GetMaxTeams() && hasFossils)
		add(EVENT_FOSSIL_TEAM_IDLE);
	if (!research.GetCurrentResearch() && research.GetAvailableItems().Count() > 0)
		add(EVENT_RESEARCH_IDLE);

	const bool isClosed = AParkManager::GetParkManager()->GetParkState() == AParkManager::PARK_CLOSED;
	const int dinoCount = dinos.GetDinoPop();
	if (isClosed && dinoCount > 0)
		add(EVENT_OPEN_PARK);
	else if (isClosed && dinoCount == 0)
	{
		static const Toshi::TPCString s_sHatchery = TSystem::GetCStringPool()->Get("hatchery");
		bool hasHatchery = false;
		for (AUnit* unit = units.Begin(); unit != units.End() && !hasHatchery; unit = unit->Next())
			hasHatchery = !unit->IsDying() && unit->IsBuilding() && unit->GetTypeInfo()->GetTypeName() == s_sHatchery;
		if (!hasHatchery)
			add(EVENT_BUILD_HATCHERY);
	}
	else if (dinoCount > 0 && AParkManager::GetParkManager()->GetRangerControllerList()->GetNumControllers() == 0)
		add(EVENT_NO_RANGERS);

	if (!isClosed && AParkManager::GetParkTime()->GetTotalParkTime() > 30.0f && hasFossils &&
	    fossilHunt.IsAtStartTeamSize())
		add(EVENT_MORE_FOSSIL_TEAMS);
	for (AUnit* unit = units.Begin(); unit != units.End(); unit = unit->Next())
		if (!unit->IsDying() && unit->IsBuilding() && !GetBuilding(*unit).IsPerfectHealth())
			GetBuilding(*unit).SendDamageReminderEvent();
}

void AParkInfo::HaveHadTornado()
{
	m_pPerformanceData->HaveHadTornado(0);
}

void AParkInfo::HaveHadTornadoFatality()
{
	m_pPerformanceData->HaveHadTornado(1);
}

void AParkInfo::HaveHadHerbivoreSlaughter()
{
	m_pPerformanceData->HaveHadHerbSlaughter();
}

AHeadOfficePerformanceData* AParkInfo::GetHeadOfficePerformanceData()
{
	return m_pPerformanceData;
}

void AParkInfo::ClearPerformanceData()
{
	m_pPerformanceData->Clear();
}

bool AParkInfo::IsVisitorThoughtValidFromIndex(int thought)
{
	return AVisitorInterface::GetCommentDataForIndex(thought).m_iText != NO_COMMENT;
}

void AParkInfo::UpdateTopVisitorThoughts()
{
	float topScores[NUM_TOP_THOUGHTS] = {};
	float typeScores[NUM_VISITOR_TYPES] = {};
	std::fill_n(m_aiTopThoughts, NUM_TOP_THOUGHTS, 0);
	std::fill_n(m_aiTypeTopThought, NUM_VISITOR_TYPES, 0);
	for (int thought = 0; thought < NUM_THOUGHTS; ++thought)
	{
		if (!IsVisitorThoughtValidFromIndex(thought))
			continue;
		const float weight = AVisitorInterface::GetGuestbookWeightForIndex(thought);
		const float score = static_cast<float>(m_piThoughtCounts[thought]) * weight;
		for (int rank = 0; rank < NUM_TOP_THOUGHTS; ++rank)
		{
			if (score <= topScores[rank])
				continue;
			for (int i = NUM_TOP_THOUGHTS - 1; i > rank; --i)
			{
				topScores[i] = topScores[i - 1];
				m_aiTopThoughts[i] = m_aiTopThoughts[i - 1];
			}
			topScores[rank] = score;
			m_aiTopThoughts[rank] = thought;
			break;
		}
		for (int type = 0; type < NUM_VISITOR_TYPES; ++type)
		{
			const float typeScore = static_cast<float>(m_apiTypeThoughtCounts[type][thought]) * weight;
			if (typeScore > typeScores[type])
			{
				typeScores[type] = typeScore;
				m_aiTypeTopThought[type] = thought;
			}
		}
	}
}

void AParkInfo::GetVisitorThoughtFromIndex(int thought, int, PPropertyValue& value)
{
	value = TSystem::GetLocale()->Get(AVisitorInterface::GetCommentDataForIndex(thought).m_iText);
}

void AParkInfo::GetTopVisitorThought(int* const indices, int, PPropertyValue& value)
{
	const int rank = indices[0];
	if (m_iVisitorPopulation <= rank)
		value = TSystem::GetLocale()->GetTemporary(Toshi::TWString());
	else
		GetVisitorThoughtFromIndex(m_aiTopThoughts[rank], rank, value);
}

AAccessorTable* AParkInfo::GetAccessorTable()
{
	return &m_oAccessorTable;
}

void AParkInfo::GetParkEntryFee(PPropertyValue& value)
{
	value = static_cast<int>(AParkManager::GetPlayerInfo()->GetEntryFee());
}

void AParkInfo::CanModifyParkEntryFee(bool& canDecrease, bool& canIncrease)
{
	const int fee = static_cast<int>(AParkManager::GetPlayerInfo()->GetEntryFee());
	canDecrease = fee > 0;
	canIncrease = fee < AConstants::GetIntConstant(AConstantTypes::ParkMaxEntryFee);
}

void AParkInfo::ModifyParkEntryFee(const PPropertyValue& value)
{
	APlayerInfo& player = *AParkManager::GetPlayerInfo();
	const int fee = static_cast<int>(player.GetEntryFee());
	int change;
	if (value.GetInteger() < 0)
		change = fee <= 400 ? -10 : fee <= 1000 ? -20 : -50;
	else
		change = fee < 400 ? 10 : fee < 1000 ? 20 : 50;
	player.ModifyEntryFee(change);
}

void AParkInfo::GetParkStatus(PPropertyValue& value)
{
	value = static_cast<int>(AParkManager::GetParkManager()->GetParkState());
}

void AParkInfo::CanModifyParkStatus(bool& canDecrease, bool& canIncrease)
{
	const AParkManager::ParkState state = AParkManager::GetParkManager()->GetParkState();
	canDecrease = state == AParkManager::PARK_OPEN || state == AParkManager::PARK_EMERGENCY;
	canIncrease = !canDecrease;
}

void AParkInfo::ModifyParkStatus(const PPropertyValue&)
{
	AParkManager& park = *AParkManager::GetParkManager();
	if (park.GetParkState() == AParkManager::PARK_CLOSED &&
	    AParkManager::GetDNAManager()->GetDinoList()->GetDinoPop() == 0)
	{
		Toshi::TLocale* locale = TSystem::GetLocale();
		const auto command = [](int value) { return static_cast<AGUICommands::eSimJPCommandEnum>(value); };
		AMessagePopupState* popup = new AMessagePopupState(locale->Get(0x1009), locale->Get(0x2039), true, command(3),
		                                                   command(0), command(0), command(0), false, 60.0f);
		jpog::GetRootStateController().GetCurrentGameState().TransferControl(popup);
		return;
	}
	ASoundManager::GetInstance()->PlayVoice(static_cast<ASoundManager::VOICE>(7),
	                                        static_cast<ASoundManager::VOICETYPE>(6));
	park.ToggleParkOpenClosed();
}

void AParkInfo::GetParkPopulation(PPropertyValue& value)
{
	value = m_iVisitorPopulation;
}

void AParkInfo::GetParkCapacity(PPropertyValue& value)
{
	value = GetCurrentMaxPopulation();
}

void AParkInfo::GetParkDensity(PPropertyValue& value)
{
	value = m_fDensityScore;
}

void AParkInfo::GetBreakoutsTotal(PPropertyValue& value)
{
	SetTotal(value, AParkStatistics::STATISTIC_DINO_BREAKOUTS);
}

void AParkInfo::GetBreakoutsRecent(PPropertyValue& value)
{
	SetRecent(value, AParkStatistics::STATISTIC_DINO_BREAKOUTS);
}

void AParkInfo::GetVisFatalityTotal(PPropertyValue& value)
{
	SetTotal(value, AParkStatistics::STATISTIC_VISITOR_FATALITIES_COUNT);
}

void AParkInfo::GetVisFatalityRecent(PPropertyValue& value)
{
	SetRecent(value, AParkStatistics::STATISTIC_VISITOR_FATALITIES_COUNT);
}

void AParkInfo::GetStaffFatalityTotal(PPropertyValue& value)
{
	SetTotal(value, AParkStatistics::STATISTIC_STAFF_FATALITIES_COUNT);
}

void AParkInfo::GetStaffFatalityRecent(PPropertyValue& value)
{
	SetRecent(value, AParkStatistics::STATISTIC_STAFF_FATALITIES_COUNT);
}

void AParkInfo::GetParkSecurityRating(PPropertyValue& value)
{
	value = m_fAverageSec;
}

int AParkInfo::GetNumWaitingTasksCleaner()
{
	return AParkManager::GetParkManager()->GetCleanerControllerList()->NumUnclaimedTargets();
}

int AParkInfo::GetNumWaitingTasksRanger()
{
	return AParkManager::GetParkManager()->GetRangerControllerList()->NumUnclaimedTargets();
}

int AParkInfo::GetVisitorNeutralPopulation()
{
	return m_aiTypePopulation[AVisitorTypeInfo::EXPERIENCE_NEUTRAL];
}

void AParkInfo::GetVisitorNeutralThoughtDesc(PPropertyValue& value)
{
	SetThought(value, m_aiTypeTopThought[AVisitorTypeInfo::EXPERIENCE_NEUTRAL],
	           m_aiTypePopulation[AVisitorTypeInfo::EXPERIENCE_NEUTRAL]);
}

float AParkInfo::GetVisitorNeutralSat()
{
	return m_afTypeSatisfaction[AVisitorTypeInfo::EXPERIENCE_NEUTRAL];
}

float AParkInfo::GetVisitorNeutralSec()
{
	return m_afTypeSecurity[AVisitorTypeInfo::EXPERIENCE_NEUTRAL];
}

float AParkInfo::GetVisitorNeutralDExp()
{
	return m_afTypeDinoExperience[AVisitorTypeInfo::EXPERIENCE_NEUTRAL];
}

int AParkInfo::GetVisitorViolentPopulation()
{
	return m_aiTypePopulation[AVisitorTypeInfo::EXPERIENCE_VIOLENT];
}

void AParkInfo::GetVisitorViolentThoughtDesc(PPropertyValue& value)
{
	SetThought(value, m_aiTypeTopThought[AVisitorTypeInfo::EXPERIENCE_VIOLENT],
	           m_aiTypePopulation[AVisitorTypeInfo::EXPERIENCE_VIOLENT]);
}

float AParkInfo::GetVisitorViolentSat()
{
	return m_afTypeSatisfaction[AVisitorTypeInfo::EXPERIENCE_VIOLENT];
}

float AParkInfo::GetVisitorViolentSec()
{
	return m_afTypeSecurity[AVisitorTypeInfo::EXPERIENCE_VIOLENT];
}

float AParkInfo::GetVisitorViolentDExp()
{
	return m_afTypeDinoExperience[AVisitorTypeInfo::EXPERIENCE_VIOLENT];
}

int AParkInfo::GetVisitorNonViolentPopulation()
{
	return m_aiTypePopulation[AVisitorTypeInfo::EXPERIENCE_NONVIOLENT];
}

void AParkInfo::GetVisitorNonViolentThoughtDesc(PPropertyValue& value)
{
	SetThought(value, m_aiTypeTopThought[AVisitorTypeInfo::EXPERIENCE_NONVIOLENT],
	           m_aiTypePopulation[AVisitorTypeInfo::EXPERIENCE_NONVIOLENT]);
}

float AParkInfo::GetVisitorNonViolentSat()
{
	return m_afTypeSatisfaction[AVisitorTypeInfo::EXPERIENCE_NONVIOLENT];
}

float AParkInfo::GetVisitorNonViolentSec()
{
	return m_afTypeSecurity[AVisitorTypeInfo::EXPERIENCE_NONVIOLENT];
}

float AParkInfo::GetVisitorNonViolentDExp()
{
	return m_afTypeDinoExperience[AVisitorTypeInfo::EXPERIENCE_NONVIOLENT];
}

int AParkInfo::GetVisitorEnvironmentalPopulation()
{
	return m_aiTypePopulation[AVisitorTypeInfo::EXPERIENCE_ENVIRONMENTAL];
}

void AParkInfo::GetVisitorEnvironmentalThoughtDesc(PPropertyValue& value)
{
	SetThought(value, m_aiTypeTopThought[AVisitorTypeInfo::EXPERIENCE_ENVIRONMENTAL],
	           m_aiTypePopulation[AVisitorTypeInfo::EXPERIENCE_ENVIRONMENTAL]);
}

float AParkInfo::GetVisitorEnvironmentalSat()
{
	return m_afTypeSatisfaction[AVisitorTypeInfo::EXPERIENCE_ENVIRONMENTAL];
}

float AParkInfo::GetVisitorEnvironmentalSec()
{
	return m_afTypeSecurity[AVisitorTypeInfo::EXPERIENCE_ENVIRONMENTAL];
}

float AParkInfo::GetVisitorEnvironmentalDExp()
{
	return m_afTypeDinoExperience[AVisitorTypeInfo::EXPERIENCE_ENVIRONMENTAL];
}

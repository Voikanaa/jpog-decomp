#include "game/AHeadOfficePerformanceData.h"

#include "game/AActualStaffControllerList.h"
#include "game/AConstants.h"
#include "game/ADNAManager.h"
#include "game/AFossilHuntManager.h"
#include "game/AParkInfo.h"
#include "game/AParkManager.h"
#include "game/AParkStatistics.h"
#include "game/APlayerInfo.h"
#include "game/AResearchItem.h"
#include "game/AResearchManager.h"
#include "game/ASaveData.h"
#include "game/AUnitDinosaur.h"
#include "game/ParkState.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TObject;

JPOG_DEFINE_CLASS_WITH_VERSION(AHeadOfficePerformanceData, TObject, 0x30000)

namespace
{

// The texts; our names. Of those with VARIANTS, one of four in a row is chosen.
enum Message : int
{
	MESSAGE_WELCOME = 0x2063,
	MESSAGE_NOTHING_VARIANTS = 0x2064,
	MESSAGE_NOTHING_BUILT = 0x2068,
	MESSAGE_NO_NEW_DINOSAURS = 0x2069,
	MESSAGE_NO_RESEARCH = 0x206A,
	MESSAGE_LOSS_VARIANTS = 0x206B,
	MESSAGE_PROFIT_VARIANTS = 0x206F,
	MESSAGE_BETTER_RATING_VARIANTS = 0x2073,
	MESSAGE_FATALITIES_VARIANTS = 0x2077,
	MESSAGE_LOW_SECURITY = 0x207B,
	MESSAGE_WORSE_RATING = 0x207C,
	MESSAGE_ENTRY_FEE_TOO_HIGH = 0x207D,
	MESSAGE_FEWER_DINOSAURS = 0x207E,
	MESSAGE_MORE_DINOSAURS = 0x207F,
	MESSAGE_STILL_NO_MONEY = 0x2083,
	MESSAGE_BANKRUPT = 0x2084,
	MESSAGE_PARK_CLOSED = 0x2085,
	MESSAGE_MORE_CLEANERS = 0x2086,
	MESSAGE_TOO_DENSE = 0x2087,
	MESSAGE_DEADLY_TORNADO = 0x2088,
	MESSAGE_TORNADO = 0x2089,
	MESSAGE_SICK_DINOSAURS = 0x208A,
	MESSAGE_HERBIVORE_SLAUGHTER = 0x208D,
	MESSAGE_ONE_SPECIES = 0x208E,
	MESSAGE_ONE_DIG_TEAM = 0x208F,
	MESSAGE_NO_STARS = 0x2090,
	MESSAGE_LITTLE_RESEARCH = 0x2092,
	MESSAGE_LITTLE_DNA = 0x2093,
	MESSAGE_SECOND_SPECIES = 0x2094,
	MESSAGE_ALL_DNA = 0x2095,
	MESSAGE_NO_RANGERS = 0x2096,
	MESSAGE_NO_MONEY = 0x2097,
	MESSAGE_MONEY_AGAIN = 0x2098,
	MESSAGE_FIVE_STARS = 0x2099
};

float GetQuarter(AParkStatistics::StatisticType type, int quartersAgo)
{
	return AParkManager::GetParkStats()->GetStatistic(type).GetQuarter(quartersAgo);
}

int GetWholeQuarter(AParkStatistics::StatisticType type, int quartersAgo)
{
	return TMath::RoundToInt(GetQuarter(type, quartersAgo));
}

} // namespace

AHeadOfficePerformanceData::AHeadOfficePerformanceData()
{
	Clear();
}

AHeadOfficePerformanceData::~AHeadOfficePerformanceData() = default;

void AHeadOfficePerformanceData::Clear()
{
	m_iCurrentMessage = MESSAGE_WELCOME;
	m_eFaceType = FACE_HAMMOND;
	m_bMoneyWarning = false;
	m_bMoneyGameOver = false;
	m_bHadAllDNA = false;
	m_bHadSecondDino = false;
	m_bHadLowScore = false;
	m_bHadOneDino = false;
	m_bHadDigTeam = false;
	m_bHadLowResearch = false;
	m_bHadLowDNA = false;
	m_bHadZeroStar = false;
	m_bHadFewBuildings = false;
	m_bHadNoNewDinosaurs = false;
	m_bHadMoneyWarning = false;
	m_bTornadoOccurred = false;
	m_iTornadoFatalities = 0;
	m_bHerbSlaughterOccurred = false;
}

void AHeadOfficePerformanceData::RecalculateMessage()
{
	const AParkStatistics& statistics = *AParkManager::GetParkStats();
	const AFossilHuntManager& fossilHunt = *AParkManager::GetFossilHuntManager();
	ADinoList& dinos = *AParkManager::GetDNAManager()->GetDinoList();
	AResearchManager& research = *AParkManager::GetResearchManager();
	const APlayerInfo& player = *AParkManager::GetPlayerInfo();
	AParkInfo& info = *AParkManager::GetParkInfo();
	Toshi::TRandom& random = jpog::GetGameRandom();

	const auto say = [this](int message, FaceType face)
	{
		m_iCurrentMessage = message;
		m_eFaceType = face;
	};

	// What was true in the last quarter, compared to the one before.
	const int money = player.GetPlayerMoney();
	const int quarter = const_cast<AParkStatistics&>(statistics).GetCurrentQuartersCount();
	const int income = GetWholeQuarter(AParkStatistics::STATISTIC_TOTAL_INCOME, 1);
	const int dinosaurs = GetWholeQuarter(AParkStatistics::STATISTIC_DINO_POPULATION, 1);
	const int oldDinosaurs = GetWholeQuarter(AParkStatistics::STATISTIC_DINO_POPULATION, 2);
	const int rating =
	    AParkInfo::ConvertTo10Rating(statistics.GetStatistic(AParkStatistics::STATISTIC_PARK_RATING).GetTotal());
	const int oldRating = AParkInfo::ConvertTo10Rating(GetQuarter(AParkStatistics::STATISTIC_PARK_RATING, 1));
	const int incompleteDinos = dinos.GetNumIncompleteDinoTypes();

	m_iCurrentMessage = 0;
	m_bMoneyWarning = false;
	m_bMoneyGameOver = false;
	if (money < 0)
	{
		if (m_bHadMoneyWarning)
		{
			m_bMoneyGameOver = true;
			say(MESSAGE_STILL_NO_MONEY, FACE_LUDLOW);
		}
		else if (money < AConstants::GetIntConstant(AConstantTypes::ParkInstantMoneyFailureLevel))
		{
			m_bMoneyGameOver = true;
			say(MESSAGE_BANKRUPT, FACE_LUDLOW);
		}
		else
		{
			m_bMoneyWarning = true;
			m_bHadMoneyWarning = true;
			say(MESSAGE_NO_MONEY, FACE_LUDLOW);
		}
	}
	else if (m_bHadMoneyWarning)
	{
		say(MESSAGE_MONEY_AGAIN, FACE_LUDLOW);
		m_bHadMoneyWarning = false;
	}
	else if (quarter == 0)
		say(MESSAGE_WELCOME, FACE_HAMMOND);
	else if (info.GetCurrent10Rating() == 10)
		say(MESSAGE_FIVE_STARS, FACE_HAMMOND);
	else if (AParkManager::GetParkManager()->GetParkState() == AParkManager::PARK_CLOSED ||
	         AParkManager::GetParkManager()->GetParkState() == AParkManager::PARK_CLOSING)
		say(MESSAGE_PARK_CLOSED, FACE_LUDLOW);
	else if (GetWholeQuarter(AParkStatistics::STATISTIC_VISITOR_FATALITIES_COUNT, 1) > 0)
		say(MESSAGE_FATALITIES_VARIANTS + random.GetInt(0, 4), FACE_LUDLOW);
	else if (m_bTornadoOccurred)
		say(m_iTornadoFatalities > 0 ? MESSAGE_DEADLY_TORNADO : MESSAGE_TORNADO, FACE_LUDLOW);
	else if (m_bHerbSlaughterOccurred)
		say(MESSAGE_HERBIVORE_SLAUGHTER, FACE_LUDLOW);
	else if (dinosaurs > 0 && AParkManager::GetParkManager()->GetRangerControllerList()->GetNumControllers() == 0)
		say(MESSAGE_NO_RANGERS, FACE_LUDLOW);
	else if (info.GetAverageSec() < 0.2f)
		say(MESSAGE_LOW_SECURITY, FACE_LUDLOW);
	else if (!m_bHadAllDNA && incompleteDinos == 0 && fossilHunt.IsAllHuntingGroundSetsUnlocked())
	{
		m_bHadAllDNA = true;
		say(MESSAGE_ALL_DNA, FACE_HAMMOND);
	}
	else if (dinos.GetNumExistingPopulationDinoTypes() >= 2 && !m_bHadSecondDino)
	{
		m_bHadSecondDino = true;
		say(MESSAGE_SECOND_SPECIES, FACE_HAMMOND);
	}
	else if (AUnitDinosaur::GetNumSickDinosaurs() > 0)
		say(MESSAGE_SICK_DINOSAURS, FACE_HAMMOND);
	else if (rating < oldRating)
		say(MESSAGE_WORSE_RATING, FACE_LUDLOW);
	else if (money < 1000 && income < GetWholeQuarter(AParkStatistics::STATISTIC_TOTAL_EXPENSE, 1))
		say(MESSAGE_LOSS_VARIANTS + random.GetInt(0, 4), FACE_LUDLOW);
	else if (money > 10000 && income > GetWholeQuarter(AParkStatistics::STATISTIC_TOTAL_INCOME, 2) * 2)
		say(MESSAGE_PROFIT_VARIANTS + random.GetInt(0, 4), FACE_LUDLOW);
	else if (rating > oldRating)
		say(MESSAGE_BETTER_RATING_VARIANTS + random.GetInt(0, 4), FACE_HAMMOND);
	else if (!research.GetCurrentResearch() && research.GetAvailableItems().Count() > 0)
		say(MESSAGE_NO_RESEARCH, FACE_LUDLOW);
	else if (oldDinosaurs > dinosaurs + 2)
		say(MESSAGE_FEWER_DINOSAURS, FACE_HAMMOND);
	else if (info.GetCleanerVisitorLevel() == AParkInfo::CLEANERS_MUCH_TOO_FEW)
		say(MESSAGE_MORE_CLEANERS, FACE_LUDLOW);
	else if (info.GetParkDensity() > 0.75f)
		say(MESSAGE_TOO_DENSE, FACE_LUDLOW);
	else if (info.IsGatePriceTooExpensive(static_cast<int>(player.GetEntryFee() / 5 + 100)))
		say(MESSAGE_ENTRY_FEE_TOO_HIGH, FACE_LUDLOW);
	else if (!m_bHadOneDino && dinos.GetNumCanCreateDinoTypes() < 2 && quarter > 4)
	{
		m_bHadOneDino = true;
		say(MESSAGE_ONE_SPECIES, FACE_HAMMOND);
	}
	else if (!m_bHadDigTeam && fossilHunt.GetMaxTeams() < 2 && incompleteDinos != 0 &&
	         !fossilHunt.AreAllUnlockedSitesExhausted() && quarter > 1)
	{
		m_bHadDigTeam = true;
		say(MESSAGE_ONE_DIG_TEAM, FACE_HAMMOND);
	}
	else if (!m_bHadLowResearch && research.GetCompletedItems().Count() < 4 && quarter > 3)
		say(MESSAGE_LITTLE_RESEARCH, FACE_LUDLOW);
	else if (!m_bHadLowDNA && dinos.GetTotalDNALevelOfAllDinos() < 100 && quarter > 3)
	{
		m_bHadLowDNA = true;
		say(MESSAGE_LITTLE_DNA, FACE_HAMMOND);
	}
	else if (!m_bHadZeroStar && info.GetHighest10Rating() == 0 && quarter > 3)
	{
		m_bHadZeroStar = true;
		say(MESSAGE_NO_STARS, FACE_LUDLOW);
	}
	else if (dinosaurs > oldDinosaurs + 2)
		say(MESSAGE_MORE_DINOSAURS, FACE_HAMMOND);
	else if (GetQuarter(AParkStatistics::STATISTIC_INFRASTRUCTURE_EXPENSE, 1) < 1.0f)
		say(MESSAGE_NOTHING_BUILT, FACE_LUDLOW);
	else if (GetQuarter(AParkStatistics::STATISTIC_DINO_EXPENSE, 1) < 1.0f)
		say(MESSAGE_NO_NEW_DINOSAURS, FACE_HAMMOND);
	else
	{
		const int message = MESSAGE_NOTHING_VARIANTS + random.GetInt(0, 4);
		say(message, random.GetFloat() < 0.5f ? FACE_HAMMOND : FACE_LUDLOW);
	}
	m_bTornadoOccurred = false;
	m_iTornadoFatalities = 0;
	m_bHerbSlaughterOccurred = false;
}

bool AHeadOfficePerformanceData::Serialise(ASaveData& data)
{
	data.PutValue("CurrentMessage", m_iCurrentMessage);
	data.PutValue("HadAllDNA", m_bHadAllDNA);
	data.PutValue("HadSecondDino", m_bHadSecondDino);
	data.PutValue("HadLowScore", m_bHadLowScore);
	data.PutValue("HadOneDino", m_bHadOneDino);
	data.PutValue("HadDigTeam", m_bHadDigTeam);
	data.PutValue("HadLowResearch", m_bHadLowResearch);
	data.PutValue("HadLowDNA", m_bHadLowDNA);
	data.PutValue("HadZeroStar", m_bHadZeroStar);
	data.PutValue("HadFewBuildings", m_bHadFewBuildings);
	data.PutValue("HadNoNewDinosaurs", m_bHadNoNewDinosaurs);
	data.PutValue("FaceType", static_cast<int>(m_eFaceType));
	data.PutValue("TornadoOccurred", m_bTornadoOccurred);
	data.PutValue("TornadoFatalities", m_iTornadoFatalities);
	data.PutValue("HerbSlaughterOccurred", m_bHerbSlaughterOccurred);
	return true;
}

bool AHeadOfficePerformanceData::Deserialise(ASaveData& data)
{
	const unsigned int version = data.GetClassVersionMajor(m_sClass);
	data.GetValue("CurrentMessage", m_iCurrentMessage);
	data.GetValue("HadAllDNA", m_bHadAllDNA);
	data.GetValue("HadSecondDino", m_bHadSecondDino);
	data.GetValue("HadLowScore", m_bHadLowScore);
	data.GetValue("HadOneDino", m_bHadOneDino);
	data.GetValue("HadDigTeam", m_bHadDigTeam);
	data.GetValue("HadLowResearch", m_bHadLowResearch);
	data.GetValue("HadLowDNA", m_bHadLowDNA);
	data.GetValue("HadZeroStar", m_bHadZeroStar);
	data.GetValue("HadFewBuildings", m_bHadFewBuildings);
	data.GetValue("HadNoNewDinosaurs", m_bHadNoNewDinosaurs);
	if (version >= 2)
	{
		int faceType = 0;
		data.GetValue("FaceType", faceType);
		m_eFaceType = static_cast<FaceType>(faceType);
	}
	if (version >= 3)
	{
		data.GetValue("TornadoOccurred", m_bTornadoOccurred);
		data.GetValue("TornadoFatalities", m_iTornadoFatalities);
		data.GetValue("HerbSlaughterOccurred", m_bHerbSlaughterOccurred);
	}
	return true;
}

int AHeadOfficePerformanceData::GetCurrentMessageId()
{
	return m_iCurrentMessage;
}

Toshi::TLString AHeadOfficePerformanceData::GetCurrentMessage()
{
	return Toshi::TSystem::GetLocale()->Get(m_iCurrentMessage);
}

AHeadOfficePerformanceData::FaceType AHeadOfficePerformanceData::GetCurrentFaceType()
{
	return m_eFaceType;
}

bool AHeadOfficePerformanceData::IsCurrentlyMoneyWarning()
{
	return m_bMoneyWarning;
}

bool AHeadOfficePerformanceData::IsCurrentlyMoneyGameOver()
{
	return m_bMoneyGameOver;
}

void AHeadOfficePerformanceData::HaveHadTornado(int fatalities)
{
	m_bTornadoOccurred = true;
	m_iTornadoFatalities += fatalities;
}

void AHeadOfficePerformanceData::HaveHadHerbSlaughter()
{
	m_bHerbSlaughterOccurred = true;
}

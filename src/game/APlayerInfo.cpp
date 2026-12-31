#include "game/APlayerInfo.h"

#include "game/AConstants.h"
#include "game/ACorporateInfo.h"
#include "game/ALocale.h"
#include "game/AMissionController.h"
#include "game/AParkInfo.h"
#include "game/AParkManager.h"
#include "game/AParkStatistics.h"
#include "game/ASaveData.h"
#include "game/ParkState.h"
#include "game/UnitLink.h"
#include "toshi/gui/TGUIColour.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>

using Toshi::TClass;
using Toshi::TLString;
using Toshi::TObject;

JPOG_DEFINE_CLASS(APlayerInfo, TObject)

namespace
{

using Statistics = AParkStatistics;

// Where the park's statistics count each type of money. Some count in two places.
constexpr Statistics::StatisticType STATISTICS[APlayerInfo::MONEY_TYPE_COUNT] = {
    Statistics::STATISTIC_COUNT,
    Statistics::STATISTIC_PARK_GATE_INCOME,
    Statistics::STATISTIC_STRUCTURE_INCOME,
    Statistics::STATISTIC_DINO_INCOME,
    Statistics::STATISTIC_COUNT,
    Statistics::STATISTIC_STRUCTURE_EXPENSE,
    Statistics::STATISTIC_DINO_EXPENSE,
    Statistics::STATISTIC_RESEARCH_EXPENSE,
    Statistics::STATISTIC_INFRASTRUCTURE_EXPENSE,
    Statistics::STATISTIC_VISITOR_FATALITIES_EXPENSE};

Statistics::StatisticType GetSecondStatistic(APlayerInfo::MoneyType type)
{
	return type == APlayerInfo::MONEY_DINOSAURS || type == APlayerInfo::MONEY_FATALITIES
	           ? Statistics::STATISTIC_DINO_AND_FATALITY_EXPENSE
	           : Statistics::STATISTIC_COUNT;
}

void Accumulate(Statistics::StatisticType type, int amount)
{
	if (type != Statistics::STATISTIC_COUNT)
		AParkManager::GetParkStats()->AccumulateStatistic(type, static_cast<float>(amount));
}

Toshi::TGUIColour s_oProfitColour;
Toshi::TGUIColour s_oExpenseColour;

Toshi::TGUIColour GetColour(AConstantTypes::eVector3Constants name)
{
	const Toshi::TVector3& colour = AConstants::GetVector3Constant(name);
	return Toshi::TGUIColour(colour.x, colour.y, colour.z, 1.0f);
}

} // namespace

APlayerInfo::MoneyChangeEvent::MoneyChangeEvent(int money, int change, bool isEnabled)
    : m_iMoney(money), m_iChange(change), m_bIsEnabled(isEnabled)
{
}

APlayerInfo::MoneyChangeEvent& APlayerInfo::MoneyChangeEvent::operator=(const MoneyChangeEvent& other) = default;

APlayerInfo::MoneyPreviewEvent::MoneyPreviewEvent(bool isActive, int value, bool canAfford, const TLString& description)
    : m_bIsActive(isActive), m_iPreviewValue(value), m_bCanAfford(canAfford), m_sDescription(description)
{
}

APlayerInfo::MoneyPreviewEvent::MoneyPreviewEvent(const MoneyPreviewEvent& other) = default;
APlayerInfo::MoneyPreviewEvent::~MoneyPreviewEvent() = default;
APlayerInfo::MoneyPreviewEvent& APlayerInfo::MoneyPreviewEvent::operator=(const MoneyPreviewEvent& other) = default;

bool APlayerInfo::MoneyPreviewEvent::IsActive()
{
	return m_bIsActive;
}

int APlayerInfo::MoneyPreviewEvent::GetPreviewValue()
{
	return m_iPreviewValue;
}

bool APlayerInfo::MoneyPreviewEvent::CanAfford()
{
	return m_bCanAfford;
}

TLString APlayerInfo::MoneyPreviewEvent::GetDescription()
{
	return m_sDescription;
}

APlayerInfo::APlayerInfo()
    : m_uiEntryFee(AConstants::GetIntConstant(AConstantTypes::ParkStartEntryFee)), m_iPlayerMoney(0),
      m_iLeftOverTaxCents(0), m_bIsMoneySystemEnabled(true), m_iNumStackedChanges(0), m_oMoneyChangeEmitter(this),
      m_oMoneyPreviewEmitter(this)
{
	s_oProfitColour = GetColour(AConstantTypes::MoneyProfitColour);
	s_oExpenseColour = GetColour(AConstantTypes::MoneyExpenseColour);
}

APlayerInfo::~APlayerInfo() = default;

void APlayerInfo::Create()
{
	SetInitialMoney();
}

void APlayerInfo::Update(float)
{
	m_iNumStackedChanges = 0;
}

bool APlayerInfo::Serialise(ASaveData& data)
{
	data.PutValue("EntryFee", m_uiEntryFee);
	data.PutValue("PlayerMoney", m_iPlayerMoney);
	data.PutValue("LeftOverTaxCents", m_iLeftOverTaxCents);
	return true;
}

bool APlayerInfo::Deserialise(ASaveData& data)
{
	data.GetValue("EntryFee", m_uiEntryFee);
	data.GetValue("PlayerMoney", m_iPlayerMoney);
	data.GetValue("LeftOverTaxCents", m_iLeftOverTaxCents);
	MoneyChangeEvent event(m_iPlayerMoney, 0, m_bIsMoneySystemEnabled);
	m_oMoneyChangeEmitter.Throw(&event);
	return true;
}

unsigned int APlayerInfo::GetEntryFee() const
{
	return m_uiEntryFee;
}

unsigned int APlayerInfo::GetMaxEntryFee() const
{
	return AConstants::GetIntConstant(AConstantTypes::ParkMaxEntryFee);
}

void APlayerInfo::SetEntryFee(unsigned int fee)
{
	m_uiEntryFee = fee;
	AParkManager::GetParkInfo()->UpdateThroughput();
}

void APlayerInfo::ModifyEntryFee(int change)
{
	const int fee = static_cast<int>(m_uiEntryFee) + change;
	m_uiEntryFee = std::max(std::min(fee, AConstants::GetIntConstant(AConstantTypes::ParkMaxEntryFee)), 0);
	AParkManager::GetParkInfo()->UpdateThroughput();
}

int APlayerInfo::GetPlayerMoney() const
{
	return m_iPlayerMoney;
}

void APlayerInfo::SetInitialMoney()
{
	SetInitialMoney(AConstants::GetIntConstant(jpog::IsCheatMode() ? AConstantTypes::ParkStartPlayerMoneyCheat
	                                                               : AConstantTypes::ParkStartPlayerMoney));
}

void APlayerInfo::SetInitialMoney(int money)
{
	m_iPlayerMoney = money;
	AParkManager::GetParkStats()->SetStatistic(Statistics::STATISTIC_PLAYER_CASH, static_cast<float>(money));
	MoneyChangeEvent event(m_iPlayerMoney, 0, m_bIsMoneySystemEnabled);
	m_oMoneyChangeEmitter.Throw(&event);
}

void APlayerInfo::SetMoneySystemEnabled(bool isEnabled)
{
	m_bIsMoneySystemEnabled = isEnabled;
	MoneyChangeEvent event(m_iPlayerMoney, 0, isEnabled);
	m_oMoneyChangeEmitter.Throw(&event);
}

bool APlayerInfo::CanCost(int amount, MoneyType type)
{
	if (jpog::IsMoneyIgnored())
		return true;
	switch (type)
	{
	case MONEY_DINOSAURS:
	case MONEY_RESEARCH:
	case MONEY_BUILDING:
		return m_iPlayerMoney - amount >= 0;
	case MONEY_UPKEEP:
	case MONEY_FATALITIES:
		return true;
	default:
		return false;
	}
}

bool APlayerInfo::HaveCost(int amount, MoneyType type)
{
	if (!m_bIsMoneySystemEnabled)
		return false;
	if (jpog::IsMoneyIgnored())
		return true;
	if (amount >= 0 && !CanCost(amount, type))
		return false;

	m_iPlayerMoney -= amount;
	Accumulate(STATISTICS[type], amount);
	Accumulate(GetSecondStatistic(type), amount);
	Accumulate(Statistics::STATISTIC_TOTAL_PROFIT, -amount);
	Accumulate(Statistics::STATISTIC_TOTAL_EXPENSE, amount);
	AParkManager::GetParkStats()->SetStatistic(Statistics::STATISTIC_PLAYER_CASH, static_cast<float>(m_iPlayerMoney));
	MoneyChangeEvent event(m_iPlayerMoney, -amount, m_bIsMoneySystemEnabled);
	m_oMoneyChangeEmitter.Throw(&event);
	return true;
}

void APlayerInfo::EarnProfit(int amount, MoneyType type)
{
	if (!m_bIsMoneySystemEnabled || jpog::IsMoneyIgnored() || amount == 0)
		return;
	if (amount > 0)
	{
		// The tax is always 0 in the finished game.
		const float tax = AParkManager::GetCorporateInfo()->GetCurrentTaxRate() * static_cast<float>(amount) +
		                  static_cast<float>(m_iLeftOverTaxCents) / 100.0f;
		const int wholeTax = static_cast<int>(tax);
		m_iLeftOverTaxCents = static_cast<signed char>((tax - static_cast<float>(wholeTax)) * 100.0f);
		m_iPlayerMoney += amount - wholeTax;
		Accumulate(STATISTICS[type], amount);
		Accumulate(GetSecondStatistic(type), amount);
		Accumulate(Statistics::STATISTIC_TOTAL_PROFIT, amount);
		Accumulate(Statistics::STATISTIC_TOTAL_INCOME, amount);
		Accumulate(Statistics::STATISTIC_TAX_PAID, wholeTax);
		MoneyChangeEvent event(m_iPlayerMoney, amount - wholeTax, m_bIsMoneySystemEnabled);
		m_oMoneyChangeEmitter.Throw(&event);
	}
	else
	{
		m_iPlayerMoney += amount;
		// The original has no check that the type has a statistic here.
		Accumulate(STATISTICS[type], -amount);
		Accumulate(Statistics::STATISTIC_TOTAL_PROFIT, amount);
		Accumulate(Statistics::STATISTIC_TOTAL_EXPENSE, -amount);
		MoneyChangeEvent event(m_iPlayerMoney, -amount, m_bIsMoneySystemEnabled);
		m_oMoneyChangeEmitter.Throw(&event);
	}
	AParkManager::GetParkStats()->SetStatistic(Statistics::STATISTIC_PLAYER_CASH, static_cast<float>(m_iPlayerMoney));
}

void APlayerInfo::CheatGiveMoney(int amount)
{
	m_iPlayerMoney += amount;
	MoneyChangeEvent event(m_iPlayerMoney, 0, m_bIsMoneySystemEnabled);
	m_oMoneyChangeEmitter.Throw(&event);
}

void APlayerInfo::CheatHalveMoney()
{
	m_iPlayerMoney /= 2;
	MoneyChangeEvent event(m_iPlayerMoney, 0, m_bIsMoneySystemEnabled);
	m_oMoneyChangeEmitter.Throw(&event);
}

bool APlayerInfo::IsMoneyTypeExpense(MoneyType type)
{
	return type >= MONEY_UPKEEP && type < MONEY_TYPE_COUNT;
}

bool APlayerInfo::IsMoneyTypeIncome(MoneyType type)
{
	return type >= MONEY_PARK_GATE && type <= MONEY_FOSSILS_SOLD;
}

bool APlayerInfo::SetMoneyPreview(int amount, MoneyType type, const TLString& description)
{
	if (!m_bIsMoneySystemEnabled)
		return true;
	const bool canAfford = CanCost(amount, type);
	MoneyPreviewEvent event(true, amount, canAfford, description);
	m_oMoneyPreviewEmitter.Throw(&event);
	return canAfford;
}

void APlayerInfo::ClearMoneyPreview()
{
	if (!m_bIsMoneySystemEnabled)
		return;
	MoneyPreviewEvent event(false, 0, false, TLString());
	m_oMoneyPreviewEmitter.Throw(&event);
}

void APlayerInfo::AddMoneyChange(const Toshi::TVector3& position, int amount, bool isStacked)
{
	if (amount == 0 || AMissionController::GetInstance()->IsMissionSiteB(-1))
		return;
	float height = -3.0f; // y points down
	if (isStacked)
		height += static_cast<float>(m_iNumStackedChanges++) * -0.2f;
	jpog::ShowFloatingText(ALocale::FormatMoney(amount), amount < 0 ? s_oExpenseColour : s_oProfitColour, position,
	                       2.0f, height);
}

Toshi::TEmitter<APlayerInfo, APlayerInfo::MoneyChangeEvent>& APlayerInfo::GetMoneyChangeEmitter()
{
	return m_oMoneyChangeEmitter;
}

Toshi::TEmitter<APlayerInfo, APlayerInfo::MoneyPreviewEvent>& APlayerInfo::GetMoneyPreviewEmitter()
{
	return m_oMoneyPreviewEmitter;
}

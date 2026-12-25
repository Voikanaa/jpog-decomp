#include "game/ACommonBuildingComponent.h"

#include "game/AActualStaffControllerList.h"
#include "game/AAnimatableObject.h"
#include "game/ACommonBuildingData.h"
#include "game/AConstants.h"
#include "game/AParkManager.h"
#include "game/AParkStatistics.h"
#include "game/AParkTime.h"
#include "game/ASaveData.h"
#include "game/ASeparateAnimation.h"
#include "game/AServiceTarget.h"
#include "game/ASteer.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitStaff.h"
#include "game/AUnitTraits.h"
#include "game/AVisitorInterface.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <utility>

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TVector3;

JPOG_DEFINE_CLASS_COMMON_WITH_VERSION(ACommonBuildingComponent, AUnitComponent, 0x20000)

float ACommonBuildingComponent::sm_fDamageUpdateTime = 1.0f;
const ANamedAnimation ACommonBuildingComponent::sm_oStaffCowerAnim("idle_cower_lp");
const ANamedAnimation ACommonBuildingComponent::sm_oStaffCleanAnim("idle_vac_lp");
AAccessorTable ACommonBuildingComponent::sm_oAccessorTable;
const float ACommonBuildingComponent::sm_cfCleanRequestLevel = 0.9f;

namespace
{

// Our names.
constexpr float VISITOR_MONEY_HEIGHT = 3.0f;
constexpr float CLEAN_DURATION = 8.0f;
constexpr float SMALL_CHANGE = 1e-6f; // of the cleanliness
constexpr float VERY_DIRTY = 0.05f;   // damages the building
constexpr float NO_COWER_TIME = -1.0f;

ACleanerControllerList& GetCleaners()
{
	return *AParkManager::GetParkManager()->GetCleanerControllerList();
}

AAnimatableObject& GetAnimations(const AUnit& unit)
{
	return *static_cast<const AVisibleUnit&>(unit).GetAnimatableObject();
}

} // namespace

TObject* ACommonBuildingComponent::CreateObject()
{
	return new ACommonBuildingComponent;
}

TObject* ACommonBuildingComponent::CreateObjectInPlace(void* memory)
{
	return new (memory) ACommonBuildingComponent;
}

void ACommonBuildingComponent::InitialiseStatic()
{
	sm_oAccessorTable.Initialise(nullptr);
	const auto add = [](const char* name, void (ACommonBuildingComponent::*get)(PPropertyValue&))
	{ sm_oAccessorTable.AddAccessor(name, static_cast<AAccessor::GetMethod>(get), nullptr, nullptr, nullptr); };
	add("LastMonthProfit", &ACommonBuildingComponent::GetLastMonthProfit);
	add("NewMonthProfit", &ACommonBuildingComponent::GetNewMonthProfit);
	add("TotalProfit", &ACommonBuildingComponent::GetTotalProfit);
	add("LastMonthThroughput", &ACommonBuildingComponent::GetLastMonthThroughput);
	add("NewMonthThroughput", &ACommonBuildingComponent::GetNewMonthThroughput);
	add("TotalThroughput", &ACommonBuildingComponent::GetTotalThroughput);
	add("Cleanliness", &ACommonBuildingComponent::GetCleanliness);
	add("AvIncSat", &ACommonBuildingComponent::GetAvIncSat);
	add("Population", &ACommonBuildingComponent::GetPopulation);
	add("Capacity", &ACommonBuildingComponent::GetCapacity);
	add("Health", &ACommonBuildingComponent::GetHealth);
	add("CleanPriority", &ACommonBuildingComponent::GetCleanPriority);
	add("CleanNowRequest", &ACommonBuildingComponent::GetCleanNowRequest);

	const auto addNumber = [](const char* name, int (ACommonBuildingComponent::*get)())
	{ sm_oAccessorTable.AddAccessor(new jpog::GetAccessor<ACommonBuildingComponent, int>(name, get)); };
	addNumber("QuarterProfit", &ACommonBuildingComponent::GetQuarterProfit);
	addNumber("QuarterThroughput", &ACommonBuildingComponent::GetQuarterThroughput);
	addNumber("LastMonthCost", &ACommonBuildingComponent::GetLastMonthCost);
}

void ACommonBuildingComponent::DeinitialiseStatic()
{
}

ACommonBuildingComponent::ACommonBuildingComponent()
    : AUnitComponent(true), m_iLastMonthProfit(0), m_iNewMonthProfit(0), m_iQuarterProfit(0), m_iTotalProfit(0),
      m_iLastMonthThroughput(0), m_iNewMonthThroughput(0), m_iQuarterThroughput(0), m_iTotalThroughput(0),
      m_fCleanliness(1.0f), m_fAvIncSat(0.0f), m_iPopulation(0), m_iHealth(0), m_fCleanPriority(0.0f), m_uiFlags(0),
      m_uiDinoInsideCount(0), m_fCowerTime(NO_COWER_TIME)
{
}

ACommonBuildingComponent::~ACommonBuildingComponent()
{
	GetCleaners().RemoveServiceTarget(GetOwner());
}

const TClass* ACommonBuildingComponent::GetStaticDataClass()
{
	return &ACommonBuildingData::m_sClass;
}

const ACommonBuildingData* ACommonBuildingComponent::GetCommonData() const
{
	return static_cast<const ACommonBuildingData*>(GetUnitStaticData());
}

ACommonBuildingData* ACommonBuildingComponent::GetCommonData()
{
	return static_cast<ACommonBuildingData*>(GetUnitStaticData());
}

void ACommonBuildingComponent::Initialise(AUnit& owner, const PProperties* properties)
{
	AUnitComponent::Initialise(owner, properties);
	m_iHealth = GetCommonData()->GetMaxHealth();
}

bool ACommonBuildingComponent::Serialise(ASaveData& data)
{
	data.PutValue("LastMonthProfit", m_iLastMonthProfit);
	data.PutValue("NewMonthProfit", m_iNewMonthProfit);
	data.PutValue("TotalProfit", m_iTotalProfit);
	data.PutValue("LastMonthThroughput", m_iLastMonthThroughput);
	data.PutValue("NewMonthThroughput", m_iNewMonthThroughput);
	data.PutValue("TotalThroughput", m_iTotalThroughput);
	data.PutValue("Cleanliness", m_fCleanliness);
	data.PutValue("AvIncSat", m_fAvIncSat);
	data.PutValue("Population", m_iPopulation);
	data.PutValue("Health", m_iHealth);
	data.PutValue("CleanPriority", m_fCleanPriority);
	data.PutValue("Flags", m_uiFlags);
	data.PutValue("DinoInsideCount", m_uiDinoInsideCount);
	data.PutValue("CowerTime", m_fCowerTime);
	data.PutValue("QuarterProfit", m_iQuarterProfit);
	data.PutValue("QuarterThroughput", m_iQuarterThroughput);
	return true;
}

bool ACommonBuildingComponent::Deserialise(ASaveData& data)
{
	data.GetValue("LastMonthProfit", m_iLastMonthProfit);
	data.GetValue("NewMonthProfit", m_iNewMonthProfit);
	data.GetValue("TotalProfit", m_iTotalProfit);
	data.GetValue("LastMonthThroughput", m_iLastMonthThroughput);
	data.GetValue("NewMonthThroughput", m_iNewMonthThroughput);
	data.GetValue("TotalThroughput", m_iTotalThroughput);
	data.GetValue("Cleanliness", m_fCleanliness);
	data.GetValue("AvIncSat", m_fAvIncSat);
	data.GetValue("Population", m_iPopulation);
	data.GetValue("Health", m_iHealth);
	data.GetValue("CleanPriority", m_fCleanPriority);
	data.GetValue("Flags", m_uiFlags);
	data.GetValue("DinoInsideCount", m_uiDinoInsideCount);
	data.GetValue("CowerTime", m_fCowerTime);
	if (data.GetClassVersionMajor(m_sClass) >= 2)
	{
		data.GetValue("QuarterProfit", m_iQuarterProfit);
		data.GetValue("QuarterThroughput", m_iQuarterThroughput);
	}
	else
	{
		m_iQuarterProfit = m_iNewMonthProfit + m_iLastMonthProfit;
		m_iQuarterThroughput = m_iNewMonthThroughput + m_iLastMonthThroughput;
	}
	return true;
}

void ACommonBuildingComponent::Imp_UpdateControl(float)
{
	AParkTime& time = *AParkManager::GetParkTime();
	const bool isDamaged = m_iHealth < GetMaxHealth() || m_fCleanliness < VERY_DIRTY;
	if (time.IsNewSecond() && isDamaged && m_iHealth > 0)
	{
		GetOwner()->HurtUnit(
		    static_cast<float>(AConstants::GetIntConstant(AConstantTypes::BuildingSelfDamagePerSecond)),
		    static_cast<AUnit::UnitHurtType>(0), nullptr);
	}
	if (time.IsNewMonth())
	{
		m_iLastMonthProfit = m_iNewMonthProfit;
		m_iLastMonthThroughput = m_iNewMonthThroughput;
		m_iNewMonthProfit = 0;
		m_iNewMonthThroughput = 0;
	}
	if (AParkManager::GetParkStats()->IsNewQuarter())
	{
		m_iQuarterProfit = 0;
		m_iQuarterThroughput = 0;
	}
}

// Paths

int ACommonBuildingComponent::GetPathCodeForName(const Toshi::TPCString& name)
{
	const Toshi::TCString& text = name.GetCString();
	if (text.CompareNoCase("Clean", -1) == 0)
		return PATH_CLEAN;
	return text.CompareNoCase("Hide", -1) == 0 ? PATH_HIDE : PATH_NONE;
}

float ACommonBuildingComponent::GetPathExitDelay(const AUnit& unit, int path)
{
	if (path != PATH_CLEAN)
		return 0.0f;
	GetAnimations(unit).PlayAnim(sm_oStaffCleanAnim, false, false);
	return CLEAN_DURATION;
}

bool ACommonBuildingComponent::IsPathExitUnlocked(const AUnit& unit, int path)
{
	if (path != PATH_HIDE || !unit.IsVisitor() || IsDinosaurInside())
		return true;
	const float now = AParkManager::GetParkTime()->GetTotalParkTime();
	if (m_fCowerTime < 0.0f)
	{
		m_fCowerTime = now + AConstants::GetFloatConstant(AConstantTypes::VisCowerPeriod);
		return false;
	}
	return m_fCowerTime < now;
}

void ACommonBuildingComponent::UnitExitedPath(AUnit& unit, int path)
{
	if (path == PATH_CLEAN)
	{
		const float dirt = 1.0f - m_fCleanliness;
		CleanBuilding();
		static_cast<AUnitStaff&>(unit).HaveCleanedBuilding(static_cast<AUnitBuilding*>(GetOwner()), dirt);
	}
	else if (path == PATH_HIDE)
	{
		m_fCowerTime = NO_COWER_TIME;
	}
}

void ACommonBuildingComponent::UnitEnqueuedPath(AUnit& unit, int path)
{
	if (path != PATH_HIDE || !unit.IsVisitor())
		return;
	AAnimatableObject& animations = GetAnimations(unit);
	animations.SetAutoBlend(false);
	animations.PlayAnim(sm_oStaffCowerAnim, true, false);
}

void ACommonBuildingComponent::UnitDequeuedPath(AUnit& unit, int path)
{
	if (path != PATH_HIDE || !unit.IsVisitor())
		return;
	AAnimatableObject& animations = GetAnimations(unit);
	animations.StopAnim(sm_oStaffCowerAnim);
	animations.SetAutoBlend(true);
}

// Health and dirt

float ACommonBuildingComponent::GetHealthRatio() const
{
	return static_cast<float>(m_iHealth) / static_cast<float>(GetMaxHealth());
}

int ACommonBuildingComponent::GetMaxHealth() const
{
	return GetCommonData()->GetMaxHealth();
}

int ACommonBuildingComponent::GetHealth() const
{
	return m_iHealth;
}

void ACommonBuildingComponent::SetHealth(int health)
{
	m_iHealth = std::clamp(health, 0, GetMaxHealth());
}

void ACommonBuildingComponent::ChangeHealth(int change)
{
	SetHealth(m_iHealth + change);
}

void ACommonBuildingComponent::SetToFullHealth()
{
	if (AUnit* owner = GetOwner())
		owner->HealUnit(static_cast<float>(GetMaxHealth()), static_cast<AUnit::UnitHealType>(1), owner);
	m_fCleanliness = std::max(m_fCleanliness, 0.5f);
}

bool ACommonBuildingComponent::IsCleanNowRequested() const
{
	return (m_uiFlags & FLAG_CLEAN_NOW) != 0;
}

void ACommonBuildingComponent::SetCleanNowRequest(bool isRequested)
{
	if (isRequested)
		m_uiFlags |= FLAG_CLEAN_NOW;
	else
		m_uiFlags &= static_cast<unsigned char>(~FLAG_CLEAN_NOW);
	GetCleaners().UpdateServiceTarget(GetOwner(), AServiceTarget::TARGET_CLEAN);
}

float ACommonBuildingComponent::GetCleanPriority() const
{
	return m_fCleanPriority;
}

void ACommonBuildingComponent::SetCleanPriority(float priority)
{
	m_fCleanPriority = priority;
	GetCleaners().UpdateServiceTarget(GetOwner(), AServiceTarget::TARGET_CLEAN);
}

float ACommonBuildingComponent::GetCleanliness() const
{
	return m_fCleanliness;
}

void ACommonBuildingComponent::AddDirtiness(float amount)
{
	const float cleanliness = std::max(m_fCleanliness - amount, 0.0f);
	if (m_fCleanliness - cleanliness < SMALL_CHANGE)
		return;
	m_fCleanliness = cleanliness;
	if (cleanliness <= sm_cfCleanRequestLevel)
		GetCleaners().UpdateServiceTarget(GetOwner(), AServiceTarget::TARGET_CLEAN);
}

void ACommonBuildingComponent::CleanBuilding()
{
	m_fCleanliness = 1.0f;
	m_uiFlags &= static_cast<unsigned char>(~FLAG_CLEAN_NOW);
	GetCleaners().RemoveServiceTarget(GetOwner());
}

// Money

void ACommonBuildingComponent::ObtainProfitFromVisitor(int fee, int cost, AVisitorInterface& visitor)
{
	if (GetCommonData()->IsDelayedThroughput())
	{
		++m_iTotalThroughput;
		++m_iNewMonthThroughput;
		++m_iQuarterThroughput;
	}
	visitor.SpendCash(fee);
	TVector3 position;
	visitor.GetSteer().GetPosition(position);
	position.y -= VISITOR_MONEY_HEIGHT;
	HaveIncomeAndExpenseAtPosition(fee, cost, position, APlayerInfo::MONEY_VISITORS, APlayerInfo::MONEY_UPKEEP);
}

void ACommonBuildingComponent::HaveIncomeAndExpense(int income, int expense, APlayerInfo::MoneyType incomeType,
                                                    APlayerInfo::MoneyType expenseType)
{
	AUnit& owner = *GetOwner();
	TVector3 position = owner.GetSteer().GetPosition();
	const float centerHeight = owner.GetTrait(TRAIT_CENTER_HEIGHT);
	position.y -= centerHeight + centerHeight;
	HaveIncomeAndExpenseAtPosition(income, expense, position, incomeType, expenseType);
}

void ACommonBuildingComponent::HaveIncomeAndExpenseAtPosition(int income, int expense, const TVector3& position,
                                                              APlayerInfo::MoneyType incomeType,
                                                              APlayerInfo::MoneyType expenseType)
{
	const int profit = income - expense;
	APlayerInfo& player = *AParkManager::GetPlayerInfo();
	player.EarnProfit(income, incomeType);
	player.HaveCost(expense, expenseType);
	m_iNewMonthProfit += profit;
	m_iTotalProfit += profit;
	m_iQuarterProfit += profit;
	player.AddMoneyChange(position, profit, true);
}

void ACommonBuildingComponent::HaveExpense(int amount, APlayerInfo::MoneyType type)
{
	HaveIncomeAndExpense(0, amount, APlayerInfo::MONEY_VISITORS, type);
}

void ACommonBuildingComponent::HaveIncome(int amount, APlayerInfo::MoneyType type)
{
	HaveIncomeAndExpense(amount, 0, type, APlayerInfo::MONEY_UPKEEP);
}

int ACommonBuildingComponent::GetLastMonthCost()
{
	return -m_iLastMonthProfit;
}

int ACommonBuildingComponent::GetQuarterThroughput()
{
	return m_iQuarterThroughput;
}

int ACommonBuildingComponent::GetQuarterProfit()
{
	return m_iQuarterProfit;
}

void ACommonBuildingComponent::AddSatChange(float satisfaction)
{
	m_fAvIncSat = satisfaction * 0.5f + 0.5f * m_fAvIncSat;
}

// Who is inside

int ACommonBuildingComponent::GetPopulation() const
{
	return m_iPopulation;
}

int ACommonBuildingComponent::GetCapacity() const
{
	return GetCommonData()->GetCapacity();
}

void ACommonBuildingComponent::UnitEnteredBuilding(AUnit& unit)
{
	if (unit.IsVisitor())
	{
		++m_iPopulation;
		if (!GetCommonData()->IsDelayedThroughput()) // unlike ObtainProfitFromVisitor, not in the quarter's
		{
			++m_iTotalThroughput;
			++m_iNewMonthThroughput;
		}
	}
	else if (unit.IsDinosaur() && static_cast<const AUnitDinosaur&>(unit).IsProperDinosaur())
	{
		if (!IsDinosaurInside() && !IsLockedScaredVisitors())
		{
			StaffAnimSetAutoBlend(false);
			StaffAnimPlayCower(true);
		}
		DinosaurEntered();
	}
}

void ACommonBuildingComponent::UnitExitedBuilding(AUnit& unit)
{
	if (unit.IsVisitor())
	{
		--m_iPopulation;
		if (m_iPopulation == 0 && IsLockedScaredVisitors() && !IsDinosaurInside())
		{
			StaffAnimSetAutoBlend(true);
			StaffAnimStopCower();
			m_uiFlags &= static_cast<unsigned char>(~FLAG_LOCKED_SCARED_VISITORS);
		}
	}
	else if (unit.IsDinosaur() && static_cast<const AUnitDinosaur&>(unit).IsProperDinosaur())
	{
		DinosaurExited();
		if (!IsLockedScaredVisitors() && !IsDinosaurInside())
		{
			StaffAnimSetAutoBlend(true);
			StaffAnimStopCower();
		}
	}
}

void ACommonBuildingComponent::DinosaurEntered()
{
	++m_uiDinoInsideCount;
	if (m_uiDinoInsideCount == 1)
	{
		static_cast<AUnitBuilding*>(GetOwner())
		    ->RemoveAllUnitsFromBuildingNetwork(static_cast<AUnit::LeaveBuildingReason>(3),
		                                        AInteriorNetworkNames::NETWORK_VISITORS);
	}
}

void ACommonBuildingComponent::DinosaurExited()
{
	--m_uiDinoInsideCount;
}

bool ACommonBuildingComponent::IsDinosaurInside() const
{
	return m_uiDinoInsideCount != 0;
}

bool ACommonBuildingComponent::CanHaveScaredVisitors()
{
	return !IsDinosaurInside() && m_iPopulation < GetCommonData()->GetCowerCapacity() &&
	       (std::as_const(*this).GetPopulation() == 0 || IsLockedScaredVisitors());
}

bool ACommonBuildingComponent::CanHaveNormalVisitors()
{
	return !IsDinosaurInside() && (std::as_const(*this).GetPopulation() == 0 || !IsLockedScaredVisitors());
}

void ACommonBuildingComponent::LockScaredVisitors()
{
	if (IsLockedScaredVisitors())
		return;
	if (!IsDinosaurInside())
	{
		StaffAnimSetAutoBlend(false);
		StaffAnimPlayCower(true);
	}
	m_uiFlags |= FLAG_LOCKED_SCARED_VISITORS;
}

bool ACommonBuildingComponent::IsLockedScaredVisitors()
{
	return (m_uiFlags & FLAG_LOCKED_SCARED_VISITORS) != 0;
}

// The staff

ASeparateAnimation* ACommonBuildingComponent::GetStaffAnim()
{
	const int index = GetCommonData()->GetStaffAnimNum();
	if (index < 0)
		return nullptr;
	return static_cast<ASeparateAnimation*>(&static_cast<AUnitBuilding*>(GetOwner())->GetBuildingAnimation(index));
}

void ACommonBuildingComponent::StaffAnimSetAutoBlend(bool isOn)
{
	if (ASeparateAnimation* staff = GetStaffAnim())
		staff->GetAnimatableObject()->SetAutoBlend(isOn);
}

void ACommonBuildingComponent::StaffAnimPlayNormal(bool isLooped)
{
	const int animation = GetCommonData()->GetStaffAnimPlayNormal();
	ASeparateAnimation* staff = GetStaffAnim();
	if (staff && animation >= 0)
		staff->PlaySeparateAnimation(animation, isLooped);
}

void ACommonBuildingComponent::StaffAnimPlayCower(bool isLooped)
{
	const int animation = GetCommonData()->GetStaffAnimPlayCower();
	ASeparateAnimation* staff = GetStaffAnim();
	if (staff && animation >= 0)
		staff->PlaySeparateAnimation(animation, isLooped);
}

void ACommonBuildingComponent::StaffAnimStopNormal()
{
	const int animation = GetCommonData()->GetStaffAnimPlayNormal();
	ASeparateAnimation* staff = GetStaffAnim();
	if (staff && animation >= 0)
		staff->StopSeparateAnimation(animation);
}

void ACommonBuildingComponent::StaffAnimStopCower()
{
	const int animation = GetCommonData()->GetStaffAnimPlayCower();
	ASeparateAnimation* staff = GetStaffAnim();
	if (staff && animation >= 0)
		staff->StopSeparateAnimation(animation);
}

// Accessors

AAccessorTable* ACommonBuildingComponent::GetAccessorTable()
{
	return &sm_oAccessorTable;
}

void ACommonBuildingComponent::GetHealth(PPropertyValue& value)
{
	value = m_iHealth;
}

void ACommonBuildingComponent::GetCapacity(PPropertyValue& value)
{
	value = std::as_const(*this).GetCapacity();
}

void ACommonBuildingComponent::GetPopulation(PPropertyValue& value)
{
	value = m_iPopulation;
}

void ACommonBuildingComponent::GetAvIncSat(PPropertyValue& value)
{
	value = m_fAvIncSat;
}

void ACommonBuildingComponent::GetCleanNowRequest(PPropertyValue& value)
{
	value = IsCleanNowRequested();
}

void ACommonBuildingComponent::GetCleanPriority(PPropertyValue& value)
{
	value = m_fCleanPriority;
}

void ACommonBuildingComponent::GetCleanliness(PPropertyValue& value)
{
	value = m_fCleanliness;
}

void ACommonBuildingComponent::GetTotalThroughput(PPropertyValue& value)
{
	value = m_iTotalThroughput;
}

void ACommonBuildingComponent::GetNewMonthThroughput(PPropertyValue& value)
{
	value = m_iNewMonthThroughput;
}

void ACommonBuildingComponent::GetLastMonthThroughput(PPropertyValue& value)
{
	value = m_iLastMonthThroughput;
}

void ACommonBuildingComponent::GetTotalProfit(PPropertyValue& value)
{
	value = m_iTotalProfit;
}

void ACommonBuildingComponent::GetNewMonthProfit(PPropertyValue& value)
{
	value = m_iNewMonthProfit;
}

void ACommonBuildingComponent::GetLastMonthProfit(PPropertyValue& value)
{
	value = m_iLastMonthProfit;
}

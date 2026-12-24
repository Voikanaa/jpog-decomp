#include "game/TestParkManagers.h"

#include "game/AHeadOfficeGameEventDialog.h"
#include "game/AVisitorCommentData.h"
#include "game/TestVisitors.h"

#include <cstring>

using jpog::test::g_aEvents;

AParkEventSystem* AParkEventSystem::GetParkEventSystem()
{
	return AParkManager::GetParkEventSystem();
}

void AParkEventSystem::AddEvent(int event, bool, unsigned int, float)
{
	g_aEvents.push_back(event);
}

void AParkEventSystem::AddEvent(int event, const PPropertyValue&, bool, unsigned int, float)
{
	g_aEvents.push_back(event);
}

void AParkEventSystem::AddEvent(int event, const PPropertyValue&, const PPropertyValue&, bool, unsigned int, float)
{
	g_aEvents.push_back(event);
}

void AParkEventSystem::AddEvent(int event, const PPropertyValue&, const PPropertyValue&, const PPropertyValue&, bool,
                                unsigned int, float)
{
	g_aEvents.push_back(event);
}

bool AMissionController::IsWorldBuilderGame()
{
	return true;
}

bool AMissionController::IsMissionSiteB(int) const
{
	return jpog::test::g_bMissionSiteB;
}

bool AMissionController::IsFossilGroundUnlocked(const Toshi::TPCString& ground)
{
	return ground.GetCString() == jpog::test::g_sUnlockedGround.c_str();
}

AParkManager::AParkManager()
    : m_bIsDrawCollisionBoxesEnabled(false), m_bIsTimeCritical(false), m_fGameTimeScale(1.0f),
      m_fBuildingFlattenHeight(0.0f), m_i30(0), m_eParkState(PARK_CLOSED), m_pFloatHudElement(nullptr),
      m_bPlayedOpenMovie(false), m_bIsNewGame(false), m_b86(false), m_bSaveAsMission(false),
      m_bRecievedVisitorFatalityWarning(false), m_oParkStateEvent(this)
{
}

AParkManager::~AParkManager() = default;

ARangerControllerList* AParkManager::GetRangerControllerList()
{
	return &jpog::test::g_oRangers;
}

ACleanerControllerList* AParkManager::GetCleanerControllerList()
{
	return &jpog::test::g_oCleaners;
}

bool AParkManager::ToggleParkOpenClosed()
{
	++jpog::test::g_iParkToggles;
	return true;
}

int AActualStaffControllerList::NumUnclaimedTargets() const
{
	return m_iTotalNumStaff + 1;
}

float ARoadNetwork::GetRoadDensityScore()
{
	return jpog::test::g_fRoadDensity;
}

int ARoadNetwork::GetBinRoadAddonIndex()
{
	return 0;
}

ARoadAddonType* ARoadNetwork::GetRoadAddonType(int)
{
	static ARoadAddonType s_oBins;
	return &s_oBins;
}

AUnitFactoryUnitType* ARoadAddonType::GetUnitFactoryType()
{
	return jpog::test::g_pBinType;
}

void AHeadOfficeGameEventDialog::FadeInEvent(EventType type)
{
	jpog::test::g_aEventDialogs.push_back(type);
}

AVisitorTypeInfo& AVisitorInterface::GetVisitorTypeInfo()
{
	return static_cast<TestVisitor*>(this)->m_oType;
}

float AVisitorInterface::GetShortTimeInParkModifier()
{
	return static_cast<TestVisitor*>(this)->m_fShortTime;
}

bool AVisitorInterface::IsInPanicState()
{
	return static_cast<TestVisitor*>(this)->m_bIsPanicking;
}

const AVisitorCommentData& AVisitorInterface::GetCommentDataForIndex(int index)
{
	static AVisitorCommentData s_oData;
	s_oData.m_iText = index == 1 ? 0x30C4 : 0x1000 + index; // the second is not shown
	return s_oData;
}

float AVisitorInterface::GetGuestbookWeightForIndex(int index)
{
	const char* weights = jpog::test::g_szThoughtWeights;
	return index < static_cast<int>(std::strlen(weights)) ? static_cast<float>(weights[index] - '0') : 0.0f;
}

ACommonBuildingComponent* AUnitBuilding::GetCommonBuildingComponent()
{
	return &static_cast<TestBuilding*>(this)->m_oComponent;
}

float AUnitBuilding::GetHealthRatio()
{
	return static_cast<TestBuilding*>(this)->m_fHealth;
}

bool AUnitBuilding::IsPerfectHealth()
{
	return GetHealthRatio() == 1.0f;
}

void AUnitBuilding::SendDamageReminderEvent()
{
	++static_cast<TestBuilding*>(this)->m_iReminders;
}

int ACommonBuildingComponent::GetPopulation() const
{
	return static_cast<const TestBuilding::Component*>(this)->m_iPopulation;
}

int ACommonBuildingComponent::GetCapacity() const
{
	return static_cast<const TestBuilding::Component*>(this)->m_iCapacity;
}

void AParkEntranceComponent::UpdateParkState(AParkManager::ParkState state)
{
	static_cast<TestEntrance*>(this)->m_iParkState = state;
}

void AParkEntranceComponent::InitiateArrival(unsigned int visitors, unsigned int entryFee)
{
	TestEntrance* entrance = static_cast<TestEntrance*>(this);
	entrance->m_aArrivals.push_back(visitors);
	entrance->m_uiEntryFee = entryFee;
}

bool AParkEntranceComponent::IsArrivalInProgress() const
{
	return !static_cast<const TestEntrance*>(this)->m_bIsFree;
}

bool AParkEntranceComponent::FreeForArrival() const
{
	return static_cast<const TestEntrance*>(this)->m_bIsFree;
}

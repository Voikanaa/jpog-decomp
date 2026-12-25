#include "game/TestParkManagers.h"

#include "game/AHeadOfficeGameEventDialog.h"
#include "game/TestVisitors.h"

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

void AParkEventSystem::AddUnitEvent(int event, Toshi::TManagedPtr<AUnitProxy>)
{
	g_aEvents.push_back(event);
}

AParkEventInfo* AParkEventSystem::GetParkEventInfo(int)
{
	static AParkEventInfo s_oInfo{};
	return &s_oInfo;
}

void AActualStaffControllerList::RemoveServiceTarget(AUnit* unit)
{
	std::erase(jpog::test::g_aToClean, unit);
}

AServiceTarget* AActualStaffControllerList::UpdateServiceTarget(AUnit* unit, AServiceTarget::TargetType)
{
	RemoveServiceTarget(unit);
	jpog::test::g_aToClean.push_back(unit);
	return nullptr;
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

AWeatherManager::WEATHERTYPE AWeatherManager::GetCurrentWeather()
{
	return jpog::test::g_eWeather;
}

// "palm" is a group, any other name a tree.
ATreeManager::TREEGROUP ATreeManager::GetTreeGroupEnum(const Toshi::TCString& name)
{
	return name == "palm" ? static_cast<TREEGROUP>(0) : TREEGROUP_NONE;
}

ATreeManager::ATreeNode* ATreeManager::CreateTreeNodeFromGroup(TREEGROUP, unsigned int, const Toshi::TVector3&)
{
	jpog::test::g_aTrees.push_back("group");
	return new ATreeNode;
}

ATreeManager::ATreeNode* ATreeManager::CreateTreeNodeByTreeName(const Toshi::TCString& name, const Toshi::TVector3&)
{
	jpog::test::g_aTrees.push_back(name.GetString(0));
	return new ATreeNode;
}

void ATreeManager::AddBuildingTrees(Toshi::TQList<ATreeNode>&)
{
	++jpog::test::g_iBuildingsWithTrees;
}

void ATreeManager::RemoveBuildingTrees(Toshi::TQList<ATreeNode>&)
{
	--jpog::test::g_iBuildingsWithTrees;
}

const Toshi::TQuaternion& AWeatherManager::GetWindObjectFacing()
{
	return jpog::test::g_oWindFacing;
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

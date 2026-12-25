#include "game/TestParkManagers.h"

#include "game/ASteer.h"
#include "game/AUnit.h"
#include "game/TestVisitors.h"
#include "game/UnitLink.h"
#include "simjpterrain/ASimJPTerrain.h"

#include <doctest/doctest.h>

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

bool AMissionController::EndCurrentMission()
{
	jpog::test::g_bMissionRunning = false;
	return true;
}

int AMissionController::GetObjectiveCount() const
{
	return static_cast<int>(jpog::test::g_aObjectives.size());
}

bool AMissionController::IsObjectiveComplete(int objective) const
{
	return jpog::test::g_aObjectives[objective].isComplete;
}

Toshi::TLString AMissionController::GetObjectiveName(int objective)
{
	return Toshi::TSystem::GetLocale()->GetTemporary(Toshi::TWString(jpog::test::g_aObjectives[objective].name));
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
      m_iSirenChannel(-1), m_bPlayedOpenMovie(false), m_bIsNewGame(false), m_b86(false), m_bSaveAsMission(false),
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

AActualStaffControllerList* AParkManager::GetStaffControllerList(int index)
{
	AActualStaffControllerList* const lists[] = {&jpog::test::g_oCleaners, &jpog::test::g_oRangers,
	                                             &jpog::test::g_oVets};
	return lists[index];
}

void AParkManager::FillAccessorCollection(AAccessorCollection& collection)
{
	if (jpog::test::g_fillParkAccessors)
		jpog::test::g_fillParkAccessors(collection);
}

void AParkManager::Pause(bool isSet)
{
	jpog::test::g_iPauses += isSet ? 1 : -1;
}

AWeatherManager::WEATHERTYPE AWeatherManager::GetCurrentWeather()
{
	return jpog::test::g_eWeather;
}

void AWeatherManager::GetLightAmbientStructures(WEATHERTYPE, Toshi::TVector3& colour)
{
	colour = Toshi::TVector3(0.25f, 0.5f, 0.75f);
}

float AWeatherManager::GetCurrentTemperature()
{
	return 20.0f;
}

float AWeatherManager::GetWindMagAtPos(float, float)
{
	return jpog::test::g_fWind;
}

Toshi::TEmitter<AWeatherManager, AWeatherManager::AWeatherChangedEvent>& AWeatherManager::GetWeatherChangeEmitter()
{
	static Toshi::TEmitter<AWeatherManager, AWeatherChangedEvent> emitter(nullptr);
	return emitter;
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

void jpog::FadeInHeadOfficeEvent(int type)
{
	jpog::test::g_aEventDialogs.push_back(type);
}

namespace
{

// The trees in the region that ATreeManager::GetType1PointInRegion was asked for last.
std::vector<Toshi::TVector3> g_aFoundTrees;

} // namespace

bool ATreeManager::GetType1PointInRegion(int left, int top, int right, int bottom, Toshi::TVector3& position)
{
	g_aFoundTrees.clear();
	for (const Toshi::TVector3& tree : jpog::test::g_aGrownTrees)
		if (tree.x >= static_cast<float>(left) && tree.x <= static_cast<float>(right) &&
		    tree.z >= static_cast<float>(top) && tree.z <= static_cast<float>(bottom))
			g_aFoundTrees.push_back(tree);
	return GetNextType1PointInRegion(position);
}

bool ATreeManager::GetNextType1PointInRegion(Toshi::TVector3& position)
{
	if (g_aFoundTrees.empty())
		return false;
	position = g_aFoundTrees.back();
	g_aFoundTrees.pop_back();
	return true;
}

void ATreeManager::ApplyAnimation(unsigned int, unsigned int, TREEANIMATIONTYPE, float strength, const Toshi::TVector3&,
                                  const Toshi::TVector3&, float)
{
	jpog::test::g_aShakenTrees.push_back(strength);
}

void ATreeManager::PlaceTrees(unsigned int x, unsigned int z, TREETYPE type)
{
	jpog::test::g_aTreeChanges.push_back({x, z, type == TREETYPE_PALEO ? "paleo" : "modern"});
	AParkManager::GetTerrain()->SetUIFlags(
	    x, z, type == TREETYPE_PALEO ? ASimJPTerrain::s_uiPaleoTree : ASimJPTerrain::s_uiModernTree);
}

void ATreeManager::RemoveTrees(unsigned int x, unsigned int z)
{
	jpog::test::g_aTreeChanges.push_back({x, z, "remove"});
	AParkManager::GetTerrain()->SetUIFlags(x, z, 0);
}

void ATreeManager::SetInvalidColour(unsigned int x, unsigned int z)
{
	jpog::test::g_aTreeChanges.push_back({x, z, "red"});
}

void ATreeManager::ResetInvalidColour()
{
	jpog::test::g_aTreeChanges.push_back({0, 0, "not red"});
}

void ATreeManager::ResetCacheRegion(unsigned int, unsigned int, unsigned int, unsigned int, bool)
{
}

void AVisSafariComponent::SwitchOffUserControlledState()
{
	jpog::test::g_apSwitchedOff.push_back(this);
}

Toshi::TManagedPtr<AUnitProxy> AVisSafariComponent::GetSafariJeep()
{
	return jpog::GetUnitProxy(*jpog::test::g_pSafariJeep);
}

signed char ALensFlareGroupParticles::Add(int type, const Toshi::TVector3& position, float angle)
{
	jpog::test::g_aFlares.push_back({type, position, angle, false});
	return static_cast<signed char>(jpog::test::g_aFlares.size() - 1);
}

void ALensFlareGroupParticles::Remove(int type, signed char number)
{
	if (number < 0)
		return;
	jpog::test::Flare& flare = jpog::test::g_aFlares[static_cast<std::size_t>(number)];
	CHECK(flare.iType == type);
	flare.bIsRemoved = true;
}

class AElectricFenceParticles
{
};

AElectricFenceParticles* jpog::CreateElectricFence(const Toshi::TVector3&, int, bool)
{
	++test::g_iElectricFences;
	return new AElectricFenceParticles;
}

void jpog::StopElectricFence(AElectricFenceParticles* particles)
{
	--test::g_iElectricFences;
	delete particles;
}

void AMinimap::Refresh(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom)
{
	jpog::test::g_aRefreshed.push_back({left, top, right, bottom});
}

void ATreeManager::CalcSteepness(unsigned int, unsigned int)
{
	++jpog::test::g_iSteepnessUpdates;
}

void AWeatherManager::SetAestheticsPaused(bool)
{
}

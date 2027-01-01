#pragma once

// The parts of the park that are not reimplemented yet, for the tests: they remember what the game code asks of them.

#include "game/AAmbientSoundManager.h"
#include "game/ACleanerControllerList.h"
#include "game/ACorporateInfo.h"
#include "game/ADinoVetControllerList.h"
#include "game/AEnvironmentManager.h"
#include "game/AFossilHuntManager.h"
#include "game/ALensFlareGroupParticles.h"
#include "game/AMissionController.h"
#include "game/AParkEventSystem.h"
#include "game/AParkInfo.h"
#include "game/AParkManager.h"
#include "game/AParkStatistics.h"
#include "game/AParkTime.h"
#include "game/APhotoAlbum.h"
#include "game/APlayerInfo.h"
#include "game/ARangerControllerList.h"
#include "game/AResearchManager.h"
#include "game/ARoadNetwork.h"
#include "game/ASafariNetworkManager.h"
#include "game/ASteerInteraction.h"
#include "game/ATerrainSelection.h"
#include "game/ATreeManager.h"
#include "game/AUnitSelection.h"
#include "game/AVisSafariComponent.h"
#include "game/AWallManager.h"
#include "game/AWeatherManager.h"
#include "game/TestVibrations.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/kernel/math/TVector4.h"

#include <functional>
#include <string>
#include <vector>

namespace jpog::test
{

inline std::vector<int> g_aEvents; // the numbers of the park's messages
constexpr int EVENT_TORNADO_POPUP = -1;
inline int g_iPauses = 0; // how often the park was paused and not continued yet
inline std::function<void(AAccessorCollection&)> g_fillParkAccessors; // the values that dialogs show
inline bool g_bMissionSiteB = false;
struct Objective
{
	const char* name;
	bool isComplete;
};
inline std::vector<Objective> g_aObjectives; // of the mission
inline std::string g_sUnlockedGround;        // by the mission
struct TestMission
{
	std::string name;
	unsigned int flags; // AMissionController::MissionFlag
	std::string preview = "";
};
inline std::vector<TestMission> g_aMissions; // all of them; the description is the name with "About " before it
inline int g_iChosenMission = -1;            // by AMissionController::SetCurrentMission

inline std::vector<int> g_aEventDialogs; // the messages of the head office
inline AWeatherManager::WEATHERTYPE g_eWeather = AWeatherManager::WEATHER_NORMAL;
inline float g_fWind = 0.0f;
inline Toshi::TVector3 g_vTornado;
inline std::vector<Toshi::TVector2> g_aLightning; // where it has struck
inline Toshi::TQuaternion g_oWindFacing;
inline std::vector<std::string> g_aTrees;          // that buildings have asked for, "group" or a name
inline std::vector<Toshi::TVector3> g_aGrownTrees; // those that stand in the park
// What was done to trees: "paleo" or "modern" for planted ones, "remove", "red", "not red".
struct TestTreeChange
{
	unsigned int x;
	unsigned int z;
	std::string change;
};
inline std::vector<TestTreeChange> g_aTreeChanges;
inline std::vector<float> g_aShakenTrees; // how strongly units have moved trees
struct TreeDensity
{
	int change;
	bool isShown;
	bool operator==(const TreeDensity&) const = default;
};
inline std::vector<TreeDensity> g_aTreeDensities; // the changes in the whole park
inline float g_fButterflies = -1.0f;
inline int g_iAmbientWeather = -1; // what the park's surroundings sound like
inline int g_iExcrements = 0;      // those that the environment knows
inline int g_iVisibleTrees = 0;
inline int g_iBuildingsWithTrees = 0;
inline int g_iElectricFences = 0; // those that have sparks
// The regions that the minimap had to draw again, and how often the trees had to look at a section.
struct Region
{
	unsigned int left, top, right, bottom;
	bool operator==(const Region&) const = default;
};
inline std::vector<Region> g_aRefreshed;
inline int g_iSteepnessUpdates = 0;

struct TerrainSelectionAccess
{
	static void AddFreeFootPrints(ATerrainSelection& selection, int count)
	{
		while (count-- > 0)
			selection.m_oFreeFootPrints.PushFront(new FootPrint);
	}
	static std::vector<Toshi::TVector2> GetFootPrints(const ATerrainSelection& selection)
	{
		std::vector<Toshi::TVector2> places;
		const auto& footPrints = selection.m_oFootPrints;
		for (auto it = footPrints.Begin(); it != footPrints.End(); ++it)
			places.emplace_back(it->usX, it->usZ);
		return places;
	}
};

template <class List> class TestControllers : public List
{
public:
	void Set(int controllers, int staff)
	{
		this->m_iNumControllers = controllers;
		this->m_iTotalNumStaff = staff;
	}
	void Clear()
	{
		Set(0, 0);
		this->m_oTargets.DeleteAll();
	}
	Toshi::TNodeList<AServiceTarget>& GetTargets() { return this->m_oTargets; }
};
inline TestControllers<ARangerControllerList> g_oRangers;
inline TestControllers<ACleanerControllerList> g_oCleaners;
inline TestControllers<ADinoVetControllerList> g_oVets;

// Sets the park's managers, and removes them again.
struct ParkManagerAccess
{
	ParkManagerAccess()
	{
		g_aEvents.clear();
		g_aEventDialogs.clear();
		g_aTrees.clear();
		g_iBuildingsWithTrees = 0;
		g_eWeather = AWeatherManager::WEATHER_NORMAL;
		g_fWind = 0.0f;
		AParkManager::s_pThisObject = &manager;
		AParkManager::m_pRoadNetwork = &roads;
		g_bMissionSiteB = false;
		g_sUnlockedGround.clear();
		g_aMissions.clear();
		g_iChosenMission = -1;
		AParkManager::m_pSafariNetworkManager = &safaris;
		AParkManager::m_pSteerInteractionManager = &interactions;
		AParkManager::m_pTerrainSelection = &selection;
		AParkManager::m_pWeatherManager = &weather;
		AParkManager::m_pTreeManager = &trees;
		AParkManager::m_pAmbSoundManager = &ambientSounds;
		AParkManager::m_pEnvironManager = &environment;
		AParkManager::m_pPhotoAlbum = &album;
		AParkManager::m_pUnitSelection = &unitSelection;
		g_aRefreshed.clear();
		g_iSteepnessUpdates = 0;
		TerrainSelectionAccess::AddFreeFootPrints(selection, 128);
		for (int type = 0; type < ALensFlareGroupParticles::NUM_TYPES; ++type)
			ALensFlareGroupParticles::SetLight(type, Toshi::TVector3::VEC_ZERO);
		flares.Initialize();
		g_iElectricFences = 0;
		g_iExcrements = 0;
		AParkManager::m_pGroupLensFlares = &flares;
		AParkManager::m_pParkTime = &time;
		AParkManager::m_pParkStats = &statistics;
		AParkManager::m_pParkEventSystem = &events;
		AParkManager::m_pPlayerInfo = &player;
		AParkManager::m_pCorporateInfo = &corporate;
		AParkManager::m_pResearchManager = &research;
		AParkManager::m_pParkInfo = &info;
		AMissionController::s_pInstance = &missions;
	}
	// Before the unit manager goes, as they refer to units.
	static void ForgetUnits()
	{
		g_oRangers.Clear();
		g_oCleaners.Clear();
		g_oVets.Clear();
		if (AUnitSelection* selection = AParkManager::GetUnitSelection())
		{
			selection->SetSelectedUnit(nullptr);
			selection->SetTargetedUnit(nullptr);
		}
	}
	~ParkManagerAccess()
	{
		ForgetUnits();
		AParkManager::s_pThisObject = nullptr;
		AParkManager::m_pRoadNetwork = nullptr;
		AParkManager::m_pSafariNetworkManager = nullptr;
		AParkManager::m_pSteerInteractionManager = nullptr;
		AParkManager::m_pTerrainSelection = nullptr;
		AParkManager::m_pWeatherManager = nullptr;
		AParkManager::m_pTreeManager = nullptr;
		AParkManager::m_pAmbSoundManager = nullptr;
		AParkManager::m_pEnvironManager = nullptr;
		AParkManager::m_pPhotoAlbum = nullptr;
		AParkManager::m_pUnitSelection = nullptr;
		AParkManager::m_pWallManager = nullptr;
		AParkManager::m_pGroupLensFlares = nullptr;
		AParkManager::m_pParkTime = nullptr;
		AParkManager::m_pParkStats = nullptr;
		AParkManager::m_pParkEventSystem = nullptr;
		AParkManager::m_pPlayerInfo = nullptr;
		AParkManager::m_pCorporateInfo = nullptr;
		AParkManager::m_pResearchManager = nullptr;
		AParkManager::m_pFossilHuntManager = nullptr;
		AParkManager::m_pParkInfo = nullptr;
		AMissionController::s_pInstance = nullptr;
		AParkManager::m_pDNAManager = nullptr;
	}
	ParkManagerAccess(const ParkManagerAccess&) = delete;
	ParkManagerAccess& operator=(const ParkManagerAccess&) = delete;

	static void SetDNAManager(ADNAManager* manager) { AParkManager::m_pDNAManager = manager; }
	static void SetMiniGameController(AMiniGameController* games) { AParkManager::m_pMiniGameController = games; }
	static void SetScriptMoveManager(AScriptMoveManager* moves) { AParkManager::m_pScriptMoveManager = moves; }
	static void SetTriggerManager(ATriggerManager* triggers) { AParkManager::m_pTriggerManager = triggers; }
	static void SetFossilHuntManager(AFossilHuntManager* manager) { AParkManager::m_pFossilHuntManager = manager; }

	static void SetTreeManager(ATreeManager* trees) { AParkManager::m_pTreeManager = trees; }
	static void SetWeatherManager(AWeatherManager* weathers) { AParkManager::m_pWeatherManager = weathers; }
	static void SetRoadNetwork(ARoadNetwork* network) { AParkManager::m_pRoadNetwork = network; }
	static void SetSteerManager(ASteerManager* manager) { AParkManager::m_pSteerManager = manager; }
	static void SetBuildingAnimSys(ABuildingAnimationSystem* system) { AParkManager::m_pBuildingAnimSys = system; }
	static void SetWallManager(AWallManager* walls) { AParkManager::m_pWallManager = walls; }
	static void SetTerrain(ASimJPTerrain* terrain) { AParkManager::m_pSimJPTerrain = terrain; }
	static void SetSecurityManager(ASecurityManager* security) { AParkManager::m_pSecurityManager = security; }

	void SetParkState(AParkManager::ParkState state) { manager.m_eParkState = state; }
	void SetFlattenHeight(float height) { manager.m_fBuildingFlattenHeight = height; }
	static void SetTerrainSelection(ATerrainSelection* terrainSelection)
	{
		AParkManager::m_pTerrainSelection = terrainSelection;
	}

	bool PlaceRoads() { return manager.DebugPlaceRoads(); }
	bool PlaceFences() { return manager.DebugPlaceFences(); }
	bool SaveTerrain(ASaveData& data) { return manager.SerialiseTerrain(data); }
	bool LoadTerrain(ASaveData& data) { return manager.DeserialiseTerrain(data); }

	AParkManager manager;
	APhotoAlbum album;
	ARoadNetwork roads;
	ASafariNetworkManager safaris;
	ALensFlareGroupParticles flares;
	ASteerInteractionManager interactions;
	ATerrainSelection selection;
	AWeatherManager weather;
	ATreeManager trees;
	AAmbientSoundManager ambientSounds;
	AEnvironmentManager environment;
	AUnitSelection unitSelection;
	AParkTime time;
	AParkStatistics statistics;
	AParkEventSystem events;
	APlayerInfo player;
	ACorporateInfo corporate;
	AResearchManager research;
	AParkInfo info;
	AMissionController missions;
	TestVibrationManager vibrations;
};

} // namespace jpog::test

#pragma once

// The parts of the park that are not reimplemented yet, for the tests: they remember what the game code asks of them.

#include "game/ACleanerControllerList.h"
#include "game/ACorporateInfo.h"
#include "game/ADinoVetControllerList.h"
#include "game/AFossilHuntManager.h"
#include "game/ALensFlareGroupParticles.h"
#include "game/AMissionController.h"
#include "game/AParkEventSystem.h"
#include "game/AParkInfo.h"
#include "game/AParkManager.h"
#include "game/AParkStatistics.h"
#include "game/AParkTime.h"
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
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/kernel/math/TVector4.h"

#include <string>
#include <vector>

namespace jpog::test
{

inline std::vector<int> g_aEvents; // the numbers of the park's messages
inline bool g_bMissionSiteB = false;
inline std::string g_sUnlockedGround; // by the mission

inline std::vector<int> g_aEventDialogs; // the messages of the head office
inline int g_iParkToggles = 0;
inline AWeatherManager::WEATHERTYPE g_eWeather = AWeatherManager::WEATHER_NORMAL;
inline float g_fWind = 0.0f;
inline Toshi::TQuaternion g_oWindFacing;
inline std::vector<std::string> g_aTrees;          // that buildings have asked for, "group" or a name
inline std::vector<Toshi::TVector3> g_aGrownTrees; // those that stand in the park
inline std::vector<float> g_aShakenTrees;          // how strongly units have moved trees
inline int g_iBuildingsWithTrees = 0;
inline AUnit* g_pSelectedUnit = nullptr;
struct Flare
{
	int iType;
	Toshi::TVector3 vPosition;
	float fAngle;
	bool bIsRemoved;
};
inline std::vector<Flare> g_aFlares;               // of ALensFlareGroupParticles, by number
inline int g_iElectricFences = 0;                  // those that have sparks
inline std::vector<Toshi::TVector2> g_aFootPrints; // of ATerrainSelection
inline std::vector<const AVisSafariComponent*> g_apSwitchedOff;
inline AUnit* g_pSafariJeep = nullptr;
inline Toshi::TVector4 g_oFeelerPosition; // of the vibrations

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
		g_iParkToggles = 0;
		g_aTrees.clear();
		g_iBuildingsWithTrees = 0;
		g_eWeather = AWeatherManager::WEATHER_NORMAL;
		g_fWind = 0.0f;
		AParkManager::s_pThisObject = &manager;
		AParkManager::m_pRoadNetwork = &roads;
		g_bMissionSiteB = false;
		g_sUnlockedGround.clear();
		AParkManager::m_pSafariNetworkManager = &safaris;
		AParkManager::m_pSteerInteractionManager = &interactions;
		AParkManager::m_pTerrainSelection = &selection;
		AParkManager::m_pWeatherManager = &weather;
		AParkManager::m_pTreeManager = &trees;
		g_pSelectedUnit = nullptr;
		AParkManager::m_pUnitSelection = &unitSelection;
		g_aFootPrints.clear();
		g_apSwitchedOff.clear();
		g_aFlares.clear();
		g_iElectricFences = 0;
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
	static void ClearStaffLists()
	{
		g_oRangers.Clear();
		g_oCleaners.Clear();
		g_oVets.Clear();
	}
	~ParkManagerAccess()
	{
		ClearStaffLists();
		AParkManager::s_pThisObject = nullptr;
		AParkManager::m_pRoadNetwork = nullptr;
		AParkManager::m_pSafariNetworkManager = nullptr;
		AParkManager::m_pSteerInteractionManager = nullptr;
		AParkManager::m_pTerrainSelection = nullptr;
		AParkManager::m_pWeatherManager = nullptr;
		AParkManager::m_pTreeManager = nullptr;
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
	static void SetFossilHuntManager(AFossilHuntManager* manager) { AParkManager::m_pFossilHuntManager = manager; }

	static void SetRoadNetwork(ARoadNetwork* network) { AParkManager::m_pRoadNetwork = network; }
	static void SetSteerManager(ASteerManager* manager) { AParkManager::m_pSteerManager = manager; }
	static void SetBuildingAnimSys(ABuildingAnimationSystem* system) { AParkManager::m_pBuildingAnimSys = system; }
	static void SetWallManager(AWallManager* walls) { AParkManager::m_pWallManager = walls; }
	static void SetTerrain(ASimJPTerrain* terrain) { AParkManager::m_pSimJPTerrain = terrain; }

	void SetParkState(AParkManager::ParkState state) { manager.m_eParkState = state; }

	AParkManager manager;
	ARoadNetwork roads;
	ASafariNetworkManager safaris;
	ALensFlareGroupParticles flares;
	ASteerInteractionManager interactions;
	ATerrainSelection selection;
	AWeatherManager weather;
	ATreeManager trees;
	AUnitSelection unitSelection;
	AParkTime time;
	AParkStatistics statistics;
	AParkEventSystem events;
	APlayerInfo player;
	ACorporateInfo corporate;
	AResearchManager research;
	AParkInfo info;
	AMissionController missions;
};

} // namespace jpog::test

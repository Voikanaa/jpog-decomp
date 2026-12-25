#pragma once

// The parts of the park that are not reimplemented yet, for the tests: they remember what the game code asks of them.

#include "game/AActualStaffControllerList.h"
#include "game/ACorporateInfo.h"
#include "game/AFossilHuntManager.h"
#include "game/AMissionController.h"
#include "game/AParkEventSystem.h"
#include "game/AParkInfo.h"
#include "game/AParkManager.h"
#include "game/AParkStatistics.h"
#include "game/AParkTime.h"
#include "game/APlayerInfo.h"
#include "game/AResearchManager.h"
#include "game/ARoadNetwork.h"
#include "game/ATreeManager.h"
#include "game/AWeatherManager.h"
#include "toshi/kernel/math/TQuaternion.h"

#include <string>
#include <vector>

namespace jpog::test
{

inline std::vector<int> g_aEvents; // the numbers of the park's messages
inline bool g_bMissionSiteB = false;
inline std::string g_sUnlockedGround; // by the mission

inline std::vector<int> g_aEventDialogs; // the messages of the head office
inline int g_iParkToggles = 0;
inline float g_fRoadDensity = 0.0f;
inline AWeatherManager::WEATHERTYPE g_eWeather = AWeatherManager::WEATHER_NORMAL;
inline Toshi::TQuaternion g_oWindFacing;
inline AUnitFactoryUnitType* g_pBinType = nullptr;
inline std::vector<std::string> g_aTrees; // that buildings have asked for, "group" or a name
inline int g_iBuildingsWithTrees = 0;

template <class List> class TestControllers : public List
{
public:
	void Set(int controllers, int staff)
	{
		this->m_iNumControllers = controllers;
		this->m_iTotalNumStaff = staff;
	}
};
inline TestControllers<ARangerControllerList> g_oRangers;
inline TestControllers<ACleanerControllerList> g_oCleaners;
inline std::vector<AUnit*> g_aToClean; // the staff's targets

// Sets the park's managers, and removes them again.
struct ParkManagerAccess
{
	ParkManagerAccess()
	{
		g_aEvents.clear();
		g_aEventDialogs.clear();
		g_iParkToggles = 0;
		g_aTrees.clear();
		g_aToClean.clear();
		g_iBuildingsWithTrees = 0;
		g_fRoadDensity = 0.0f;
		g_eWeather = AWeatherManager::WEATHER_NORMAL;
		g_oRangers.Set(0, 0);
		g_oCleaners.Set(0, 0);
		AParkManager::s_pThisObject = &manager;
		AParkManager::m_pRoadNetwork = &roads;
		g_bMissionSiteB = false;
		g_sUnlockedGround.clear();
		AParkManager::m_pWeatherManager = &weather;
		AParkManager::m_pTreeManager = &trees;
		AParkManager::m_pParkTime = &time;
		AParkManager::m_pParkStats = &statistics;
		AParkManager::m_pParkEventSystem = &events;
		AParkManager::m_pPlayerInfo = &player;
		AParkManager::m_pCorporateInfo = &corporate;
		AParkManager::m_pResearchManager = &research;
		AParkManager::m_pParkInfo = &info;
		AMissionController::s_pInstance = &missions;
	}
	~ParkManagerAccess()
	{
		AParkManager::s_pThisObject = nullptr;
		AParkManager::m_pRoadNetwork = nullptr;
		AParkManager::m_pWeatherManager = nullptr;
		AParkManager::m_pTreeManager = nullptr;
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

	void SetParkState(AParkManager::ParkState state) { manager.m_eParkState = state; }

	AParkManager manager;
	ARoadNetwork roads;
	AWeatherManager weather;
	ATreeManager trees;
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

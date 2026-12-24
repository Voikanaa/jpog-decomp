#pragma once

// The parts of the park that are not reimplemented yet, for the tests: they remember what the game code asks of them.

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

#include <string>
#include <vector>

namespace jpog::test
{

inline std::vector<int> g_aEvents; // the numbers of the park's messages
inline int g_iFinancialQuarters = 0;
inline int g_iParkRating = 0; // half stars
inline bool g_bMissionSiteB = false;
inline std::string g_sUnlockedGround; // by the mission

// Sets the park's managers, and removes them again.
struct ParkManagerAccess
{
	ParkManagerAccess()
	{
		g_aEvents.clear();
		g_iFinancialQuarters = 0;
		g_iParkRating = 0;
		g_bMissionSiteB = false;
		g_sUnlockedGround.clear();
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

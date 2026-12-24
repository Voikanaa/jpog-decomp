#pragma once

// The parts of the park that are not reimplemented yet, for the tests: they remember what the game code asks of them.

#include "game/AFossilHuntManager.h"
#include "game/AParkEventSystem.h"
#include "game/AParkManager.h"
#include "game/AParkStatistics.h"
#include "game/AParkTime.h"
#include "game/APlayerInfo.h"
#include "game/AResearchManager.h"

#include <map>
#include <string>
#include <vector>

namespace jpog::test
{

inline std::vector<int> g_aEvents;         // the numbers of the park's messages
inline std::map<int, float> g_oStatistics; // by StatisticType
inline int g_iMoney = 0;
inline bool g_bDiggingEnabled = true;
inline int g_iResearchUpdates = 0;

// Sets the park's managers, and removes them again.
struct ParkManagerAccess
{
	ParkManagerAccess()
	{
		g_aEvents.clear();
		g_oStatistics.clear();
		g_iMoney = 0;
		g_bDiggingEnabled = true;
		g_iResearchUpdates = 0;
		AParkManager::m_pParkTime = &time;
		AParkManager::m_pParkStats = &statistics;
		AParkManager::m_pParkEventSystem = &events;
		AParkManager::m_pPlayerInfo = &player;
		AParkManager::m_pResearchManager = &research;
		AParkManager::m_pFossilHuntManager = &fossilHunt;
	}
	~ParkManagerAccess()
	{
		AParkManager::m_pParkTime = nullptr;
		AParkManager::m_pParkStats = nullptr;
		AParkManager::m_pParkEventSystem = nullptr;
		AParkManager::m_pPlayerInfo = nullptr;
		AParkManager::m_pResearchManager = nullptr;
		AParkManager::m_pFossilHuntManager = nullptr;
		AParkManager::m_pDNAManager = nullptr;
	}
	ParkManagerAccess(const ParkManagerAccess&) = delete;
	ParkManagerAccess& operator=(const ParkManagerAccess&) = delete;

	static void SetDNAManager(ADNAManager* manager) { AParkManager::m_pDNAManager = manager; }

	AParkTime time;
	AParkStatistics statistics;
	AParkEventSystem events;
	APlayerInfo player;
	AResearchManager research;
	AFossilHuntManager fossilHunt;
};

} // namespace jpog::test

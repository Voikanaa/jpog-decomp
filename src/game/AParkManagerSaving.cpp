// What saved games and missions have of the park.

#include "game/AAwardManager.h"
#include "game/ABuildingAnimationSystem.h"
#include "game/ACleanerControllerList.h"
#include "game/ACorporateInfo.h"
#include "game/ADNAManager.h"
#include "game/AFossilHuntManager.h"
#include "game/AMiniGameController.h"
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
#include "game/ASaveData.h"
#include "game/AScriptMoveManager.h"
#include "game/ASteerManager.h"
#include "game/ATreeManager.h"
#include "game/ATriggerManager.h"
#include "game/AWallManager.h"
#include "game/AWeatherManager.h"
#include "game/ParkState.h"

namespace
{

constexpr const char* TERRAIN_FLAGS = "UIFlags";

// No state: whatever the park gets next is a change.
constexpr auto NO_STATE = static_cast<AParkManager::ParkState>(5);

template <class Part> void Save(ASaveData& data, Part& part)
{
	const char* name = part.GetClass().GetName();
	data.StartSubSection(name);
	part.Serialise(data);
	data.EndSubSection(name);
}

template <class Part> void Load(ASaveData& data, Part& part)
{
	const char* name = part.GetClass().GetName();
	data.StartSubSection(name);
	part.Deserialise(data);
	data.EndSubSection(name);
}

} // namespace

bool AParkManager::Serialise(ASaveData& data)
{
	m_pRoadNetwork->PreSerialise();
	data.StartSubSection(TERRAIN_FLAGS);
	SerialiseTerrain(data);
	data.EndSubSection(TERRAIN_FLAGS);
	data.PutValue("ParkState", static_cast<int>(m_eParkState));
	data.PutValue("PlayedOpenMovie", m_bPlayedOpenMovie);
	data.PutValue("IsNewGame", m_bIsNewGame);
	data.PutValue("NumStaffControllerLists", m_aStaffLists.GetNumElements());
	for (int i = 0; i < 3; ++i)
		Save(data, *m_aStaffLists[i]);
	Save(data, *m_pRoadNetwork);
	Save(data, *m_pParkTime);
	Save(data, *m_pParkInfo);
	Save(data, *m_pPlayerInfo);
	Save(data, *m_pCorporateInfo);
	Save(data, *m_pDNAManager);
	Save(data, *m_pResearchManager);
	Save(data, *m_pAwardManager);
	Save(data, *m_pFossilHuntManager);
	Save(data, *m_pWallManager);
	Save(data, *m_pPhotoAlbum);
	Save(data, *m_pTriggerManager);
	Save(data, *m_pParkEventSystem);
	Save(data, *m_pWeatherManager);
	Save(data, *m_pMiniGameController);
	Save(data, *m_pParkStats);
	Save(data, *m_pScriptMoveManager);
	data.PutValue("m_bRecievedVisitorFatalityWarning", m_bRecievedVisitorFatalityWarning);
	return true;
}

// Older versions have less.
bool AParkManager::Deserialise(ASaveData& data)
{
	const int version = data.GetClassVersionMinor(m_sClass);
	m_pRoadNetwork->DestroyRoads();
	m_pTreeManager->ResetEntireCache();
	m_pBuildingAnimSys->RemoveAllAnims();
	data.StartSubSection(TERRAIN_FLAGS);
	DeserialiseTerrain(data);
	data.EndSubSection(TERRAIN_FLAGS);
	jpog::IncrementLoadingProgress(1.0f);

	int state = 0;
	data.GetValue("ParkState", state);
	m_eParkState = NO_STATE;
	SetParkState(static_cast<ParkState>(state));
	if (version >= 2)
	{
		data.GetValue("PlayedOpenMovie", m_bPlayedOpenMovie);
		data.GetValue("IsNewGame", m_bIsNewGame);
	}
	m_bJustOpened = false;
	m_pSteerManager->Initialise();
	int numLists = 0;
	data.GetValue("NumStaffControllerLists", numLists);
	for (int i = 0; i < 3; ++i)
		Load(data, *m_aStaffLists[i]);
	Load(data, *m_pRoadNetwork);
	Load(data, *m_pParkTime);
	Load(data, *m_pParkInfo);
	Load(data, *m_pPlayerInfo);
	Load(data, *m_pCorporateInfo);
	Load(data, *m_pDNAManager);
	Load(data, *m_pResearchManager);
	Load(data, *m_pAwardManager);
	Load(data, *m_pFossilHuntManager);
	Load(data, *m_pWallManager);
	Load(data, *m_pPhotoAlbum);
	if (version >= 1)
		Load(data, *m_pTriggerManager);
	Load(data, *m_pParkEventSystem);
	if (data.GetClassVersionMajor(AWeatherManager::m_sClass) > 0 &&
	    data.GetClassVersionMinor(AWeatherManager::m_sClass) > 0)
		Load(data, *m_pWeatherManager);
	if (version >= 3)
		Load(data, *m_pMiniGameController);
	if (version >= 4)
		Load(data, *m_pParkStats);
	if (version >= 5)
		Load(data, *m_pScriptMoveManager);
	if (version >= 6)
		data.GetValue("m_bRecievedVisitorFatalityWarning", m_bRecievedVisitorFatalityWarning);
	for (int i = 0; i < m_aStaffLists.GetNumElements(); ++i)
		m_aStaffLists[i]->UpdateAllServiceTargetPriorityModifiers();
	return true;
}

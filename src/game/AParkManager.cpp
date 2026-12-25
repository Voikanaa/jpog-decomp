#include "game/AParkManager.h"

#include "game/AAdvisorSystem.h"
#include "game/AAutosaveManager.h"
#include "game/AParkTime.h"
#include "game/ASecurityManager.h"
#include "game/ASteerInteraction.h"
#include "game/AWeatherManager.h"
#include "simjpterrain/ASimJPTerrain.h"

using Toshi::TEmitter;

const float AParkManager::GAMEYEARS_TO_ACTUALSECONDS = 3600.0f;
const float AParkManager::GAMEMONTHS_TO_ACTUALSECONDS = 300.0f;
const float AParkManager::GAMEWEEKS_TO_ACTUALSECONDS = 75.0f;
const float AParkManager::GAMEDAYS_TO_ACTUALSECONDS = 10.0f;
const float AParkManager::OO_GAMEYEARS_TO_ACTUALSECONDS = 1.0f / 3600.0f;
const float AParkManager::OO_GAMEMONTHS_TO_ACTUALSECONDS = 1.0f / 300.0f;
const float AParkManager::OO_GAMEWEEKS_TO_ACTUALSECONDS = 1.0f / 75.0f;
const float AParkManager::OO_GAMEDAYS_TO_ACTUALSECONDS = 1.0f / 10.0f;
AParkManager::ISLAND_CREATION AParkManager::s_eIslandCreationType{};

AAdvisorSystem* AParkManager::m_pAdvisorSystem = nullptr;
AAmbientSoundManager* AParkManager::m_pAmbSoundManager = nullptr;
AAutosaveManager* AParkManager::m_pAutosaveManager = nullptr;
AAwardManager* AParkManager::m_pAwardManager = nullptr;
ABuildingAnimationSystem* AParkManager::m_pBuildingAnimSys = nullptr;
ACorporateInfo* AParkManager::m_pCorporateInfo = nullptr;
ADNAManager* AParkManager::m_pDNAManager = nullptr;
AEnvironmentManager* AParkManager::m_pEnvironManager = nullptr;
AFossilHuntManager* AParkManager::m_pFossilHuntManager = nullptr;
ALensFlareGroupParticles* AParkManager::m_pGroupLensFlares = nullptr;
AMiniGameController* AParkManager::m_pMiniGameController = nullptr;
AMinimap* AParkManager::m_pMiniMap = nullptr;
AParkEventSystem* AParkManager::m_pParkEventSystem = nullptr;
AParkInfo* AParkManager::m_pParkInfo = nullptr;
AParkStatistics* AParkManager::m_pParkStats = nullptr;
AParkTime* AParkManager::m_pParkTime = nullptr;
APhotoAlbum* AParkManager::m_pPhotoAlbum = nullptr;
APlayerInfo* AParkManager::m_pPlayerInfo = nullptr;
AResearchManager* AParkManager::m_pResearchManager = nullptr;
ARoadNetwork* AParkManager::m_pRoadNetwork = nullptr;
ASafariNetworkManager* AParkManager::m_pSafariNetworkManager = nullptr;
AScriptMoveManager* AParkManager::m_pScriptMoveManager = nullptr;
ASecurityManager* AParkManager::m_pSecurityManager = nullptr;
ASimJPTerrain* AParkManager::m_pSimJPTerrain = nullptr;
ASteerInteractionManager* AParkManager::m_pSteerInteractionManager = nullptr;
ASteerManager* AParkManager::m_pSteerManager = nullptr;
ATerrainSelection* AParkManager::m_pTerrainSelection = nullptr;
ATreeManager* AParkManager::m_pTreeManager = nullptr;
ATriggerManager* AParkManager::m_pTriggerManager = nullptr;
AUnitSelection* AParkManager::m_pUnitSelection = nullptr;
AWallManager* AParkManager::m_pWallManager = nullptr;
AWeatherManager* AParkManager::m_pWeatherManager = nullptr;
AParkManager* AParkManager::s_pThisObject = nullptr;

void AParkManager::SetRecievedVisitorWarning()
{
	m_bRecievedVisitorFatalityWarning = true;
}

bool AParkManager::HasRecievedVisitorWarning()
{
	return m_bRecievedVisitorFatalityWarning;
}

bool AParkManager::SaveAsMission()
{
	return m_bSaveAsMission;
}

TEmitter<AParkManager, AParkManager::ParkStateEvent>& AParkManager::GetParkStateEmitter()
{
	return m_oParkStateEvent;
}

void AParkManager::SetIsNewGame(bool newGame)
{
	m_bIsNewGame = newGame;
}

bool AParkManager::IsNewGame()
{
	return m_bIsNewGame;
}

bool AParkManager::DoesParkManagerExist()
{
	return s_pThisObject != nullptr;
}

AParkManager* AParkManager::GetParkManager()
{
	return s_pThisObject;
}

AParkInfo* AParkManager::GetParkInfo()
{
	return m_pParkInfo;
}

APlayerInfo* AParkManager::GetPlayerInfo()
{
	return m_pPlayerInfo;
}

ACorporateInfo* AParkManager::GetCorporateInfo()
{
	return m_pCorporateInfo;
}

AParkTime* AParkManager::GetParkTime()
{
	return m_pParkTime;
}

bool AParkManager::IsTimeCritical() const
{
	return m_bIsTimeCritical;
}

void AParkManager::SetTimeCritical(bool timeCritical)
{
	m_bIsTimeCritical = timeCritical;
}

bool AParkManager::IsPaused() const
{
	return m_i30 > 0;
}

float AParkManager::GetBuildingFlattenHeight()
{
	return m_fBuildingFlattenHeight;
}

float AParkManager::GetGameTimeScale()
{
	return m_fGameTimeScale;
}

bool AParkManager::IsDrawCollisionBoxesEnabled() const
{
	return m_bIsDrawCollisionBoxesEnabled;
}

void AParkManager::ToggleCollisionBoxes()
{
	m_bIsDrawCollisionBoxesEnabled = !m_bIsDrawCollisionBoxesEnabled;
}

AFloatHudElement* AParkManager::GetFloatHudElement()
{
	return m_pFloatHudElement;
}

ALensFlareGroupParticles* AParkManager::GetGroupFlares()
{
	return m_pGroupLensFlares;
}

AScriptMoveManager* AParkManager::GetScriptMoveManager()
{
	return m_pScriptMoveManager;
}

AMiniGameController* AParkManager::GetMiniGameController()
{
	return m_pMiniGameController;
}

AAmbientSoundManager* AParkManager::GetAmbientSoundManager()
{
	return m_pAmbSoundManager;
}

ATriggerManager* AParkManager::GetTriggerManager()
{
	return m_pTriggerManager;
}

APhotoAlbum* AParkManager::GetPhotoAlbum()
{
	return m_pPhotoAlbum;
}

AEnvironmentManager* AParkManager::GetEnvironmentManager()
{
	return m_pEnvironManager;
}

ASteerInteractionManager* AParkManager::GetSteerInteractionManager()
{
	return m_pSteerInteractionManager;
}

AParkStatistics* AParkManager::GetParkStats()
{
	return m_pParkStats;
}

ASecurityManager* AParkManager::GetSecurityManager()
{
	return m_pSecurityManager;
}

AMinimap* AParkManager::GetMiniMap()
{
	return m_pMiniMap;
}

ASafariNetworkManager* AParkManager::GetSafariNetworkManager()
{
	return m_pSafariNetworkManager;
}

ABuildingAnimationSystem* AParkManager::GetBuildingAnimSys()
{
	return m_pBuildingAnimSys;
}

AFossilHuntManager* AParkManager::GetFossilHuntManager()
{
	return m_pFossilHuntManager;
}

AAwardManager* AParkManager::GetAwardManager()
{
	return m_pAwardManager;
}

AResearchManager* AParkManager::GetResearchManager()
{
	return m_pResearchManager;
}

AParkEventSystem* AParkManager::GetParkEventSystem()
{
	return m_pParkEventSystem;
}

ADNAManager* AParkManager::GetDNAManager()
{
	return m_pDNAManager;
}

AWeatherManager* AParkManager::GetWeatherManager()
{
	return m_pWeatherManager;
}

ATreeManager* AParkManager::GetTreeManager()
{
	return m_pTreeManager;
}

AWallManager* AParkManager::GetWallManager()
{
	return m_pWallManager;
}

ASimJPTerrain* AParkManager::GetTerrain()
{
	return m_pSimJPTerrain;
}

ASteerManager* AParkManager::GetSteerManager()
{
	return m_pSteerManager;
}

ATerrainSelection* AParkManager::GetTerrainSelection()
{
	return m_pTerrainSelection;
}

AUnitSelection* AParkManager::GetUnitSelection()
{
	return m_pUnitSelection;
}

ARoadNetwork* AParkManager::GetRoadNetwork()
{
	return m_pRoadNetwork;
}

void AParkManager::CreateInitialStaff()
{
	return;
}

void AParkManager::CreateDebugIslaNubla()
{
	return;
}

void AParkManager::SetSaveAsMission(bool saveAsMission)
{
	m_bSaveAsMission = saveAsMission;
}

AParkManager::ParkState AParkManager::GetParkState() const
{
	return m_eParkState;
}

bool AParkManager::IsEmergencyMode()
{
	return m_eParkState == PARK_EMERGENCY;
}

void TSTDCALL AParkManager::SafePause(bool isSet)
{
	if (AParkManager* park = GetParkManager())
		park->Pause(isSet);
}

#include "game/AParkManager.h"

#include "game/AAdvisorSystem.h"
#include "game/AAutosaveManager.h"
#include "game/ABlockPath.h"
#include "game/AParkTime.h"
#include "game/ARoadNetwork.h"
#include "game/ASecurityManager.h"
#include "game/ASteer.h"
#include "game/ASteerInteraction.h"
#include "game/ATreeManager.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitHash.h"
#include "game/AUnitManager.h"
#include "game/AWallManager.h"
#include "game/AWeatherManager.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector3.h"

using Toshi::TEmitter;
using Toshi::TVector2;
using Toshi::TVector3;

namespace
{

// What AParkManager::ClearUIFlags removes; our names.
enum ClearFlags : unsigned int
{
	CLEAR_ROADS = 1,
	CLEAR_TREES = 2,
	CLEAR_FENCES = 4,
	CLEAR_BUILDINGS = 8
};

constexpr float BUILDING_SEARCH_RADIUS = 20.0f;
constexpr unsigned int MAX_UNITS = 200;

// Destroys the first building found whose footprint has the place, as if it weren't turned.
void DestroyBuildingAt(const TVector3& place)
{
	AUnitManager& manager = *AUnitManager::GetUnitManager();
	unsigned int count = 0;
	const AProxUnit* units =
	    manager.VicinityHashCompare(place, BUILDING_SEARCH_RADIUS, count, false, MAX_UNITS, true, nullptr);
	for (unsigned int i = 0; i < count; ++i)
	{
		AUnit* unit = units[i].m_pUnit;
		if (unit->IsHashExclude() || !unit->IsBuilding())
			continue;
		const TVector3 position = unit->GetSteer().GetPosition();
		const TVector2& half = static_cast<AUnitBuilding*>(unit)->GetHalfFootPrint();
		if (-half.x + position.x <= place.x && position.x + half.x >= place.x && -half.y + position.z <= place.z &&
		    position.z + half.y >= place.z)
		{
			manager.DestroyUnit(unit);
			return;
		}
	}
}

} // namespace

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

void AParkManager::ClearUIFlags(unsigned int x, unsigned int z, unsigned int types)
{
	const unsigned int content = m_pSimJPTerrain->GetUIFlags(x, z);
	if (content == 0 || content == ASimJPTerrain::s_uiWater)
		return;
	if (content == ASimJPTerrain::s_uiPaleoTree || content == ASimJPTerrain::s_uiModernTree)
	{
		if (types & CLEAR_TREES)
			m_pTreeManager->ApplyAnimation(x, z, ATreeManager::TREEANIMATION_REMOVE, -1.0f, TVector3::VEC_ZERO,
			                               TVector3::VEC_POSZ, 0.0f);
	}
	else if (content == ASimJPTerrain::s_uiFence)
	{
		if (!(types & CLEAR_FENCES))
			return;
		const unsigned int shift = ASimJPTerrain::s_uiTerrainUIShift;
		const unsigned int half = ASimJPTerrain::s_uiTerrainUIBlockSize >> 1;
		AWallUnitNode* post = m_pWallManager->GetPost(((x >> shift) << shift) + half, ((z >> shift) << shift) + half);
		if (post) // the original doesn't check that
			m_pWallManager->DestroyPost(post, true);
	}
	else if (content == ASimJPTerrain::s_uiRoad)
	{
		if (!(types & CLEAR_ROADS))
			return;
		TVector2 position(static_cast<float>(x), static_cast<float>(z));
		ABlockPath::MakePositionValid(position, ABlockPath::sm_uiRoadBlockSize);
		m_pRoadNetwork->RemoveSegmentsOnRoadPoint(position);
	}
	else if (content == ASimJPTerrain::s_uiBuilding || content == ASimJPTerrain::s_uiFreeBuilding ||
	         content >= ASimJPTerrain::s_uiFreeBuildingHighRectBL)
	{
		if (types & CLEAR_BUILDINGS)
			DestroyBuildingAt(TVector3(static_cast<float>(x), -m_fBuildingFlattenHeight, static_cast<float>(z)));
	}
	// Safari points (0x10) do nothing.
}

void AParkManager::ClearUIFlags(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom,
                                unsigned int types)
{
	for (unsigned int z = top; z < bottom; z += ASimJPTerrain::s_uiTerrainUIBlockSize)
		for (unsigned int x = left; x < right; x += ASimJPTerrain::s_uiTerrainUIBlockSize)
			ClearUIFlags(x, z, types);
}

#pragma once

#include "common/layout.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/kernel/containers/TArray.h"

namespace Toshi
{
class TLString;
class TVector3;
} // namespace Toshi

class AAccessorCollection;
class AActualStaffControllerList;
class AAdvisorSystem;
class AAmbientSoundManager;
class AAutosaveManager;
class AAwardManager;
class ABuildingAnimationSystem;
class ACleanerControllerList;
class ACorporateInfo;
class ADinoRampageHudElement;
class ADNAManager;
class AEnvironmentManager;
class AFatalityHudElement;
class AFenceBreakHudElement;
class AFloatHudElement;
class AFossilHuntManager;
class AHelpMessageHudElement;
class ALensFlareGroupParticles;
class AMiniGameController;
class AMinimap;
class AMoneyHudElement;
class AParkEventHudElement;
class AParkEventSystem;
class AParkInfo;
class AParkStatistics;
class AParkStatsHudElement;
class AParkStatusHudElement;
class AParkTime;
class APhotoAlbum;
class APlayerInfo;
class APriceTagHudElement;
class ARangerControllerList;
class AResearchManager;
class ARoadNetwork;
class ASafariNetworkManager;
class ASaveData;
class AScriptMoveManager;
class ASecurityManager;
class ASimJPTerrain;
class ASteerInteractionManager;
class ASteerManager;
class ATerrainSelection;
class ATornadoHudElement;
class ATreeManager;
class ATriggerManager;
class AUnitBuilding;
class AUnitLabelHudElement;
class AUnitSelection;
class AUnitSelectionHudElement;
class AUnitStatsHudElement;
class AWallManager;
class AWeatherManager;

namespace jpog
{
struct ParkParts;
}
namespace jpog::test
{
struct ParkManagerAccess; // tests set the managers that they need
} // namespace jpog::test

// The running park (SimJP.exe): owns the managers of everything in it. Its creation is in
// AParkManagerTask.cpp, its terrain in AParkManagerTerrain.cpp, its saving in AParkManagerSaving.cpp and the
// developers' parks in AParkManagerDebug.cpp.
class AParkManager : public Toshi::TTask
{
public:
	enum ISLAND_CREATION : int;
	enum ParkState : int // our names
	{
		PARK_CLOSED,
		PARK_CLOSING,
		PARK_OPEN,
		PARK_STATE_3,
		PARK_EMERGENCY
	};
	class ParkStateEvent
	{
	public:
		ParkState m_eOldState; // our names
		ParkState m_eNewState;
	};

	AParkManager();
	~AParkManager() override;

	Toshi::TClass& GetClass() const override;

	bool OnCreate() override;
	bool OnUpdate(float value) override;
	void OnActivate() override;
	void OnDeactivate() override;
	void SetRecievedVisitorWarning();
	bool HasRecievedVisitorWarning();
	bool SaveAsMission();
	Toshi::TEmitter<AParkManager, ParkStateEvent>& GetParkStateEmitter();
	void SetIsNewGame(bool newGame);
	bool IsNewGame();
	static bool TSTDCALL DoesParkManagerExist();
	static AParkManager* TSTDCALL GetParkManager();
	static AParkInfo* TSTDCALL GetParkInfo();
	static APlayerInfo* TSTDCALL GetPlayerInfo();
	static ACorporateInfo* TSTDCALL GetCorporateInfo();
	static AParkTime* TSTDCALL GetParkTime();
	bool IsTimeCritical() const;
	void SetTimeCritical(bool timeCritical);
	bool IsPaused() const;
	float GetBuildingFlattenHeight();
	float GetGameTimeScale();
	bool IsDrawCollisionBoxesEnabled() const;
	void ToggleCollisionBoxes();
	AFloatHudElement* GetFloatHudElement();
	static ALensFlareGroupParticles* TSTDCALL GetGroupFlares();
	static AScriptMoveManager* TSTDCALL GetScriptMoveManager();
	static AMiniGameController* TSTDCALL GetMiniGameController();
	static AAmbientSoundManager* TSTDCALL GetAmbientSoundManager();
	static ATriggerManager* TSTDCALL GetTriggerManager();
	static APhotoAlbum* TSTDCALL GetPhotoAlbum();
	static AEnvironmentManager* TSTDCALL GetEnvironmentManager();
	static ASteerInteractionManager* TSTDCALL GetSteerInteractionManager();
	static AParkStatistics* TSTDCALL GetParkStats();
	static ASecurityManager* TSTDCALL GetSecurityManager();
	static AMinimap* TSTDCALL GetMiniMap();
	static ASafariNetworkManager* TSTDCALL GetSafariNetworkManager();
	static ABuildingAnimationSystem* TSTDCALL GetBuildingAnimSys();
	static AFossilHuntManager* TSTDCALL GetFossilHuntManager();
	static AAwardManager* TSTDCALL GetAwardManager();
	static AResearchManager* TSTDCALL GetResearchManager();
	static AParkEventSystem* TSTDCALL GetParkEventSystem();
	static ADNAManager* TSTDCALL GetDNAManager();
	static AWeatherManager* TSTDCALL GetWeatherManager();
	static ATreeManager* TSTDCALL GetTreeManager();
	static AWallManager* TSTDCALL GetWallManager();
	static ASimJPTerrain* TSTDCALL GetTerrain();
	static ASteerManager* TSTDCALL GetSteerManager();
	static ATerrainSelection* TSTDCALL GetTerrainSelection();
	static AUnitSelection* TSTDCALL GetUnitSelection();
	static ARoadNetwork* TSTDCALL GetRoadNetwork();
	void TriggerFenceBreakPopup();
	void TriggerDinoRampagePopup();
	void TriggerTornadoPopup();
	bool SetParkState(ParkState parkState);
	void Pause(bool isSet);
	bool IsEmergencyMode();
	ParkState GetToggleParkOpenClosedState();
	ParkState GetToggleParkEmergencyState();
	Toshi::TLString GetParkStateDescriptionLabel(ParkState parkState);
	Toshi::TLString GetParkStateActionLabel(ParkState parkState);
	// What to ask the player before the park changes, and the name of the change; whether it is possible.
	bool GetToggleParkOpenClosedInfo(Toshi::TLString& heading, Toshi::TLString& question, Toshi::TLString& action);
	bool GetToggleParkEmergencyInfo(Toshi::TLString& heading, Toshi::TLString& question, Toshi::TLString& action);
	// Destroys what stands in a cell of the terrain, or in all cells of a region. The types are 1 for roads, 2 for
	// trees, 4 for fences and 8 for buildings.
	void ClearUIFlags(unsigned int x, unsigned int z, unsigned int types);
	void ClearUIFlags(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom, unsigned int types);
	AUnitBuilding* GetJpiBuilding() const;
	bool Serialise(ASaveData& data);
	bool Deserialise(ASaveData& data);
	void ResetFossilHunt();
	void ResetResearchManager();
	bool DebugPlaceThings(int index);
	void SetSaveAsMission(bool saveAsMission);
	ARangerControllerList* GetRangerControllerList();
	ACleanerControllerList* GetCleanerControllerList();
	AActualStaffControllerList* GetStaffControllerList(int index);
	void FillAccessorCollection(AAccessorCollection& accessorCollection);
	void StopParkEmergencySiren();
	bool ToggleParkEmergencyMode();
	bool ToggleParkOpenClosed();
	static void TSTDCALL SafePause(bool isSet);
	ParkState GetParkState() const;
	static const float GAMEDAYS_TO_ACTUALSECONDS;
	static const float GAMEMONTHS_TO_ACTUALSECONDS;
	static const float GAMEWEEKS_TO_ACTUALSECONDS;
	static const float GAMEYEARS_TO_ACTUALSECONDS;
	static const float OO_GAMEDAYS_TO_ACTUALSECONDS;
	static const float OO_GAMEMONTHS_TO_ACTUALSECONDS;
	static const float OO_GAMEWEEKS_TO_ACTUALSECONDS;
	static const float OO_GAMEYEARS_TO_ACTUALSECONDS;
	static ISLAND_CREATION s_eIslandCreationType;

	static Toshi::TClass m_sClass;

protected:
	void OnDestroy() override;

private:
	bool DebugPlaceBuildings();
	bool DebugPlaceRoads();
	bool DebugPlaceVisitors();
	bool DebugPlaceFences();
	bool DebugPlaceDinosaurs();
	void GenerateTerrain();
	void CreateInitialStructures();
	void CreateInitialRoads();
	void CreateInitialEnclosure();
	void CreateInitialDinosaurs();
	void CreateInitialVisitors();
	void CreateBuilding(const char* text, int index, int index2, int index3, const Toshi::TVector3& position);
	void PlayEmergencyVO();
	bool SerialiseTerrain(ASaveData& data);
	bool DeserialiseTerrain(ASaveData& data);
	void CreateInitialStaff();
	void CreateDebugIsland();
	void CreateDebugIslaNubla();
	friend struct jpog::ParkParts;
	friend struct jpog::test::ParkManagerAccess;

	static AAdvisorSystem* m_pAdvisorSystem;
	static AAmbientSoundManager* m_pAmbSoundManager;
	static AAutosaveManager* m_pAutosaveManager;
	static AAwardManager* m_pAwardManager;
	static ABuildingAnimationSystem* m_pBuildingAnimSys;
	static ACorporateInfo* m_pCorporateInfo;
	static ADNAManager* m_pDNAManager;
	static AEnvironmentManager* m_pEnvironManager;
	static AFossilHuntManager* m_pFossilHuntManager;
	static ALensFlareGroupParticles* m_pGroupLensFlares;
	static AMiniGameController* m_pMiniGameController;
	static AMinimap* m_pMiniMap;
	static AParkEventSystem* m_pParkEventSystem;
	static AParkInfo* m_pParkInfo;
	static AParkStatistics* m_pParkStats;
	static AParkTime* m_pParkTime;
	static APhotoAlbum* m_pPhotoAlbum;
	static APlayerInfo* m_pPlayerInfo;
	static AResearchManager* m_pResearchManager;
	static ARoadNetwork* m_pRoadNetwork;
	static ASafariNetworkManager* m_pSafariNetworkManager;
	static AScriptMoveManager* m_pScriptMoveManager;
	static ASecurityManager* m_pSecurityManager;
	static ASimJPTerrain* m_pSimJPTerrain;
	static ASteerInteractionManager* m_pSteerInteractionManager;
	static ASteerManager* m_pSteerManager;
	static ATerrainSelection* m_pTerrainSelection;
	static ATreeManager* m_pTreeManager;
	static ATriggerManager* m_pTriggerManager;
	static AUnitSelection* m_pUnitSelection;
	static AWallManager* m_pWallManager;
	static AWeatherManager* m_pWeatherManager;
	static AParkManager* s_pThisObject;
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	bool m_bIsDrawCollisionBoxesEnabled;
	bool m_bIsTimeCritical;
	float m_fGameTimeScale;
	float m_fBuildingFlattenHeight;
	int m_iPauseCount;
	ParkState m_eParkState;
	Toshi::TArray<AActualStaffControllerList*> m_aStaffLists; // cleaners, rangers and vets
	// The park's parts of the HUD; the minimap is another one.
	AHelpMessageHudElement* m_pHelpMessages;
	AMoneyHudElement* m_pMoney;
	AParkEventHudElement* m_pParkEvents;
	AUnitSelectionHudElement* m_pSelection;
	AUnitStatsHudElement* m_pUnitStats;
	AParkStatsHudElement* m_pParkStatistics;
	AUnitLabelHudElement* m_pUnitLabel;
	AFatalityHudElement* m_pFatalities;
	APriceTagHudElement* m_pPriceTag;
	AParkStatusHudElement* m_pParkStatus;
	AFloatHudElement* m_pFloatHudElement;
	AFenceBreakHudElement* m_pFenceBreak;
	ADinoRampageHudElement* m_pDinoRampage;
	ATornadoHudElement* m_pTornado;
	int m_iSirenChannel; // of the emergency; -1 for none
	bool m_bPlayedOpenMovie;
	bool m_bIsNewGame;
	bool m_bJustOpened; // for the first time: the player gets a message about it
	bool m_bSaveAsMission;
	bool m_bRecievedVisitorFatalityWarning;
	Toshi::TEmitter<AParkManager, ParkStateEvent> m_oParkStateEvent;
};

JPOG_ASSERT_SIZE(AParkManager, 0x98);

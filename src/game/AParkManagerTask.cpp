// The park as a task: its managers, the parts of the HUD that show it, and what runs in every frame.

#include "game/AAccessor.h"
#include "game/AActiveUnit.h"
#include "game/AAdvisorSystem.h"
#include "game/AAmbientSoundManager.h"
#include "game/AAnimationSystem.h"
#include "game/AAutosaveManager.h"
#include "game/AAwardManager.h"
#include "game/ABuildingAnimationSystem.h"
#include "game/ACleanerControllerList.h"
#include "game/ACorporateInfo.h"
#include "game/ADNAManager.h"
#include "game/ADefaultState.h"
#include "game/ADinoRampageHudElement.h"
#include "game/ADinoVetControllerList.h"
#include "game/AEnvironmentManager.h"
#include "game/AFatalityHudElement.h"
#include "game/AFenceBreakHudElement.h"
#include "game/AFloatHudElement.h"
#include "game/AFossilHuntManager.h"
#include "game/AGUIMenu.h"
#include "game/AGUISystem.h"
#include "game/AHelpMessageHudElement.h"
#include "game/ALensFlareGroupParticles.h"
#include "game/AMiniGameController.h"
#include "game/AMinimap.h"
#include "game/AMissionController.h"
#include "game/AModelRepos.h"
#include "game/AMoneyHudElement.h"
#include "game/AParkEventHudElement.h"
#include "game/AParkEventSystem.h"
#include "game/AParkInfo.h"
#include "game/AParkManager.h"
#include "game/AParkStatistics.h"
#include "game/AParkStatsHudElement.h"
#include "game/AParkStatusHudElement.h"
#include "game/AParkTime.h"
#include "game/AParticleSystem.h"
#include "game/APhotoAlbum.h"
#include "game/APlayerInfo.h"
#include "game/APriceTagHudElement.h"
#include "game/ARangerControllerList.h"
#include "game/AResearchManager.h"
#include "game/ARoadNetwork.h"
#include "game/ARootStateController.h"
#include "game/ASafariNetworkManager.h"
#include "game/AScriptMoveManager.h"
#include "game/ASecurityManager.h"
#include "game/ASteerInteraction.h"
#include "game/ASteerManager.h"
#include "game/ATerrainSelection.h"
#include "game/AToolbarHudElement.h"
#include "game/ATornadoHudElement.h"
#include "game/ATreeManager.h"
#include "game/ATriggerManager.h"
#include "game/AUnitLabelHudElement.h"
#include "game/AUnitManager.h"
#include "game/AUnitSelection.h"
#include "game/AUnitSelectionHudElement.h"
#include "game/AUnitStatsHudElement.h"
#include "game/AWallManager.h"
#include "game/AWeatherManager.h"
#include "game/GameKernel.h"
#include "game/ParkState.h"
#include "game/StateLink.h"
#include "game/UnitLink.h"
#include "pguicore/PGUIMenuBar.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/gui/TGUIWidget.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TMatrix44.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>

using Toshi::TClass;
using Toshi::TGUIRectangle;
using Toshi::TGUIWidget;
using Toshi::TObject;
using Toshi::TTask;

JPOG_DEFINE_CLASS_WITH_VERSION(AParkManager, TTask, 0x10006)

namespace
{

enum StaffList // our names
{
	STAFF_CLEANERS,
	STAFF_RANGERS
};

constexpr int TERRAIN_SECTIONS = 63; // in each direction
constexpr unsigned int NUM_UV_MATRICES = 16;
constexpr int HUD_GAP = 8;
constexpr float SECURITY_FENCE_BREAK = -0.1f;
constexpr float SECURITY_RAMPAGE = -0.15f;

template <class Task> Task* CreateTask(TTask* parent)
{
	return static_cast<Task*>(jpog::GetGameKernel()->GetScheduler()->CreateTask(Task::m_sClass, parent));
}

// Makes a manager forget everything.
template <class Task> void CreateAgain(Task*& task, TTask* parent)
{
	task->Activate(false);
	jpog::GetGameKernel()->GetScheduler()->DestroyTask(*task);
	task = CreateTask<Task>(parent);
	task->Create();
	task->Activate(true);
}

TGUIRectangle GetBox(const AHudElement& element)
{
	TGUIRectangle box;
	element.GetBBox(box);
	return box;
}

TGUIRectangle GetBox(const TGUIWidget& widget)
{
	TGUIRectangle box;
	box.iX = widget.GetXPos();
	box.iY = widget.GetYPos();
	box.iWidth = widget.GetWidth();
	box.iHeight = widget.GetHeight();
	return box;
}

int GetBottom(const AWidgetHudElement& element)
{
	return element.GetWidget()->GetYPos() + element.GetHeight();
}

void AlignBottom(AWidgetHudElement& element, const TGUIWidget& dialog)
{
	TGUIWidget& widget = *element.GetWidget();
	widget.SetPosition(widget.GetXPos(), dialog.GetYPos() + dialog.GetHeight() - element.GetHeight());
}

} // namespace

// The parts of AParkManager's functions; the original has them inline.
struct jpog::ParkParts
{
	static void ActivateTasks(bool isActive)
	{
		using Park = AParkManager;
		Park::m_pParkEventSystem->Activate(isActive);
		Park::m_pResearchManager->Activate(isActive);
		Park::m_pAwardManager->Activate(isActive);
		Park::m_pFossilHuntManager->Activate(isActive);
		Park::m_pAdvisorSystem->Activate(isActive);
		Park::m_pSteerManager->Activate(isActive);
		Park::m_pUnitSelection->Activate(isActive);
		Park::m_pWeatherManager->Activate(isActive);
		Park::m_pBuildingAnimSys->Activate(isActive);
	}
	static void CreateHud(AParkManager& park);
	static void ConnectHud(AParkManager& park);
};

void jpog::ParkParts::CreateHud(AParkManager& park)
{
	park.m_pMiniMap = new AMinimap;
	park.m_pHelpMessages = new AHelpMessageHudElement;
	park.m_pMoney = new AMoneyHudElement;
	park.m_pParkEvents = new AParkEventHudElement;
	park.m_pUnitStats = new AUnitStatsHudElement;
	park.m_pParkStatistics = new AParkStatsHudElement;
	park.m_pSelection = new AUnitSelectionHudElement;
	park.m_pUnitLabel = new AUnitLabelHudElement;
	park.m_pFatalities = new AFatalityHudElement;
	park.m_pPriceTag = new APriceTagHudElement;
	park.m_pParkStatus = new AParkStatusHudElement;
	park.m_pFloatHudElement = new AFloatHudElement;
	park.m_pFenceBreak = new AFenceBreakHudElement;
	park.m_pDinoRampage = new ADinoRampageHudElement;
	park.m_pTornado = new ATornadoHudElement;
	AHudElement* const elements[] = {
	    park.m_pMiniMap,        park.m_pHelpMessages,    park.m_pMoney,      park.m_pParkEvents,  park.m_pUnitStats,
	    park.m_pParkStatistics, park.m_pSelection,       park.m_pUnitLabel,  park.m_pFatalities,  park.m_pPriceTag,
	    park.m_pParkStatus,     park.m_pFloatHudElement, park.m_pFenceBreak, park.m_pDinoRampage, park.m_pTornado};
	AGUISystem& gui = *AGUISystem::GetGUISystem();
	for (AHudElement* element : elements)
		element->Init();
	for (AHudElement* element : elements)
		gui.AddHudElement(element);

	const TGUIWidget& dialog = *gui.GetHUDDialog(AGUISystem::HUD_BACK);
	gui.PositionHudElement(park.m_pMiniMap, AGUISystem::ABSOLUTE_BOTTOM_LEFT);
	gui.PositionHudElement(park.m_pMiniMap, AGUISystem::RELATIVE_ABOVE, HUD_GAP, GetBox(dialog));
	gui.PositionHudElement(park.m_pMoney, AGUISystem::ABSOLUTE_TOP_LEFT);
	gui.PositionHudElement(park.m_pParkEvents, AGUISystem::ABSOLUTE_BOTTOM_RIGHT);
	AlignBottom(*park.m_pParkEvents, dialog);
	gui.PositionHudElement(park.m_pUnitStats, AGUISystem::ABSOLUTE_TOP_RIGHT);
	gui.PositionHudElement(park.m_pParkStatistics, AGUISystem::ABSOLUTE_TOP_RIGHT);
	gui.PositionHudElement(park.m_pHelpMessages, AGUISystem::BETWEEN_HORIZONTALLY, HUD_GAP, GetBox(dialog),
	                       GetBox(*park.m_pParkEvents));
	AlignBottom(*park.m_pHelpMessages, dialog);
	park.m_pHelpMessages->GetWidget()->SetSizeModeVert(TGUIWidget::SIZE_FREE);
	gui.PositionHudElement(park.m_pUnitLabel, AGUISystem::ABSOLUTE_TOP_RIGHT);
	gui.PositionHudElement(park.m_pUnitLabel, AGUISystem::RELATIVE_BELOW, HUD_GAP, GetBox(*park.m_pUnitStats));
	gui.PositionHudElement(park.m_pFatalities, AGUISystem::ABSOLUTE_TOP_RIGHT);
	gui.PositionHudElement(park.m_pFatalities, AGUISystem::RELATIVE_BELOW, HUD_GAP, GetBox(*park.m_pUnitLabel));
	gui.PositionHudElement(park.m_pPriceTag, AGUISystem::ABSOLUTE_TOP_LEFT);
	gui.PositionHudElement(park.m_pPriceTag, AGUISystem::RELATIVE_RIGHT, HUD_GAP, GetBox(*park.m_pMoney));
	gui.PositionHudElement(park.m_pParkStatus, AGUISystem::ABSOLUTE_TOP_LEFT);
	gui.PositionHudElement(park.m_pParkStatus, AGUISystem::RELATIVE_BELOW, HUD_GAP, GetBox(*park.m_pMoney));
	for (AHudElement* popup :
	     {static_cast<AHudElement*>(park.m_pFenceBreak), static_cast<AHudElement*>(park.m_pDinoRampage),
	      static_cast<AHudElement*>(park.m_pTornado)})
	{
		gui.PositionHudElement(popup, AGUISystem::ABSOLUTE_TOP_RIGHT);
		gui.PositionHudElement(popup, AGUISystem::RELATIVE_BELOW, HUD_GAP, GetBox(*park.m_pFatalities));
	}
	AGUISystem::DIALOG_MARGIN_BOTTOM = 69;
	AGUISystem::DIALOG_MARGIN_TOP = std::max(GetBottom(*park.m_pMoney), GetBottom(*park.m_pUnitStats));
}

void jpog::ParkParts::ConnectHud(AParkManager& park)
{
	AGUISystem& gui = *AGUISystem::GetGUISystem();
	auto* selected = &park.m_pUnitSelection->GetUnitSelectionEmitter();
	auto* toolbar = static_cast<AToolbarHudElement*>(gui.FindHudElement(&AToolbarHudElement::m_sClass));
	toolbar->GetUnitSelectionListener().Connect(selected, toolbar, AToolbarHudElement::OnUnitSelection, 0);
	Toshi::TCStringPool& names = *Toshi::TSystem::GetCStringPool();
	AGUIMenuItem* actions = gui.GetMenu()
	                            ->FindItemByCommand(names.Get("ParkManager_Toolbar"), true)
	                            ->FindChildItem(names.Get("Actions"), true);
	// There is nothing to order the dinosaurs of Site B to do.
	actions->SetState(TGUIWidget::STATE_ENABLED, !AMissionController::GetInstance()->IsMissionSiteB(-1));
	toolbar->GetMenuBar()->UpdateMenu();

	park.m_pSelection->GetUnitSelectionListener().Connect(selected, park.m_pSelection,
	                                                      AUnitSelectionHudElement::OnUnitSelection, 0);
	park.m_pUnitStats->Connect(*park.m_pUnitSelection);
	park.m_pMoney->Connect(*park.m_pParkInfo, *park.m_pParkTime, *park.m_pPlayerInfo, *park.m_pWeatherManager);
	AParkEventHudElement& mail = *park.m_pParkEvents;
	mail.m_oFolderAddedListener.Connect(&park.m_pParkEventSystem->GetFolderAddedEmitter(), &mail,
	                                    AParkEventHudElement::OnFolderAdded, 0);
	mail.m_oFolderRemovedListener.Connect(&park.m_pParkEventSystem->GetFolderRemovedEmitter(), &mail,
	                                      AParkEventHudElement::OnFolderRemoved, 0);
	mail.m_oEventAddedListener.Connect(&park.m_pParkEventSystem->GetEventAddedEmitter(), &mail,
	                                   AParkEventHudElement::OnEventChange, 0);
	mail.m_oEventRemovedListener.Connect(&park.m_pParkEventSystem->GetEventRemovedEmitter(), &mail,
	                                     AParkEventHudElement::OnEventChange, 0);
	park.m_pUnitLabel->Connect(*park.m_pUnitSelection);
	park.m_pFatalities->GetFatalityListener().Connect(&park.m_pParkInfo->GetFatalityEmitter(), park.m_pFatalities,
	                                                  AFatalityHudElement::OnHumanFatality, 0);
	park.m_pPriceTag->GetMoneyPreviewListener().Connect(&park.m_pPlayerInfo->GetMoneyPreviewEmitter(), park.m_pPriceTag,
	                                                    APriceTagHudElement::OnMoneyPreview, 0);
	park.m_pParkStatus->GetStateChangeListener().Connect(&park.m_oParkStateEvent, park.m_pParkStatus,
	                                                     AParkStatusHudElement::OnStateChange, 0);
}

AParkManager::AParkManager()
    : m_bIsDrawCollisionBoxesEnabled(false), m_bIsTimeCritical(false), m_fGameTimeScale(1.0f),
      m_fBuildingFlattenHeight(1.8f), m_iPauseCount(0), m_eParkState(PARK_CLOSED), m_aStaffLists(10, 0),
      m_pHelpMessages(nullptr), m_pMoney(nullptr), m_pParkEvents(nullptr), m_pSelection(nullptr), m_pUnitStats(nullptr),
      m_pParkStatistics(nullptr), m_pUnitLabel(nullptr), m_pFatalities(nullptr), m_pPriceTag(nullptr),
      m_pParkStatus(nullptr), m_pFloatHudElement(nullptr), m_pFenceBreak(nullptr), m_pDinoRampage(nullptr),
      m_pTornado(nullptr), m_iSirenChannel(-1), m_bPlayedOpenMovie(false), m_bIsNewGame(true), m_bJustOpened(false),
      m_bSaveAsMission(false), m_bRecievedVisitorFatalityWarning(false), m_oParkStateEvent(this)
{
	m_pUnitSelection = nullptr;
	m_pTerrainSelection = nullptr;
	m_pWallManager = nullptr;
	m_pTreeManager = nullptr;
	m_pWeatherManager = nullptr;
	m_pSteerManager = nullptr;
	m_pAdvisorSystem = nullptr;
	m_pParkEventSystem = nullptr;
	m_pResearchManager = nullptr;
	m_pAwardManager = nullptr;
	m_pFossilHuntManager = nullptr;
	m_pSimJPTerrain = nullptr;
	m_pParkStats = nullptr;
	m_pDNAManager = nullptr;
	m_pBuildingAnimSys = nullptr;
	m_pParkTime = nullptr;
	m_pCorporateInfo = nullptr;
	m_pPlayerInfo = nullptr;
	m_pParkInfo = nullptr;
	m_pSafariNetworkManager = nullptr;
	m_pMiniMap = nullptr;
	m_pSecurityManager = nullptr;
	m_pSteerInteractionManager = nullptr;
	m_pEnvironManager = nullptr;
	m_pRoadNetwork = nullptr;
	m_pPhotoAlbum = nullptr;
	s_pThisObject = this;

	m_pRoadNetwork = new ARoadNetwork;
	jpog::GetGameKernel()->LoadInterface("SimJPTerrain");
	// The class is only known while the module is loaded. The original doesn't check that.
	if (const TClass* terrain = TClass::Find("ASimJPTerrain", nullptr))
		m_pSimJPTerrain = static_cast<ASimJPTerrain*>(terrain->CreateObject());
	m_pDNAManager = new ADNAManager;
	m_pParkEventSystem = CreateTask<AParkEventSystem>(this);
	m_pAdvisorSystem = CreateTask<AAdvisorSystem>(this);
	m_pSteerManager = CreateTask<ASteerManager>(this);
	m_pResearchManager = CreateTask<AResearchManager>(this);
	m_pAwardManager = CreateTask<AAwardManager>(this);
	m_pFossilHuntManager = CreateTask<AFossilHuntManager>(this);
	m_pWallManager = new AWallManager;
	m_pTreeManager = CreateTask<ATreeManager>(this);
	m_pWeatherManager = CreateTask<AWeatherManager>(this);
	m_pParkStats = new AParkStatistics;
	m_pUnitSelection = CreateTask<AUnitSelection>(this);
	m_pTerrainSelection = CreateTask<ATerrainSelection>(this);
	m_pBuildingAnimSys = CreateTask<ABuildingAnimationSystem>(this);
	m_pParkTime = new AParkTime;
	m_pCorporateInfo = new ACorporateInfo;
	m_pPlayerInfo = new APlayerInfo;
	m_pParkInfo = new AParkInfo;
	m_pSafariNetworkManager = new ASafariNetworkManager;
	m_pSecurityManager = new ASecurityManager;
	m_pSteerInteractionManager = new ASteerInteractionManager;
	m_pEnvironManager = new AEnvironmentManager;
	m_pPhotoAlbum = new APhotoAlbum;
	m_pTriggerManager = new ATriggerManager;
	m_pScriptMoveManager = new AScriptMoveManager;
	m_pAutosaveManager = CreateTask<AAutosaveManager>(this);
	m_pMiniGameController = new AMiniGameController;
	m_pAmbSoundManager = new AAmbientSoundManager;
	m_aStaffLists.Push(new ACleanerControllerList);
	m_aStaffLists.Push(new ARangerControllerList);
	m_aStaffLists.Push(new ADinoVetControllerList);
}

// The scheduler deletes the tasks. Like the original, the pointers to the managers stay as they were.
AParkManager::~AParkManager()
{
	delete m_pRoadNetwork;
	delete m_pWallManager;
	delete m_pParkStats;
	delete m_pDNAManager;
	delete m_pParkTime;
	delete m_pCorporateInfo;
	delete m_pPlayerInfo;
	delete m_pParkInfo;
	delete m_pSafariNetworkManager;
	delete m_pSecurityManager;
	delete m_pSteerInteractionManager;
	delete m_pEnvironManager;
	delete m_pPhotoAlbum;
	delete m_pTriggerManager;
	delete m_pScriptMoveManager;
	delete m_pMiniGameController;
	delete m_pSimJPTerrain;
	for (int i = 0; i < m_aStaffLists.GetNumElements(); ++i)
		delete m_aStaffLists[i];
	m_pAmbSoundManager->Destroy();
	delete m_pAmbSoundManager;
	s_pThisObject = nullptr;
}

void AParkManager::OnActivate()
{
	jpog::ParkParts::ActivateTasks(true);
	m_pTreeManager->Activate(true);
	m_pAutosaveManager->Activate(true);
	TTask::OnActivate();
}

void AParkManager::OnDeactivate()
{
	jpog::ParkParts::ActivateTasks(false);
	m_pTreeManager->Activate(false);
	m_pAutosaveManager->Activate(false);
	TTask::OnDeactivate();
}

// The original also measures how long each step takes, and does nothing with it.
bool AParkManager::OnCreate()
{
	jpog::ResetGraphicsOptions();
	jpog::IncrementLoadingProgress(1.0f);
	m_pSimJPTerrain->Create(TERRAIN_SECTIONS, TERRAIN_SECTIONS, jpog::GetRenderInterface(), "cho_mum");
	m_pSimJPTerrain->SetKernel(jpog::GetGameKernel());
	jpog::IncrementLoadingProgress(1.0f);
	const bool isNew = jpog::IsNewPark();
	if (isNew)
	{
		GenerateTerrain();
		jpog::IncrementLoadingProgress(4.0f);
	}
	m_pSimJPTerrain->LoadTerrainTextures();
	for (unsigned int i = 0; i < NUM_UV_MATRICES; ++i)
	{
		Toshi::TRandom& random = jpog::GetGameRandom();
		random.GetFloat2(); // the original doesn't use it
		Toshi::TMatrix44 rotation;
		rotation.RotateY(random.GetFloat2() * Toshi::TMath::PI);
		m_pSimJPTerrain->SetUVMatrix(&rotation, static_cast<int>(i));
	}
	m_pSimJPTerrain->CompileUVMatrices();
	m_pGroupLensFlares = jpog::GetParticleSystem()->CreateLensFlareGroupParticles();
	m_pGroupLensFlares->SetBrightness(1.0f, 0.0f); // the weather lights them

	m_pAmbSoundManager->Create();
	m_pParkEventSystem->Create();
	m_pRoadNetwork->Create();
	m_pAdvisorSystem->Create();
	jpog::IncrementLoadingProgress(0.5f);
	m_pSteerManager->Create();
	m_pDNAManager->Create();
	m_pResearchManager->Create();
	m_pAwardManager->Create();
	m_pFossilHuntManager->Create();
	m_pWallManager->Create();
	m_pWeatherManager->Create();
	m_pUnitSelection->Create();
	m_pTerrainSelection->Create();
	m_pBuildingAnimSys->Create();
	m_pParkTime->Create();
	m_pCorporateInfo->Create();
	m_pPlayerInfo->Create();
	m_pParkInfo->Create();
	m_pSafariNetworkManager->Create();
	m_pSecurityManager->Create();
	m_pSteerInteractionManager->Create();
	m_pPhotoAlbum->Create();
	m_pAutosaveManager->Create();
	for (int i = 0; i < m_aStaffLists.GetNumElements(); ++i)
		m_aStaffLists[i]->Create();
	AActiveUnit::PreCacheGenericBehaviours();
	AActiveUnit::PreCacheSpecificBehaviours();
	if (isNew)
	{
		if (s_eIslandCreationType == ISLAND_CREATION{})
			CreateDebugIsland();
		else
			CreateDebugIslaNubla();
	}
	jpog::IncrementLoadingProgress(1.0f);
	jpog::GetAnimationSystem()->GetModelRepos()->PreCacheModels();
	jpog::IncrementLoadingProgress(0.01f);
	m_pTreeManager->Create();
	if (isNew)
		m_pTreeManager->Initialise();
	jpog::IncrementLoadingProgress(1.0f);
	if (isNew)
		m_pSteerManager->Initialise();
	m_pEnvironManager->Create();
	jpog::IncrementLoadingProgress(0.01f);

	jpog::ParkParts::CreateHud(*this);
	jpog::ParkParts::ConnectHud(*this);
	return TTask::OnCreate();
}

void AParkManager::OnDestroy()
{
	AHudElement* const elements[] = {m_pMiniMap,    m_pHelpMessages,    m_pMoney,      m_pParkEvents,  m_pSelection,
	                                 m_pUnitStats,  m_pParkStatistics,  m_pUnitLabel,  m_pFatalities,  m_pPriceTag,
	                                 m_pParkStatus, m_pFloatHudElement, m_pFenceBreak, m_pDinoRampage, m_pTornado};
	AGUISystem& gui = *AGUISystem::GetGUISystem();
	for (AHudElement* element : elements)
		gui.RemoveHudElement(element);
	m_pWallManager->Destroy();
	jpog::GetParticleSystem()->StopParticles(m_pGroupLensFlares);
	m_pGroupLensFlares = nullptr;
	for (AHudElement* element : elements)
		delete element;
}

bool AParkManager::OnUpdate(float deltaTime)
{
	if (m_eParkState == PARK_STATE_3 && m_pParkInfo->GetVisitorPopulation() == 0)
		SetParkState(PARK_CLOSING);
	if (!IsPaused())
	{
		m_pParkTime->IncrementTime(deltaTime, m_eParkState == PARK_OPEN || m_eParkState == PARK_STATE_3);
		const float openTime = m_pParkTime->GetOpenParkTime();
		const float totalTime = m_pParkTime->GetTotalParkTime();
		m_pParkInfo->TimeUpdate(openTime, m_eParkState);
		m_pPlayerInfo->Update(deltaTime);
		m_pCorporateInfo->TimeUpdate(openTime, totalTime);
		m_pDNAManager->TimeUpdate(totalTime);
		m_pParkStats->TimeUpdate(totalTime);
		m_pSteerInteractionManager->Update(deltaTime);
		m_pRoadNetwork->Update(deltaTime);
		m_pEnvironManager->Update(deltaTime);
		m_pAmbSoundManager->Update(deltaTime);
	}
	m_pTriggerManager->OnUpdate(deltaTime);
	if (m_bJustOpened && jpog::GetRootStateController().GetCurrentGameState().IsExactly(ADefaultState::m_sClass))
	{
		m_bJustOpened = false;
		jpog::QueueGameEvent(jpog::GAME_EVENT_PARK_OPENED);
		m_pParkInfo->SetParkOpened(static_cast<int>(m_pParkTime->GetCalanderMonth()),
		                           static_cast<int>(m_pParkTime->GetCalanderYear()));
	}
	return TTask::OnUpdate(deltaTime);
}

// Only one of these three messages is shown.
void AParkManager::TriggerFenceBreakPopup()
{
	m_pDinoRampage->ForceStopTrigger();
	m_pTornado->ForceStopTrigger();
	m_pFenceBreak->Trigger();
	m_pParkInfo->ChangeSecurity(SECURITY_FENCE_BREAK);
}

void AParkManager::TriggerDinoRampagePopup()
{
	m_pFenceBreak->ForceStopTrigger();
	m_pTornado->ForceStopTrigger();
	m_pDinoRampage->Trigger();
	m_pParkInfo->ChangeSecurity(SECURITY_RAMPAGE);
}

void AParkManager::TriggerTornadoPopup()
{
	m_pDinoRampage->ForceStopTrigger();
	m_pFenceBreak->ForceStopTrigger();
	m_pTornado->Trigger();
}

// Can be nested. Trees stay active.
void AParkManager::Pause(bool isSet)
{
	bool isChange = false;
	if (isSet)
		isChange = m_iPauseCount++ == 0;
	else if (m_iPauseCount > 0)
		isChange = --m_iPauseCount == 0;
	if (!isChange)
		return;
	AUnitManager::GetUnitManager()->Activate(!isSet);
	jpog::ParkParts::ActivateTasks(!isSet);
	jpog::GetParticleSystem()->TTask::Activate(!isSet);
	AMissionController::GetInstance()->Pause(isSet);
}

void AParkManager::ResetFossilHunt()
{
	jpog::SetNewPark(true);
	ADinoList& dinosaurs = *m_pDNAManager->GetDinoList();
	for (int i = 0; i < dinosaurs.GetNumDinoTypes(); ++i)
		const_cast<ADinoInfo*>(dinosaurs.GetDinoInfo(i))->RemoveFromSelectedSet();
	CreateAgain(m_pFossilHuntManager, this);
}

void AParkManager::ResetResearchManager()
{
	CreateAgain(m_pResearchManager, this);
}

ACleanerControllerList* AParkManager::GetCleanerControllerList()
{
	return static_cast<ACleanerControllerList*>(m_aStaffLists[STAFF_CLEANERS]);
}

ARangerControllerList* AParkManager::GetRangerControllerList()
{
	return static_cast<ARangerControllerList*>(m_aStaffLists[STAFF_RANGERS]);
}

AActualStaffControllerList* AParkManager::GetStaffControllerList(int index)
{
	return m_aStaffLists[index];
}

void AParkManager::FillAccessorCollection(AAccessorCollection& collection)
{
	collection.AddTable(m_pParkInfo->GetAccessorTable(), m_pParkInfo);
	collection.AddTable(m_pParkStats->GetAccessorTable(), m_pParkStats);
}

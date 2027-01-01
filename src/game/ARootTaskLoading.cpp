// ARootTask: creating and deleting the controllers of the front end and the game, with the bar that shows how far that
// is, and saving the game.

#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/AFadeDist.h"
#include "game/AFeatureInfo.h"
#include "game/AFrontEndController.h"
#include "game/AGUIGameHUD.h"
#include "game/AGUISystem.h"
#include "game/AGameController.h"
#include "game/AInputHandler.h"
#include "game/AMissionController.h"
#include "game/AOptions.h"
#include "game/AParkManager.h"
#include "game/AParticleSystem.h"
#include "game/ARenderer.h"
#include "game/ARootStateController.h"
#include "game/ARootTask.h"
#include "game/ASaveData.h"
#include "game/ASoundManager.h"
#include "game/ATerrainSelection.h"
#include "game/AToshiAnimationSystem.h"
#include "game/AUnitManager.h"
#include "game/AVibrationManager.h"
#include "game/AWallManager.h"
#include "game/AWorldCamera.h"
#include "pguicore/PGUISliderBar.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/gui/TGUIInterface.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/input/TInputInterface.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/kernel/strings/TCStringPool.h"
#include "toshi/kernel/time/THPTimer.h"
#include "toshi/render/TResource.h"

#include <cmath>

using namespace Toshi;

namespace
{

constexpr float FRAME_TIME = 1.0f / 30.0f; // of the pictures while loading
// The sums of what loading adds.
constexpr float NEW_PARK_PROGRESS = 18.5f;
constexpr float SAVED_PARK_PROGRESS = 27.5f;
constexpr int FIRST_DINOSAUR_LIBRARY = 16;
constexpr int LAST_DINOSAUR_LIBRARY = 24;

// The material libraries of the game, and how much of the bar each is.
struct GameLibrary
{
	int library;
	float progress;
};
const GameLibrary GAME_LIBRARIES[] = {{9, 0.5f},  {11, 0.5f}, {13, 0.5f}, {12, 0.5f},
                                      {11, 0.5f}, {2, 0.25f}, {10, 0.25f}};

TGUIWidget* GetLoadStatusDialog()
{
	const TPCString name = TSystem::GetCStringPool()->Get("LoadStatusDialog");
	return AGUISystem::GetGUISystem()->GetGUIInterface()->FindTopLevelInstance(name, 0);
}

void SetShown(TGUIWidget* widget, bool isShown)
{
	widget->SetState(TGUIWidget::STATE_VISIBLE, isShown);
}

bool IsInMission()
{
	return AMissionController::GetInstance()->GetMissionIndex() != 0;
}

// Saves or loads an object in a section with the name of its class.
template <class TSaved> void SerialiseObject(ASaveData& data, TSaved& object)
{
	const char* name = object.GetClass().GetName();
	data.StartSubSection(name);
	object.Serialise(data);
	data.EndSubSection(name);
}

template <class TSaved> void DeserialiseObject(ASaveData& data, TSaved& object)
{
	const char* name = object.GetClass().GetName();
	data.StartSubSection(name);
	object.Deserialise(data);
	data.EndSubSection(name);
}

} // namespace

void ARootTask::LoadFrontEndController()
{
	TKernelInterface* kernel = GetKernel();
	m_pFrontEndController =
	    static_cast<AFrontEndController*>(kernel->GetScheduler()->CreateTask(AFrontEndController::m_sClass, this));
	m_pFrontEndController->Create();
	LoadMaterialLibrary(1);
	LoadMaterialLibrary(25);
	kernel->GetSystemTimer()->Reset();
}

void ARootTask::UnloadFrontEndController()
{
	if (m_pFrontEndController != nullptr)
		m_pFrontEndController->DestroyTask();
	AGUISystem::GetGUISystem()->FlushDialogCaches();
	UnloadMaterialLibrary(1);
	UnloadMaterialLibrary(25);
}

// The original also measures how long this takes, and doesn't use it.
void ARootTask::LoadGameController()
{
	AGUISystem* gui = AGUISystem::GetGUISystem();
	ASoundManager::Pause(true);
	m_pRootStateController->GetCurrentHUDState().SetBackgroundMatLib(
	    !IsInMission()                                           ? "Data/Matlibs/bkg_LoadNorm.tml"
	    : AMissionController::GetInstance()->IsMissionAction(-1) ? "Data/Matlibs/bkg_LoadMiss.tml"
	                                                             : "Data/Matlibs/bkg_LoadEx.tml");
	gui->SetHUDVisible(false);
	gui->OnUpdate(FRAME_TIME);
	m_pARenderer->OnUpdate(FRAME_TIME);
	StartLoadingProgress();

	TScheduler* scheduler = GetKernel()->GetScheduler();
	m_pARenderer->m_fFarClip = sm_fFarClip;
	for (const GameLibrary& library : GAME_LIBRARIES)
	{
		LoadMaterialLibrary(library.library);
		IncrementLoadingProgress(library.progress, nullptr, -1);
	}
	GetScheduler()->DestroyDyingTasks(this);
	m_pGameController = static_cast<AGameController*>(scheduler->CreateTask(AGameController::m_sClass, this));
	m_pGameController->Create();
	AParkManager::GetTerrainSelection()->Activate(false);
	if (!IsInMission())
	{
		m_pCameraManager->SetCameraType(TCString("AWorldCamera"));
		auto* camera = static_cast<AWorldCamera*>(m_pCameraManager->GetActiveCamera());
		camera->StopAllInterpolations();
		camera->SetFocalPoint(TVector3(500.0f, 0.0f, 500.0f), false);
		camera->SetDistance(camera->ConstMaxDistance(), false);
		camera->SetRotation(0.0f, false, false);
		camera->SetInterpFovDirect(false);
	}
	InitTerrain();
	ASoundManager::UnPause(true);
	GetKernel()->GetSystemTimer()->Reset();
	m_pInputHandler->GetInputInterface()->FlushAll();
	// A saved park ends this when it has been loaded.
	if (AGameController::IsInitialisePark() || IsInMission())
		FinishFrontEndLoading();

	// The particles are updated after the game.
	TNodeTree<TTask>* tree = scheduler->GetTree();
	tree->Remove(m_pParticleSystem, false);
	tree->InsertTail(this, m_pParticleSystem);
	m_pParticleSystem->InitModelParents();
}

void ARootTask::UnloadGameController()
{
	if (m_pGameController == nullptr)
		return;
	AGUISystem::GetGUISystem()->FlushDialogCaches();
	m_pFeatureInfo->ClearAll();
	m_pVibrationManager->RemoveAllVibrations();
	AParkManager::GetWallManager()->DestroyAllUnits();
	AUnitManager::GetUnitManager()->DestroyAllUnits();
	m_pCameraManager->SetDefaultCamera();
	m_pGameController->DestroyTask();
	GetKernel()->GetScheduler()->DestroyDyingTasks(m_pGameController);
	m_pGameController = nullptr;
	m_pARenderer->LeaveInGameState();
	m_pParticleSystem->StopAllParticles();
	m_pParticleSystem->DestroyModels();
	m_pAnimationSystem->DestroyAllModels();
	TRenderInterface* renderer = TRenderInterface::GetInterface();
	renderer->FlushDyingResources();
	for (const GameLibrary& library : GAME_LIBRARIES)
		UnloadMaterialLibrary(library.library);
	renderer->FlushDyingResources();
	UnloadDinosaurLibraries();
	renderer->FlushDyingResources();
	m_pFeatureInfo->ClearAll();
	AMissionController::GetInstance()->Flush();
	m_pRootStateController->GetCurrentHUDState().ClearBackgroundPicture();
	ASoundManager::ResetPause();
	ASoundManager::GetInstance()->UnLoadInGameSections();
}

void ARootTask::UnloadDinosaurLibraries()
{
	for (int library = FIRST_DINOSAUR_LIBRARY; library <= LAST_DINOSAUR_LIBRARY; ++library)
	{
		if (IsLoadedMaterialLibrary(library))
			UnloadMaterialLibrary(library);
	}
}

void ARootTask::FinishFrontEndLoading()
{
	EndLoadingProgress();
	m_pRootStateController->GetCurrentHUDState().ClearBackgroundPicture();
	AGameController::SetInitialisePark(true);
	m_pGameController->SetParkVisible(true);
	AGUISystem* gui = AGUISystem::GetGUISystem();
	gui->SetHUDVisible(true);
	gui->UpdateHintMessage();
	gui->UpdateHUDComponents();
	gui->UpdateContextButtonLabels();
	gui->RefreshHints();
}

void ARootTask::StartLoadingProgress()
{
	TGUIWidget* dialog = GetLoadStatusDialog();
	int x = 0;
	int y = 0;
	dialog->GetPosition(x, y);
	const auto height = static_cast<float>(AGUISystem::GetGUISystem()->GetScreen()->GetHeight());
	dialog->SetPosition(x, static_cast<int>(height / 480.0f * 39.0f + 0.5f));
	auto* progress = static_cast<PGUISliderBar*>(dialog->FindNamedChild("Progress"));
	SetShown(dialog, true);
	SetShown(dialog->FindNamedChild("Message"), false);
	SetShown(progress, true);
	SetShown(dialog->FindNamedChild("Tip"), false);
	m_fLoadingProgress = 0.0f;
	m_fMaxLoadingProgress = AGameController::IsInitialisePark() ? NEW_PARK_PROGRESS : SAVED_PARK_PROGRESS;
	progress->SetMinimumValue(0.0f);
	progress->SetMaximumValue(m_fMaxLoadingProgress);
	progress->SetCurrentValue(m_fLoadingProgress);
	IncrementLoadingProgress(0.0f, nullptr, -1);
}

void ARootTask::IncrementLoadingProgress(float amount, const char*, int)
{
	auto* progress = static_cast<PGUISliderBar*>(GetLoadStatusDialog()->FindNamedChild("Progress"));
	m_fLoadingProgress += amount;
	if (m_fLoadingProgress > m_fMaxLoadingProgress)
	{
		m_fMaxLoadingProgress = m_fLoadingProgress;
		progress->SetMaximumValue(m_fMaxLoadingProgress);
	}
	progress->SetCurrentValue(m_fLoadingProgress);
	m_pARenderer->OnUpdate(FRAME_TIME);
}

// Quirk: the dialog itself stays visible, without its parts.
void ARootTask::EndLoadingProgress()
{
	IncrementLoadingProgress(m_fMaxLoadingProgress - m_fLoadingProgress, nullptr, -1);
	TGUIWidget* dialog = GetLoadStatusDialog();
	for (const char* part : {"Message", "Progress", "Tip"})
		SetShown(dialog->FindNamedChild(part), false);
	SetStatusMessage(TLString());
	dialog->InvalidateComponentCache(true);
}

void ARootTask::SetStatusMessage(const char* message)
{
	SetStatusMessage(TSystem::GetLocale()->GetTemporary(TWString(message)));
}

void ARootTask::SetStatusMessage(const TCString& message)
{
	SetStatusMessage(TSystem::GetLocale()->GetTemporary(TWString(message)));
}

void ARootTask::SetStatusMessage(const TLString& message)
{
	m_pRootStateController->GetCurrentHUDState().SetStatusMessage(message);
}

void ARootTask::InitTerrain()
{
	if (m_pGameController != nullptr && m_pGameController->IsCreated())
	{
		ASimJPTerrain* terrain = AParkManager::GetTerrain();
		TTerrainShader* shader = terrain->GetTerrainShader();
		// The rings of the sea get wider the further away they are, and the last one is at the far clip.
		const int ringSum = sm_iWaterRings * (sm_iWaterRings - 1) / 2;
		const float ringScale =
		    static_cast<float>(std::sqrt(static_cast<double>(sm_fFarClip / static_cast<float>(ringSum))));
		shader->SetSkySize(static_cast<unsigned int>(sm_iSkySegs), static_cast<unsigned int>(sm_iSkySlices),
		                   sm_fSkyHeight, -2.0f + sm_fFarClip);
		const float size = shader->IsHighEndWater() ? ringScale : 1.25f * ringScale;
		shader->SetWaterSize(static_cast<unsigned int>(sm_iWaterSegs), static_cast<unsigned int>(sm_iWaterRings), size,
		                     size);
		shader->Unknown67(AFadeDist::GetFadeNear(AFadeDist::TYPE_TERRAIN),
		                  AFadeDist::GetFadeFar(AFadeDist::TYPE_TERRAIN));
		if (TGrassShader* grass = terrain->GetGrassShader())
		{
			grass->SetAlphaNear(AFadeDist::GetFadeNear(AFadeDist::TYPE_GRASS));
			grass->SetAlphaFar(AFadeDist::GetFadeFar(AFadeDist::TYPE_GRASS));
			bool isGrass = false; // unset in the original if the option is missing
			m_pOptions->GetOption("Grass", isGrass);
			grass->EnableGrass(isGrass);
		}
	}

	TRenderInterface* renderer = TRenderInterface::GetInterface();
	auto* terrain = static_cast<TTerrainShader*>(renderer->FindOrphanedResource("SHTERRAIN", nullptr));
	if (terrain == nullptr || terrain->IsHighEndTerrain())
		return;
	auto* skin = static_cast<TSkinShader*>(renderer->GetSystemResource(static_cast<TRenderInterface::SYSRESOURCES>(9)));
	auto* system =
	    static_cast<TSysShader*>(renderer->GetSystemResource(static_cast<TRenderInterface::SYSRESOURCES>(8)));
	auto* grass = static_cast<TGrassShader*>(renderer->FindOrphanedResource("SHGRASS", nullptr));
	if (skin != nullptr)
		skin->SetLightScattering(false);
	if (system != nullptr)
		system->SetLightScattering(false);
	if (grass != nullptr)
		grass->SetLightScattering(false);
}

bool ARootTask::IsRenderWorld()
{
	return m_pGameController != nullptr && m_pGameController->IsCreated() && m_pGameController->IsParkVisible() &&
	       !m_pGameController->IsDying();
}

bool ARootTask::Serialise(ASaveData& data)
{
	SerialiseObject(data, *m_pGameController);
	SerialiseObject(data, *m_pMissionController);
	return true;
}

bool ARootTask::Deserialise(ASaveData& data)
{
	ASoundManager::Pause(true);
	m_bIsDeserialising = true;
	const unsigned short version = data.GetClassVersionMajor(GetClass());
	TGUIWidget* dialog = GetLoadStatusDialog();
	SetShown(dialog, true);
	SetShown(dialog->FindNamedChild("Message"), false);
	AGUISystem::GetGUISystem()->SetHUDVisible(false);
	// Two pictures, so that both buffers have it.
	m_pARenderer->OnUpdate(FRAME_TIME);
	m_pARenderer->OnUpdate(FRAME_TIME);
	DeserialiseObject(data, *m_pGameController);
	if (version > 1)
		DeserialiseObject(data, *m_pMissionController);
	m_bIsDeserialising = false;
	if (!IsInMission() || AMissionController::GetInstance()->HasResumed())
		FinishFrontEndLoading();
	ASoundManager::UnPause(true);
	return true;
}

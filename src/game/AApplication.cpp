#include "game/AApplication.h"

#include "game/AAnimParticleLibrary.h"
#include "game/ADefaultState.h"
#include "game/ADummyTask.h"
#include "game/AElectricFenceParticles.h"
#include "game/AFloatHudElement.h"
#include "game/AGUICommands.h"
#include "game/AGUISystem.h"
#include "game/AHeadOfficeGameEventDialog.h"
#include "game/AInputMap.h"
#include "game/ALocale.h"
#include "game/AMiniBalloonState.h"
#include "game/AMiniGameController.h"
#include "game/AMiniRgrAttackState.h"
#include "game/AMiniSafariState.h"
#include "game/AMinimap.h"
#include "game/AMissionController.h"
#include "game/AMusicManager.h"
#include "game/AParkInfo.h"
#include "game/AParkManager.h"
#include "game/AParkTime.h"
#include "game/AParticleSystem.h"
#include "game/APlayerInfo.h"
#include "game/ARootTask.h"
#include "game/ASecurityCameraState.h"
#include "game/ASteerTraits.h"
#include "game/ATurretControlState.h"
#include "game/AUnitBuilding.h"
#include "game/GameKernel.h"
#include "game/Ground.h"
#include "game/ParkState.h"
#include "game/StateLink.h"
#include "game/UnitLink.h"
#include "ppropertyparser/PProperties.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/gui/TGUIWidgetAction.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/kernel/memory/TFreeList.h"
#include "toshi/kernel/memory/TMemory.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/kernel/strings/TCStringPool.h"
#include "toshi/kernel/strings/TWStringPool.h"
#include "toshi/renderd3d/TIndexBlockResource.h"
#include "toshi/renderd3d/TRenderD3DInterface.h"
#include "toshi/renderd3d/TTextureResourceHAL.h"
#include "toshi/renderd3d/TVertexBlockResource.h"

#include <cstdlib>

using namespace Toshi;

AApplication g_oTheApp;

TKernelInterface* jpog::GetGameKernel()
{
	return g_oTheApp.GetKernel();
}

void* jpog::GetGameWindow()
{
	return static_cast<TRenderD3DInterface*>(TRenderInterface::GetInterface())->GetMSWindow()->GetHWND();
}

// Nothing to save yet, and no missions.

jpog::ParkSummary jpog::GetParkSummary()
{
	ParkSummary summary;
	if (!AParkManager::DoesParkManagerExist())
		return summary;
	summary.money = AParkManager::GetPlayerInfo()->GetPlayerMoney();
	summary.year = static_cast<int>(AParkManager::GetParkTime()->GetCalanderYear());
	summary.month = static_cast<int>(AParkManager::GetParkTime()->GetCalanderMonth());
	summary.rating = AParkManager::GetParkInfo()->GetCurrentESAT();
	return summary;
}

void jpog::SerialiseRootTask(ASaveData&)
{
}

void jpog::DeserialiseRootTask(ASaveData&)
{
}

// jpog.exe has no park with a terrain yet.
float jpog::GetGroundHeight(float, float)
{
	return 0.0f;
}

void jpog::PutOnGround(Toshi::TVector3& position)
{
	position.y = 0.0f;
}

float jpog::GetDistanceToGround(const Toshi::TVector3&, const Toshi::TVector3&, float)
{
	return -1.0f;
}

Toshi::TTerrainDecal* jpog::CreateDecal(Toshi::TVector2 (&)[4], Toshi::TVector2 (&)[4], Toshi::TMaterial*,
                                        const Toshi::TVector3&, int, float)
{
	return nullptr;
}

void jpog::DestroyDecal(Toshi::TTerrainDecal*)
{
}

Toshi::TMaterial* jpog::GetGameMaterial(unsigned int)
{
	return nullptr;
}

Toshi::TTextureResource* jpog::GetGameTexture(unsigned int)
{
	return nullptr;
}

Toshi::TMaterial* jpog::GetRoadMaterial(RoadMaterial)
{
	return nullptr;
}

Toshi::TMaterial* jpog::GetSafariPointMaterial()
{
	return nullptr;
}

Toshi::TLightingNode* jpog::GetSceneLights(SceneLights)
{
	return nullptr;
}

APerlinNoise& jpog::GetNoiseTexture()
{
	return AParkManager::GetTerrain()->GetNoiseTexture();
}

bool jpog::IsLineObstructed(const Toshi::TVector3&, const Toshi::TVector3&, float*)
{
	return false;
}

Toshi::TRandom& jpog::GetGameRandom()
{
	static TRandom random; // the root task doesn't have it yet
	return random;
}

AAnimationSystem* jpog::GetAnimationSystem()
{
	return g_oTheApp.GetRootTask()->GetAnimationSystem();
}

Toshi::TResource* jpog::GetSceneNode()
{
	return nullptr;
}

Toshi::TResource* jpog::GetSceneNode(bool, int)
{
	return nullptr;
}

Toshi::TResource* jpog::GetFlockSceneNode()
{
	return nullptr;
}

Toshi::TResource* jpog::GetAttachmentSceneNode()
{
	return nullptr;
}

Toshi::TVector3 jpog::GetCameraPosition()
{
	return Toshi::TVector3::VEC_ZERO;
}

void jpog::StopOwnedParticles(AUnit& unit)
{
	GetParticleSystem()->StopOwnedParticles(&unit);
}

void jpog::ShowFloatingText(const Toshi::TLString& text, const Toshi::TGUIColour& colour,
                            const Toshi::TVector3& position, float duration, float height)
{
	if (AFloatHudElement* element = AParkManager::GetParkManager()->GetFloatHudElement())
		element->AddTimedFloat(text, colour, position, duration, height);
}

void jpog::ShowFloatingName(const Toshi::TLString& text, const Toshi::TGUIColour& colour,
                            const Toshi::TVector3& position)
{
	if (AFloatHudElement* element = AParkManager::GetParkManager()->GetFloatHudElement())
		element->AddFloat(text, colour, position);
}

void jpog::RefreshMinimap(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom)
{
	AParkManager::GetMiniMap()->Refresh(left, top, right, bottom);
}

float jpog::GetFarClip()
{
	return ARootTask::GetFarClip();
}

AVisitorTypeInfo::VisitorExperienceType jpog::GetRandomVisitorExperienceType()
{
	return AParkManager::GetParkInfo()->GetRandomVisitorExperienceType();
}

Toshi::TLString jpog::GetCommandKeyName(const TPCString& command)
{
	return AInputMap::GetInputMap()->GetMappedName(AGUICommands::FindCommand(command));
}

float jpog::GetWaterHeight()
{
	return 0.0f;
}

Toshi::TGUIScreen* jpog::GetGUIScreen()
{
	return g_oTheApp.GetRootTask()->GetGUISystem()->GetScreen();
}

Toshi::TGUITextureSection* jpog::FindTextureSection(const TPCString& name)
{
	return g_oTheApp.GetRootTask()->GetGUISystem()->GetGUIInterface()->FindTextureSection(name);
}

PGUIMenuTreeItemStyle* jpog::GetOrderMenuStyle()
{
	return AGUISystem::GetGUISystem()->GetDiscMenuStyle();
}

bool jpog::AreUnitIconsShown()
{
	return false;
}

void jpog::ConvertToScreenCoords(Toshi::TVector3&)
{
}

bool jpog::ConvertToScreenCoords(const ACamera&, const Toshi::TVector3&, Toshi::TVector2&)
{
	return false;
}

void jpog::ConvertScreenCoordsToWorldCoords(const Toshi::TVector3&, const Toshi::TQuaternion&, const Toshi::TVector2&,
                                            Toshi::TVector3&, Toshi::TVector3&)
{
}

bool jpog::IsMissionAction(int mission)
{
	return AMissionController::GetInstance()->IsMissionAction(mission);
}

AAnimParticleLibrary::AAnimParticleSetting* jpog::FindParticleSetting(const Toshi::TCString& name)
{
	return GetParticleSystem()->GetAnimParticleLibrary()->GetSetting(name);
}

ASplashParticles* jpog::CreateSplash(const Toshi::TVector3& position, const Toshi::TVector3& direction,
                                     const AAnimParticleLibrary::AAnimParticleSetting& setting, float amount)
{
	return GetParticleSystem()->CreateSplashParticles(position, direction, setting.m_fStartSize, setting.m_fEndSize,
	                                                  setting.m_fEjectRadius, setting.m_fWeight, setting.m_fEjectForce,
	                                                  amount);
}

AElectricFenceParticles* jpog::CreateElectricFence(const Toshi::TVector3& position, int size, bool isAlongZ)
{
	return GetParticleSystem()->CreateElectricFenceParticles(
	    position, static_cast<AParticleSystem::ELECTRICFENCE>(size), isAlongZ);
}

void jpog::StopElectricFence(AElectricFenceParticles* particles)
{
	GetParticleSystem()->StopParticles(particles);
}

ALensFlareParticles* jpog::CreateLensFlares()
{
	return GetParticleSystem()->CreateLensFlareParticles();
}

ALensFlareLocatorParticles* jpog::CreateLocatorLensFlares()
{
	return GetParticleSystem()->CreateLensFlareLocatorParticles();
}

AFireParticles* jpog::CreateFire(const Toshi::TVector3& position)
{
	return GetParticleSystem()->CreateFireParticles(position);
}

ASmokeParticles* jpog::CreateSmoke(const Toshi::TVector3& position)
{
	return GetParticleSystem()->CreateSmokeParticles(position);
}

void jpog::StopParticles(AParticles* particles)
{
	GetParticleSystem()->StopParticles(particles);
}

bool jpog::IsMissionSafari(int mission)
{
	return AMissionController::GetInstance()->IsMissionSafari(mission);
}

ARootState* jpog::CreateSafariGame(AUnit& vehicle)
{
	return AParkManager::GetMiniGameController()->CreateMiniGame(&vehicle, AMiniGameController::MINI_GAME_SAFARI, -1,
	                                                             false);
}

bool jpog::IsInSafariGame(const ARootState& state, const AUnit& vehicle)
{
	return state.IsA(AMiniSafariState::m_sClass) && static_cast<const AMiniSafariState&>(state).GetOwner() == &vehicle;
}

bool jpog::IsMissionTutorial(int mission)
{
	return AMissionController::GetInstance()->IsMissionTutorial(mission);
}

int jpog::FindMaterialLibrary(const char* name)
{
	return g_oTheApp.GetRootTask()->FindMaterialLibrary(name);
}

const char* jpog::GetMaterialLibraryName(int library)
{
	return g_oTheApp.GetRootTask()->GetMaterialLibraryName(library);
}

void jpog::LoadMaterialLibrary(int library)
{
	g_oTheApp.GetRootTask()->LoadMaterialLibrary(library);
}

void jpog::UnloadMaterialLibrary(int library)
{
	g_oTheApp.GetRootTask()->UnloadMaterialLibrary(library);
}

bool jpog::IsLoadedMaterialLibrary(int library)
{
	return g_oTheApp.GetRootTask()->IsLoadedMaterialLibrary(library);
}

// There is no park yet.
void jpog::SetParkVisible(bool)
{
}

bool jpog::IsNewPark()
{
	return true;
}

void jpog::FadeInHeadOfficeEvent(int type)
{
	AHeadOfficeGameEventDialog::FadeInEvent(static_cast<AHeadOfficeGameEventDialog::EventType>(type));
}

bool jpog::IsMissionRunning()
{
	return AMissionController::GetInstance()->IsMissionRunning();
}

bool jpog::IsMissionPaused()
{
	return AMissionController::GetInstance()->IsPaused();
}

bool jpog::IsCheatMode()
{
	return false;
}

void jpog::QueueGameEvent(GameEvent)
{
}

void jpog::QueueMovie(GameMovie, float, float)
{
}

void jpog::ShowHintMessage(const Toshi::TLString&)
{
}

bool jpog::IsMoneyIgnored()
{
	return false;
}

bool jpog::IsCheatActive(int)
{
	return false;
}

void jpog::ActivateCheat(int)
{
}

bool jpog::ProcessCheatCodeInput(const Toshi::TInputInterface::InputEvent*, AInputMap*)
{
	return false;
}

void jpog::ResetCheatCodeInput()
{
}

void jpog::ResetForNewGame()
{
}

void jpog::SetNewPark(bool)
{
}

void jpog::DisableGameSystems(unsigned int)
{
}

void jpog::EnableGameSystems(unsigned int)
{
}

void jpog::PlayMusic(int music, float fadeLength)
{
	AMusicManager::GetInstance()->PlayTrack(static_cast<AMusic::MUSICID>(music), AMusicManager::FLAG_AMBIENT_AFTER,
	                                        fadeLength, true);
}

bool jpog::IsMusicPlaying()
{
	return AMusicManager::GetInstance()->GetCurrentTrack() != AMusic::MUSICID_NONE;
}

void jpog::CreateFootstepSplash(const Toshi::TVector3&, const Toshi::TVector3&)
{
}

void jpog::CreateSparks(const Toshi::TVector3&)
{
}

// The states of the park and the mini games are not written yet (#116); nothing asks for them before there is a park.

ARootState* jpog::CreateDefaultState()
{
	return new ADefaultState;
}

ARootState* jpog::CreateSecurityCameraState(AUnitBuilding& building)
{
	return new ASecurityCameraState(&building);
}

ARootState* jpog::CreateTurretControlState(AUnitBuilding& building)
{
	return new ATurretControlState(&building);
}

ARootState* jpog::CreateScenarioState(bool)
{
	std::abort();
}

AMiniGameState* jpog::CreateMiniGameState(AUnit* unit, int type, bool canShoot)
{
	switch (type)
	{
	case AMiniGameController::MINI_GAME_RANGER_ATTACK:
		return new AMiniRgrAttackState(unit);
	case AMiniGameController::MINI_GAME_SAFARI:
	{
		auto* safari = new AMiniSafariState(unit);
		safari->CheatEnableShootMode(canShoot);
		return safari;
	}
	case AMiniGameController::MINI_GAME_BALLOON:
		return new AMiniBalloonState(unit);
	default:
		return nullptr;
	}
}

void jpog::RequestScreenCapture(int, int)
{
	std::abort();
}

jpog::ScreenCapture jpog::GetScreenCaptureState()
{
	std::abort();
}

void* jpog::GetScreenCaptureBuffer()
{
	std::abort();
}

void jpog::FreeScreenCaptureBuffer()
{
	std::abort();
}

void jpog::UseCameraManagerAsTarget(bool)
{
	std::abort();
}

// No saved games and no sounds in the park yet.

AFeatureInfo& jpog::GetFeatureInfo()
{
	return *g_oTheApp.GetRootTask()->GetFeatureInfo();
}

bool jpog::AreParkEventsDisabled()
{
	return false;
}

bool jpog::IsLoadingGame()
{
	return false;
}

void jpog::IncrementLoadingProgress(float)
{
}

TVector2 jpog::GetGUIScreenSize()
{
	const TGUIScreen* screen = GetGUIScreen();
	return TVector2(static_cast<float>(screen->GetWidth()), static_cast<float>(screen->GetHeight()));
}

TVector2 jpog::GetRenderScreenSize()
{
	const TRenderInterface::DisplayParams* params =
	    g_oTheApp.GetRootTask()->GetRenderInterface()->GetCurrentDisplayParams();
	return TVector2(static_cast<float>(static_cast<int>(params->uiWidth)),
	                static_cast<float>(static_cast<int>(params->uiHeight)));
}

void jpog::StopSound(int)
{
}

ACameraManager* jpog::GetCameraManager()
{
	return g_oTheApp.GetRootTask()->GetCameraManager();
}

AParticleSystem* jpog::GetParticleSystem()
{
	return g_oTheApp.GetRootTask()->GetParticleSystem();
}

ATarget* jpog::GetTarget()
{
	return nullptr;
}

ARootStateController& jpog::GetRootStateController()
{
	return *g_oTheApp.GetRootTask()->GetRootStateController();
}

// SimJP.exe 0x4846C0. The original sizes the free lists through inline access to their static
// members; the exported GetFreeList functions reach the same objects.
bool AApplication::OnCreate(int argc, char** const argv)
{
	TSystem::CreateCStringPoolExplicit("data/strpool.dat", 0x400, 12000);
	PProperties::GetFreeList().SetCapacity(5500);
	PProperties::GetFreeList().SetGrowSize(250);
	PProperties::PProperty::GetFreeList().SetCapacity(40000);
	PProperties::PProperty::GetFreeList().SetGrowSize(2000);
	TGUIWidgetAction::GetFreeList().SetCapacity(32);
	TLocalisedString::GetFreeList().SetCapacity(5000);
	TPooledCString::GetFreeList().SetCapacity(2000);
	TPooledWString::GetFreeList().SetCapacity(4000);
	TTextureResourceHAL::GetFreeList().SetCapacity(256);
	TIndexBlockResource::GetFreeList().SetCapacity(200);
	TVertexBlockResource::GetFreeList().SetCapacity(450);

	TSystem::GetLocale()->LoadInfo(TCString("Data/GUI/Locales/Locales.txt"));
	TMemory::DebugPrintHALMemInfo(nullptr);
	ALocale::SetMeasurementSystem(ALocale::MeasurementSystem_Metric);

	GetKernel()->LoadInterface(TCString("TGUIInterface"));
	GetKernel()->LoadInterface(TCString("PGUICore"));
	const_cast<TClass*>(TClass::Find("TGUIInterface", nullptr))->InitialiseStatic();

	m_pRenderTask = CreateRootTask(const_cast<char*>("RenderTask"));
	m_pUpdate3Task = CreateRootTask(const_cast<char*>("Update3"));
	m_pUpdate2Task = CreateRootTask(const_cast<char*>("Update2"));
	m_pUpdate1Task = CreateRootTask(const_cast<char*>("Update1"));
	m_pInputTask = CreateRootTask(const_cast<char*>("InputTask"));

	TScheduler* scheduler = GetKernel()->GetScheduler();
	m_pRootTask = static_cast<ARootTask*>(scheduler->CreateTask(ARootTask::m_sClass, m_pUpdate2Task));
	if (m_pRootTask != nullptr)
	{
		if (!m_pRootTask->Create())
			return false;
		m_pRootTask->Activate(true);
	}
	scheduler->Debug_PrintTaskTree();
	return TApplication::OnCreate(argc, argv);
}

// Creates, activates and names one of the top-level task groups.
ADummyTask* AApplication::CreateRootTask(char* name)
{
	auto* task = static_cast<ADummyTask*>(GetKernel()->GetScheduler()->CreateTask(ADummyTask::m_sClass, nullptr));
	task->Create();
	task->Activate(true);
	task->SetName(name);
	return task;
}

// SimJP.exe 0x484DC0. The tasks are only marked dying; the scheduler deletes them with the kernel
// when the application object goes away at process exit.
bool AApplication::OnDestroy()
{
	m_pRootTask->DestroyTask();
	m_pInputTask->DestroyTask();
	m_pRenderTask->DestroyTask();
	return true;
}

ARootTask* AApplication::GetRootTask() const
{
	return m_pRootTask;
}

ADummyTask* AApplication::GetInputRootTask()
{
	return m_pInputTask;
}

ADummyTask* AApplication::GetUpdate1RootTask()
{
	return m_pUpdate1Task;
}

ADummyTask* AApplication::GetUpdate2RootTask()
{
	return m_pUpdate2Task;
}

ADummyTask* AApplication::GetUpdate3RootTask()
{
	return m_pUpdate3Task;
}

ADummyTask* AApplication::GetRenderRootTask()
{
	return m_pRenderTask;
}

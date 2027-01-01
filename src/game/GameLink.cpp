// What the game code needs of the running game (ParkState.h, Ground.h, UnitLink.h), for jpog.exe: the root task, its
// game controller and the park's terrain. Without a park these functions do nothing or return a neutral value.

#include "game/AApplication.h"
#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/ACheatActivator.h"
#include "game/ADefaultState.h"
#include "game/ADummyTask.h"
#include "game/AGUIGameHUD.h"
#include "game/AGameController.h"
#include "game/AParkManager.h"
#include "game/AParticleSystem.h"
#include "game/ARenderer.h"
#include "game/ARootStateController.h"
#include "game/ARootTask.h"
#include "game/ASoundManager.h"
#include "game/ATarget.h"
#include "game/ColourCorrection.h"
#include "game/Ground.h"
#include "game/ParkState.h"
#include "game/RenderLink.h"
#include "game/StateLink.h"
#include "game/UnitLink.h"
#include "game/units/AUnitHatcheryDialog.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/render/TResource.h"
#include "toshi/render/TSceneObject.h"
#include "toshi/renderd3d/TRenderD3DInterface.h"
#include "toshi/terrain/TTerrainDecal.h"

using namespace Toshi;

namespace
{

// The numbers of AGameController's pictures (our names).
constexpr unsigned int MATERIAL_ROAD_CLEAN = 0;
constexpr unsigned int MATERIAL_ROAD_DIRTY = 1;
constexpr unsigned int MATERIAL_SAFARI_POINT = 4;
constexpr unsigned int LIGHTS_FLOCK = 7;
constexpr unsigned int HUD_UNIT_ICONS = 0x40000; // of AGUIGameHUD::HUDComponents

ARootTask& GetRootTask()
{
	return *g_oTheApp.GetRootTask();
}

// Null without a park.
AGameController* GetGameController()
{
	return GetRootTask().GetGameController();
}

ACheatActivator* GetCheatActivator()
{
	return GetGameController() == nullptr ? nullptr : GetGameController()->GetCheatActivator();
}

// How Direct3D changes the colours of the whole picture.
class Direct3DColours : public jpog::ColourCorrection
{
public:
	bool IsCapable() override { return Get()->IsCapableColourCorrection(); }
	bool IsEnabled() override { return Get()->IsColourCorrection(); }
	void Enable(bool enable) override { Get()->EnableColourCorrection(enable); }
	float GetBrightness() const override { return Get()->GetBrightness(); }
	void SetBrightness(float brightness) override { Get()->SetBrightness(brightness); }
	float GetContrast() const override { return Get()->GetContrast(); }
	void SetContrast(float contrast) override { Get()->SetContrast(contrast); }
	float GetGamma() const override { return Get()->GetGamma(); }
	void SetGamma(float gamma) override { Get()->SetGamma(gamma); }

private:
	static TRenderD3DInterface* Get() { return static_cast<TRenderD3DInterface*>(TRenderInterface::GetInterface()); }
};

} // namespace

jpog::ColourCorrection& jpog::GetColourCorrection()
{
	static Direct3DColours s_oColours;
	return s_oColours;
}

// The root task and its controllers.

bool jpog::IsParkDrawn()
{
	return GetRootTask().IsRenderWorld();
}

void jpog::QuitGame()
{
	g_oTheApp.Destroy();
}

void jpog::DrawFrame()
{
	constexpr float FRAME_TIME = 1.0f / 30.0f;
	GetRootTask().GetARenderer()->OnUpdate(FRAME_TIME);
}

void jpog::ShowLoadingMessage(const Toshi::TLString& message)
{
	GetRootTask().GetARenderer()->SetLoadingMessage(message);
}

Toshi::TTask* jpog::GetFirstUpdateTask()
{
	return g_oTheApp.GetUpdate1RootTask();
}

void jpog::SerialiseRootTask(ASaveData& data)
{
	GetRootTask().Serialise(data);
}

void jpog::DeserialiseRootTask(ASaveData& data)
{
	GetRootTask().Deserialise(data);
}

void jpog::LoadFrontEndController()
{
	GetRootTask().LoadFrontEndController();
}

void jpog::UnloadFrontEndController()
{
	GetRootTask().UnloadFrontEndController();
}

void jpog::LoadGameController()
{
	GetRootTask().LoadGameController();
}

void jpog::UnloadGameController()
{
	GetRootTask().UnloadGameController();
}

bool jpog::HasGameController()
{
	return GetGameController() != nullptr;
}

TRandom& jpog::GetGameRandom()
{
	return GetRootTask().GetRandom();
}

bool jpog::IsCheatMode()
{
	return GetRootTask().IsCheatMode();
}

bool jpog::IsLoadingGame()
{
	return GetRootTask().IsDeserialising();
}

void jpog::IncrementLoadingProgress(float amount)
{
	GetRootTask().IncrementLoadingProgress(amount, nullptr, -1);
}

void jpog::StopSound(int channel)
{
	GetRootTask().GetSoundSystem()->StopSound(channel);
}

void jpog::ShowHintMessage(const TLString& text)
{
	ARootState* state = GetRootStateController().GetState(ADefaultState::m_sClass);
	static_cast<ADefaultState*>(state)->GetHUDState().SetHintMessage(text, 0.0f);
}

bool jpog::AreUnitIconsShown()
{
	return (GetRootStateController().GetCurrentHUDState().GetHUD() & HUD_UNIT_ICONS) != 0;
}

TVector3 jpog::GetCameraPosition()
{
	return GetCameraManager()->GetActiveCamera()->GetPosition();
}

// The game controller.

ATarget* jpog::GetTarget()
{
	return GetGameController() == nullptr ? nullptr : GetGameController()->GetTarget();
}

void jpog::UseCameraManagerAsTarget(bool isUsed)
{
	if (GetGameController() != nullptr)
		GetGameController()->UseCameraManagerAsTarget(isUsed);
}

float jpog::GetWaterHeight()
{
	return GetGameController() == nullptr ? 0.0f : GetGameController()->GetWaterHeight();
}

void jpog::SetParkVisible(bool isVisible)
{
	if (GetGameController() != nullptr)
		GetGameController()->SetParkVisible(isVisible);
}

bool jpog::IsNewPark()
{
	return AGameController::IsInitialisePark();
}

void jpog::SetCheatMode(bool isCheatMode)
{
	GetRootTask().SetCheatMode(isCheatMode);
}

void jpog::SetNewPark(bool isNew)
{
	AGameController::SetInitialisePark(isNew);
}

void jpog::ResetForNewGame()
{
	ResetForNewGame(GetGameController());
}

void jpog::QueueGameEvent(GameEvent event)
{
	if (GetGameController() != nullptr)
		GetGameController()->QueueGameEventPopup(static_cast<AGameController::GAME_EVENT_POPUP>(event),
		                                         event == GAME_EVENT_PARK_OPENED);
}

void jpog::QueueMovie(GameMovie movie, float delay, float maxDelay)
{
	if (GetGameController() != nullptr)
		GetGameController()->QueueMovie(static_cast<AGameController::MOVIE>(movie), delay, maxDelay != 0.0f, maxDelay);
}

bool jpog::AreParkEventsDisabled()
{
	return GetGameController() != nullptr &&
	       GetGameController()->AreGameSystemsDisabled(AGameController::GAMESYSTEM_MAIL);
}

bool jpog::IsMoneyIgnored()
{
	return GetGameController() != nullptr &&
	       GetGameController()->AreGameSystemsDisabled(AGameController::GAMESYSTEM_ECONOMY);
}

void jpog::DisableGameSystems(unsigned int systems)
{
	if (GetGameController() != nullptr)
		GetGameController()->DisableGameSystems(systems);
}

void jpog::EnableGameSystems(unsigned int systems)
{
	if (GetGameController() != nullptr)
		GetGameController()->EnableGameSystems(systems);
}

bool jpog::IsCheatActive(int cheat)
{
	return GetCheatActivator() != nullptr &&
	       GetCheatActivator()->IsCheatActive(static_cast<ACheatActivator::Cheats>(cheat));
}

void jpog::ActivateCheat(int cheat)
{
	if (GetCheatActivator() != nullptr)
		GetCheatActivator()->ActivateCheat(static_cast<ACheatActivator::Cheats>(cheat));
}

bool jpog::ProcessCheatCodeInput(const TInputInterface::InputEvent* event, AInputMap* map)
{
	return GetCheatActivator() != nullptr && GetCheatActivator()->ProcessCheatCodeInput(event, map);
}

void jpog::ResetCheatCodeInput()
{
	if (GetCheatActivator() != nullptr)
		GetCheatActivator()->ResetCheatCodeInput();
}

// The scene and its pictures.

TMaterial* jpog::GetGameMaterial(unsigned int material)
{
	return GetGameController() == nullptr ? nullptr : GetGameController()->GetMaterial(material);
}

TTextureResource* jpog::GetGameTexture(unsigned int texture)
{
	return GetGameController() == nullptr ? nullptr : GetGameController()->GetTexture(texture);
}

TMaterial* jpog::GetRoadMaterial(RoadMaterial material)
{
	if (material == ROAD_INVALID)
		return GetGameController() == nullptr ? nullptr : GetGameController()->GetInvalidRoadMat();
	return GetGameMaterial(material == ROAD_DIRTY ? MATERIAL_ROAD_DIRTY : MATERIAL_ROAD_CLEAN);
}

TMaterial* jpog::GetSafariPointMaterial()
{
	return GetGameMaterial(MATERIAL_SAFARI_POINT);
}

// The dialog that needs it only opens in a park.
Toshi::TEmitter<AGameController, AGameController::FlushDinosaurModelsEvent>& jpog::GetFlushDinosaurModelsEmitter()
{
	return GetGameController()->GetFlushDinosaurModelsEmitter();
}

TLightingNode* jpog::GetSceneLights(SceneLights lights)
{
	return GetGameController() == nullptr ? nullptr : GetGameController()->GetSceneGraphGroup(lights);
}

TResource* jpog::GetSceneNode()
{
	return GetSceneNode(false, LIGHTS_DINOSAURS);
}

TResource* jpog::GetSceneNode(bool hasShadow, int kind)
{
	AGameController* controller = GetGameController();
	if (controller == nullptr)
		return nullptr;
	const auto group = static_cast<unsigned int>(kind);
	if (hasShadow)
		return controller->GetShadowingSceneGraphGroup(group);
	return controller->GetSceneGraphGroup(group);
}

TResource* jpog::GetFlockSceneNode()
{
	return GetSceneNode(true, LIGHTS_FLOCK);
}

TResource* jpog::GetAttachmentSceneNode()
{
	return GetSceneNode(true, LIGHTS_MODELS);
}

// The particles.

void jpog::CreateFootstepSplash(const TVector3& position, const TVector3& direction)
{
	// Quirk `footstep-splash`: an amount of 0, so there is no splash.
	if (const AAnimParticleLibrary::AAnimParticleSetting* setting = FindParticleSetting("Large_footstep"))
		CreateSplash(position, direction, *setting, 0.0f);
}

void jpog::CreateSparks(const TVector3& position)
{
	GetParticleSystem()->CreateSparkParticles(position, TVector3::VEC_NEGY, 0.38f, 1.88f, 11.4f, 1.0f);
}

// The park's terrain.

float jpog::GetGroundHeight(float x, float z)
{
	return AParkManager::GetTerrain()->GetHeight(x, z);
}

void jpog::PutOnGround(TVector3& position)
{
	AParkManager::GetTerrain()->GetHeight(position);
}

float jpog::GetDistanceToGround(const TVector3& origin, const TVector3& direction, float maxDistance)
{
	return AParkManager::GetTerrain()->CalcTerrainIntersectDist(origin, direction, maxDistance);
}

bool jpog::IsLineObstructed(const TVector3& from, const TVector3& to, float* visibility)
{
	const auto cell = [](float value) { return static_cast<unsigned int>(static_cast<int>(value)); };
	const bool skipsEnds = visibility != nullptr; // as the original's two callers do
	return AParkManager::GetTerrain()->IsLineObstructed(cell(from.x), cell(from.z), cell(to.x), cell(to.z), visibility,
	                                                    skipsEnds, skipsEnds);
}

APerlinNoise& jpog::GetNoiseTexture()
{
	return AParkManager::GetTerrain()->GetNoiseTexture();
}

TTerrainDecal* jpog::CreateDecal(TVector2 (&corners)[4], TVector2 (&uvs)[4], TMaterial* material,
                                 const TVector3& colour, int zBias, float alpha)
{
	return AParkManager::GetTerrain()->CreateDecal(TTerrainDecal::TYPE_SNAPPED, corners, uvs, 4, material, colour,
	                                               zBias, alpha, nullptr);
}

void jpog::DestroyDecal(TTerrainDecal* decal)
{
	if (decal != nullptr)
		AParkManager::GetTerrain()->DestroyDecal(decal);
}

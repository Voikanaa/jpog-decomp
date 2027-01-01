#include "game/ARenderer.h"

#include "game/AAnimationSystem.h"
#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/AGUIGameHUD.h"
#include "game/AGUIRenderObject.h"
#include "game/AGUISystem.h"
#include "game/AGameController.h"
#include "game/AMoviePlayer.h"
#include "game/AOptionLogic.h"
#include "game/AOptions.h"
#include "game/AParkManager.h"
#include "game/ARootStateController.h"
#include "game/ParkState.h"
#include "game/RenderLink.h"
#include "game/StateLink.h"
#include "game/UnitLink.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/time/THPTimer.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TCameraObject.h"
#include "toshi/render/TGFXFileObject.h"
#include "toshi/render/TRenderCapture.h"
#include "toshi/render/TRenderContext.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/render/TScene.h"
#include "toshi/render/TSceneObject.h"

#include <algorithm>
#include <cstddef>
#include <utility>

using namespace Toshi;

JPOG_DEFINE_CLASS(ARenderer, TTask)

const float ARenderer::ms_fSkyZMax = 1.0f;
const float ARenderer::ms_fSkyZMin = 0.0f;
const float ARenderer::ms_fMainZMax = 1.0f;
const float ARenderer::ms_fMainZMin = 0.0f;
const TMatrix44 ARenderer::ms_mLightDir(0.47f, -0.74f, 0.47f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                        0.0f, 0.0f, 0.0f, 0.0f);
const TMatrix44 ARenderer::ms_mLightCol(1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                        0.0f, 0.0f, 0.0f);

namespace
{

constexpr float REFLECTION_SIZE = 256.0f; // of the picture that the water reflects

TCameraObject& GetSceneCamera(TScene& scene)
{
	return *scene.GetDefaultCamera(TScene::DEFCAMERA_USER);
}

void SetUpCamera(TScene& scene, const ACamera& camera, const TMatrix44& transform, float farClip)
{
	TCameraObject& object = GetSceneCamera(scene);
	object.SetProjectionCentreX(camera.GetProjectionCentreX());
	object.SetProjectionCentreY(camera.GetProjectionCentreY());
	object.SetFOV(camera.GetFieldOfView());
	object.GetTransformObject()->SetMatrix(transform);
	object.SetFar(farClip);
}

// While a park is paused its scene stands still, but what is attached to the units can still move.
void UpdateParkScene(TScene& scene, float deltaTime)
{
	if (!AParkManager::GetParkManager()->IsPaused())
		scene.Update(deltaTime);
	jpog::GetAnimationSystem()->UpdateAttachments();
}

void DrawScene(TScene& scene, float deltaTime)
{
	scene.Begin();
	scene.Update(deltaTime);
	scene.Render();
	scene.End();
}

void SetUpViewport(TViewport& viewport, const TRenderInterface::DisplayParams& display, bool isCleared)
{
	viewport.SetX(0.0f);
	viewport.SetY(0.0f);
	viewport.SetWidth(static_cast<float>(static_cast<int>(display.uiWidth)));
	viewport.SetHeight(static_cast<float>(static_cast<int>(display.uiHeight)));
	viewport.SetMinZ(0.0f);
	viewport.SetMaxZ(1.0f);
	viewport.AllowBackgroundClear(isCleared);
	viewport.AllowDepthClear(isCleared);
}

} // namespace

TGenericPriList::TNode* jpog::RenderObjectList::GetNext(const AGUIRenderObject& object)
{
	return object.TGenericPriList::TNode::Next();
}

void jpog::RenderObjectList::Remove(AGUIRenderObject& object)
{
	object.TGenericPriList::TNode::Remove();
}

void jpog::RendererPasses::EnableReflection(TRenderInterface& renderer, bool isEnabled)
{
	ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	static_cast<TSkinShader*>(renderer.GetSystemResource(TRenderInterface::SYSRESOURCE_SHSKIN))
	    ->EnableRenderEnvMap(isEnabled);
	terrain.GetTerrainShader()->EnableRenderEnvMap(isEnabled);
	terrain.EnableRenderEnvMap(isEnabled);
	TGFXFileInstanceObject::sm_bForceLowLOD = isEnabled;
}

ARenderer::ARenderer() = default;
ARenderer::~ARenderer() = default;

bool ARenderer::OnCreate()
{
	TRenderInterface& renderer = *TRenderInterface::GetInterface();
	const TRenderInterface::DisplayParams& display = *renderer.GetCurrentDisplayParams();
	m_oOptionLoadListener.Connect(AOptions::GetOptions()->GetOptionLoadEmitter(), this, OnOptionLoad, 0);
	renderer.SetLightDirectionMatrix(ms_mLightDir);
	renderer.SetLightColourMatrix(ms_mLightCol);

	auto& scene = static_cast<TScene&>(*renderer.GetSystemResource(TRenderInterface::SYSRESOURCE_SCENE));
	scene.SetName("MainScene");
	m_pMainViewport = scene.CreateViewport("MainViewport", nullptr, true);
	SetUpViewport(*m_pMainViewport, display, false); // the sky is behind it
	GetSceneCamera(scene).SetViewport(m_pMainViewport);
	GetSceneCamera(scene).SetFOV(ACamera::DEFAULT_FIELDOFVIEW);

	m_pSkyScene = static_cast<TScene*>(renderer.CreateResource(&TScene::m_sClass, "SkyScene", nullptr));
	m_pSkyScene->Create();
	m_pSkyViewport = m_pSkyScene->CreateViewport("SkyViewport", nullptr, true);
	SetUpViewport(*m_pSkyViewport, display, true);
	m_pSkyViewport->SetBackgroundColour(0, 0, 0, 0xFF);
	GetSceneCamera(*m_pSkyScene).SetViewport(m_pSkyViewport);
	GetSceneCamera(*m_pSkyScene).SetFOV(ACamera::DEFAULT_FIELDOFVIEW);

	m_oRenderListener.Connect(&m_pMainViewport->GetRenderEmitter(), this, RenderHandler, -1);
	m_oRenderSkyListener.Connect(&m_pSkyViewport->GetRenderEmitter(), this, RenderSkyHandler, 0);
	return TTask::OnCreate();
}

void ARenderer::OnDestroy()
{
	m_oOptionLoadListener.Disconnect();
	m_oRenderListener.Disconnect();
	m_oRenderSkyListener.Disconnect();
	TTask::OnDestroy();
}

bool ARenderer::OnUpdate(float deltaTime)
{
	THPTimer timer;
	TRenderInterface& renderer = *jpog::GetRenderInterface();
	auto& scene = static_cast<TScene&>(*renderer.GetSystemResource(TRenderInterface::SYSRESOURCE_SCENE));
	const ACamera& camera = *jpog::GetCameraManager()->GetActiveCamera();
	const bool hasPark = jpog::IsParkDrawn();
	UpdateMovie(deltaTime);
	timer.Update();
	ThrowPreRenderEvents();
	if (!renderer.Update(deltaTime))
	{
		jpog::QuitGame();
		return true;
	}
	if (GetScheduler()->GetKernelInterface()->IsPaused())
		return false;

	TMatrix44 transform;
	transform.Identity();
	transform.SetFromQuaternion(camera.GetOrientation());
	if (m_pSkyScene != nullptr)
	{
		// The sky goes along with the camera, except for its height.
		transform.SetTranslate(0.0f, camera.GetPosition().y, 0.0f);
		SetUpCamera(*m_pSkyScene, camera, transform, m_fFarClip);
	}
	transform.SetTranslate(camera.GetPosition());

	renderer.BeginScene();
	const MoviePlayerState movie = RenderMovie(deltaTime);
	if (movie != MOVIE_PLAYING)
	{
		if (m_pSkyScene != nullptr)
			DrawScene(*m_pSkyScene, deltaTime);
		const bool hasReflection = hasPark && AParkManager::GetTerrain() != nullptr &&
		                           AParkManager::GetTerrain()->GetTerrainShader() != nullptr &&
		                           AParkManager::GetTerrain()->GetTerrainShader()->IsHighEndWater();
		if (hasReflection)
			jpog::RendererPasses::DrawReflection(*this, camera, transform, deltaTime);

		SetUpCamera(scene, camera, transform, m_fFarClip);
		m_pMainViewport->AllowDepthClear(false);
		scene.Begin();
		if (!hasPark)
			scene.Update(deltaTime);
		else if (!hasReflection) // which has updated it already
			UpdateParkScene(scene, deltaTime);
		// A park that isn't shown yet isn't drawn either.
		if (hasPark || !jpog::HasGameController())
			scene.Render();
		scene.End();
	}
	if (m_eCaptureState != CAPTURE_REQUESTED)
		jpog::RendererPasses::DrawGUI(*this, movie != MOVIE_PLAYING, deltaTime);
	renderer.EndScene();
	CheckScreenCapture(&renderer);
	timer.Update();
	m_fLastRenderTime = m_fCurrentRenderTime;
	m_fCurrentRenderTime = timer.GetDelta();
	return TTask::OnUpdate(deltaTime);
}

// The park upside down, as the water shows it.
void jpog::RendererPasses::DrawReflection(ARenderer& task, const ACamera& camera, const TMatrix44& transform,
                                          float deltaTime)
{
	TRenderInterface& renderer = *jpog::GetRenderInterface();
	auto& scene = static_cast<TScene&>(*renderer.GetSystemResource(TRenderInterface::SYSRESOURCE_SCENE));
	TViewport& viewport = *task.m_pMainViewport;
	const float width = viewport.GetWidth();
	const float height = viewport.GetHeight();
	const float pixelRatio = renderer.GetPixelAspectRatio();
	viewport.SetWidth(REFLECTION_SIZE);
	viewport.SetHeight(REFLECTION_SIZE);
	renderer.SetPixelAspectRatio(width / height);
	s_bIsReflection = true;
	EnableReflection(renderer, true);

	TMatrix44 mirrored;
	mirrored.Identity();
	mirrored.m[1][1] = -1.0f;
	mirrored.Multiply(transform);
	SetUpCamera(scene, camera, mirrored, task.m_fFarClip);
	viewport.AllowDepthClear(true);
	scene.Begin();
	UpdateParkScene(scene, deltaTime);
	scene.Render();
	scene.End();

	viewport.SetWidth(width);
	viewport.SetHeight(height);
	renderer.SetPixelAspectRatio(pixelRatio);
	s_bIsReflection = false;
	EnableReflection(renderer, false);
}

void jpog::RendererPasses::DrawGUI(ARenderer& task, bool hasObjects, float deltaTime)
{
	AGUISystem& gui = *AGUISystem::GetGUISystem();
	if (gui.GetScene(0) != nullptr)
		DrawScene(*gui.GetScene(0), deltaTime);
	if (hasObjects)
	{
		for (TGenericPriList::TNode* node = task.m_oRenderObjects.Begin(); node != task.m_oRenderObjects.End();)
		{
			auto& object = static_cast<AGUIRenderObject&>(*node);
			if (object.IsViewportVisible())
			{
				object.OnUpdate(deltaTime);
				object.OnRender(deltaTime);
			}
			node = jpog::RenderObjectList::GetNext(object);
		}
	}
	// What the GUI has in front of the objects.
	if (gui.GetScreen()->IsPaintContinued() && gui.GetScene(1) != nullptr)
		DrawScene(*gui.GetScene(1), deltaTime);
}

bool ARenderer::OnUpdateKernelPaused()
{
	jpog::GetRenderInterface()->Update(0.0f);
	return TTask::OnUpdateKernelPaused();
}

void ARenderer::InitialiseWindow()
{
}

void ARenderer::SetLoadingMessage(TLString message)
{
	constexpr float FRAME_TIME = 1.0f / 30.0f;
	jpog::GetRootStateController().GetCurrentHUDState().SetStatusMessage(message);
	OnUpdate(FRAME_TIME);
}

void ARenderer::UpdateMovie(float deltaTime)
{
	AMoviePlayer* player = jpog::GetMoviePlayer();
	if (player != nullptr && player->IsMoviePlaying())
		player->Update(deltaTime);
}

ARenderer::MoviePlayerState ARenderer::RenderMovie(float)
{
	AMoviePlayer* player = jpog::GetMoviePlayer();
	if (player == nullptr || !player->IsMoviePlaying())
		return MOVIE_STOPPED;
	player->Render_BackBufferBlit();
	return MOVIE_PLAYING;
}

void ARenderer::RenderSea(TTerrainSection*)
{
}

TWaterShader* ARenderer::GetWaterShader()
{
	return m_pWaterShader;
}

TViewport* ARenderer::GetViewport()
{
	return m_pMainViewport;
}

TEmitter<ARenderer, ARenderer::PreRenderEvent>& ARenderer::GetPreRenderEmitter()
{
	return m_oPreRenderEmitter;
}

void ARenderer::ThrowPreRenderEvents()
{
	PreRenderEvent event;
	m_oPreRenderEmitter.Throw(&event);
}

void ARenderer::AddRenderObject(AGUIRenderObject* object, int order)
{
	m_oRenderObjects.Insert(object, order);
}

void ARenderer::RemoveRenderObject(AGUIRenderObject* object)
{
	jpog::RenderObjectList::Remove(*object);
}

float ARenderer::GetFarClip()
{
	return m_fFarClip;
}

float ARenderer::SetFarClip(float farClip)
{
	return std::exchange(m_fFarClip, farClip);
}

void ARenderer::SetBackgroundColour(unsigned char red, unsigned char green, unsigned char blue)
{
	if (m_pSkyViewport != nullptr)
		m_pSkyViewport->SetBackgroundColour(red, green, blue, 0xFF);
	if (m_pMainViewport != nullptr)
		m_pMainViewport->SetBackgroundColour(red, green, blue, 0xFF);
}

float ARenderer::GetLastRenderTime()
{
	return m_fLastRenderTime;
}

float ARenderer::GetCurrentRenderTime()
{
	return m_fCurrentRenderTime;
}

// Places in the park and on the screen.

void ARenderer::ConvertToScreenCoords(TVector3& position)
{
	constexpr float NOWHERE = -100.0f;
	const TRenderContext& context = *m_pMainViewport->GetRenderContext();
	const TRenderContext::PROJECTIONPARAMS& projection = context.GetProjectionParameters();
	TVector3 view;
	TMatrix44::TransformVector(view, context.GetWorldViewMatrix(), position);
	if (!(view.z >= projection.fNearClip))
	{
		position.x = NOWHERE;
		position.y = NOWHERE;
		return;
	}
	const float scale = 1.0f / view.z;
	const float x = view.x * scale * projection.fProjX + projection.fCentreX;
	const float y = scale * view.y * projection.fProjY + projection.fCentreY;
	// From pixels to the GUI's units.
	const TRenderInterface::DisplayParams& display = *jpog::GetRenderInterface()->GetCurrentDisplayParams();
	const float ratio =
	    static_cast<float>(jpog::GetGUIScreen()->GetWidth()) / static_cast<float>(static_cast<int>(display.uiWidth));
	position.x = x * ratio;
	position.y = ratio * y;
}

bool ARenderer::ConvertToScreenCoords(const ACamera* camera, const TVector3& position, TVector2& screen)
{
	const TRenderContext::PROJECTIONPARAMS& projection = m_pMainViewport->GetRenderContext()->GetProjectionParameters();
	TMatrix44 transform;
	transform.SetFromQuaternion(camera->GetOrientation());
	transform.SetTranslate(camera->GetPosition());
	transform.InvertOrthogonal();
	TVector3 view;
	TMatrix44::TransformVector(view, transform, position);
	const float scale = 1.0f / view.z;
	screen.x = view.x * scale * projection.fProjX + projection.fCentreX;
	screen.y = scale * view.y * projection.fProjY + projection.fCentreY;
	return view.z >= projection.fNearClip && view.z <= projection.fFarClip;
}

void ARenderer::ConvertBBoxToScreenCoords(const TVector3& centre, float radius, float& left, float& top, float& width,
                                          float& height)
{
	constexpr float MIN_RADIUS = 4.0f;
	const float rotation = jpog::GetCameraManager()->GetActiveCamera()->GetRotation();
	TVector3 side = TVector3::VEC_POSX;
	side.Multiply(std::max(radius, MIN_RADIUS));
	side.RotateY(rotation + TMath::PI);
	TVector3 first = centre;
	TVector3 second = centre;
	first.Add(side);
	second.Subtract(side);
	ConvertToScreenCoords(first);
	ConvertToScreenCoords(second);
	width = -first.x + second.x;
	height = width;
	left = first.x;
	top = -(height / 2.0f) + first.y;
}

void ARenderer::ConvertScreenCoordsToWorldCoords(const ACamera* camera, const TVector2& screen, TVector3& origin,
                                                 TVector3& direction)
{
	ConvertScreenCoordsToWorldCoords(camera->GetPosition(), camera->GetOrientation(), screen, origin, direction);
}

void ARenderer::ConvertScreenCoordsToWorldCoords(const TVector3& position, const TQuaternion& orientation,
                                                 const TVector2& screen, TVector3& origin, TVector3& direction)
{
	const TRenderContext::PROJECTIONPARAMS& projection = m_pMainViewport->GetRenderContext()->GetProjectionParameters();
	const TVector3 ray((-projection.fCentreX + screen.x) / projection.fProjX,
	                   (-projection.fCentreY + screen.y) / projection.fProjY, 1.0f);
	TMatrix44 transform;
	transform.SetFromQuaternion(orientation);
	transform.SetTranslate(position);
	TMatrix44::TransformVector(direction, transform, ray);
	TMatrix44::TransformVector(origin, transform, TVector3::VEC_ZERO);
	direction.Subtract(origin);
	direction.Normalise();
}

// Copies of the picture.

bool ARenderer::RequestScreenCapture(unsigned int width, unsigned int height)
{
	m_uiCaptureWidth = width;
	m_uiCaptureHeight = height;
	if (m_eCaptureState != CAPTURE_NONE && m_pCapture != nullptr)
	{
		m_pCapture->Destroy();
		jpog::GetRenderInterface()->DestroyCapture(m_pCapture);
		m_pCapture = nullptr;
	}
	m_eCaptureState = CAPTURE_REQUESTED;
	return true;
}

void ARenderer::CheckScreenCapture(TRenderInterface* renderer)
{
	if (m_eCaptureState == CAPTURE_REQUESTED)
	{
		m_pCapture = renderer->CreateCapture();
		m_pCapture->Create(static_cast<TRenderCapture::FORMAT>(0), static_cast<int>(m_uiCaptureWidth),
		                   static_cast<int>(m_uiCaptureHeight));
		m_pCapture->Request();
		m_eCaptureState = CAPTURE_PENDING;
	}
	else if (m_eCaptureState == CAPTURE_PENDING && m_pCapture->Poll())
	{
		m_eCaptureState = CAPTURE_READY;
		const std::size_t size = std::size_t{m_uiCaptureWidth} * m_uiCaptureHeight * 4;
		m_pCaptureBuffer = std::make_unique<unsigned char[]>(size);
		TSystem::MemCopy(m_pCaptureBuffer.get(), m_pCapture->ObtainBuffer(), static_cast<unsigned int>(size));
		m_pCapture->Destroy();
		renderer->DestroyCapture(m_pCapture);
		m_pCapture = nullptr;
	}
}

bool ARenderer::IsScreenCaptureReady()
{
	return m_eCaptureState == CAPTURE_READY;
}

bool ARenderer::DidScreenCaptureFail()
{
	return m_eCaptureState == CAPTURE_FAILED;
}

unsigned char* ARenderer::GetScreenCaptureBuffer()
{
	return m_pCaptureBuffer.get();
}

void ARenderer::FreeScreenCaptureBuffer()
{
	m_pCaptureBuffer.reset();
	m_eCaptureState = CAPTURE_NONE;
}

// The options.

bool TSTDCALL ARenderer::OnOptionLoad(ARenderer* renderer, AOptions* options, AOptionLoadEvent*)
{
	renderer->DeserialiseOptions(*options);
	renderer->SerialiseOptions(*options);
	return true;
}

namespace
{

struct LevelOption
{
	const char* name;
	AOptionLogic::OPTION option;
};

const LevelOption kLevelOptions[] = {
    {"ScreenResolution", AOptionLogic::OPTION_SCREENRES},  {"TextureQuality", AOptionLogic::OPTION_TEXTUREQUALITY},
    {"TerrainDetail", AOptionLogic::OPTION_TERRAINDETAIL}, {"TerrainQuality", AOptionLogic::OPTION_TERRAINQUALITY},
    {"ModelQuality", AOptionLogic::OPTION_MODELQUALITY},   {"Effects", AOptionLogic::OPTION_EFFECTS},
    {"DrawDistance", AOptionLogic::OPTION_DRAWDISTANCE},
};

const LevelOption kFlagOptions[] = {
    {"Grass", AOptionLogic::OPTION_GRASS},
    {"WaterReflection", AOptionLogic::OPTION_WATERREFLECTION},
};

} // namespace

bool ARenderer::SerialiseOptions(AOptions& options)
{
	const TRenderInterface::DisplayParams* params = jpog::GetRenderInterface()->GetCurrentDisplayParams();
	// Saved as signed here (ARootTask::SerialiseOptions saves them unsigned).
	const int width = static_cast<int>(params->uiWidth);
	const int height = static_cast<int>(params->uiHeight);
	options.PutOption("ScreenWidth", width);
	options.PutOption("ScreenHeight", height);
	options.PutOption("ScreenWindowed", params->bWindowed);
	AOptionLogic logic;
	for (const LevelOption& level : kLevelOptions)
	{
		AOptionLogic::LMH value;
		if (logic.GetOption(level.option, value))
		{
			const int stored = value;
			options.PutOption(level.name, stored);
		}
	}
	for (const LevelOption& flag : kFlagOptions)
	{
		bool value;
		if (logic.GetOption(flag.option, value))
			options.PutOption(flag.name, value);
	}
	return true;
}

bool ARenderer::DeserialiseOptions(AOptions& options)
{
	AOptionLogic logic;
	for (const LevelOption& level : kLevelOptions)
	{
		int value;
		if (options.GetOption(level.name, value))
			logic.SetOption(level.option, static_cast<AOptionLogic::LMH>(value));
	}
	for (const LevelOption& flag : kFlagOptions)
	{
		bool value;
		if (options.GetOption(flag.name, value))
			logic.SetOption(flag.option, value);
	}
	return true;
}

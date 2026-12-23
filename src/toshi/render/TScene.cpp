#include "toshi/render/TScene.h"

#include "toshi/render/DefineClass.h"
#include "toshi/render/SceneChildren.h"
#include "toshi/render/TRenderInterface.h"

namespace Toshi
{

JPOG_DEFINE_CLASS(TScene, TResource)

TScene::TScene()
    : m_uiOtherResources(0), m_aUnknown34{}, m_bInScene(false), m_uiSceneStamp(0), m_fDeltaTime(0.0f),
      m_fAbsoluteTime(0.0f), m_pViewportRoot(nullptr), m_apDefaultCameras{}, m_pCurrentCamera(nullptr),
      m_oAmbientColour(1.0f, 1.0f, 1.0f, 0.0f)
{
	m_oRenderMatrixStack.Reset().Identity();
}

TScene::~TScene() = default;

bool TScene::Create()
{
	TResource* viewports = GetRenderer()->CreateResource(&TNullResource::m_sClass, "ViewportNULL", this);
	m_pViewportRoot = static_cast<TNullSceneResource*>(
	    GetRenderer()->CreateResource(&TNullSceneResource::m_sClass, "Viewports", viewports));
	static constexpr const char* CAMERA_NAMES[NUM_DEFCAMERAS] = {"CamLeft", "CamRight", "CamTop", "CamBottom",
	                                                             "CamUser"};
	for (int i = 0; i < NUM_DEFCAMERAS; ++i)
		m_apDefaultCameras[i] = CreateCamera(CAMERA_NAMES[i], this);
	return TResource::Create();
}

TCameraObject* TScene::CreateCamera(const char* name, TResource* parent)
{
	auto* camera = static_cast<TCameraObject*>(
	    GetRenderer()->CreateResource(&TCameraObject::m_sClass, name, parent != nullptr ? parent : this));
	camera->Create();
	return camera;
}

TViewport* TScene::CreateViewport(const char* name, TResource* parent, bool defaultHandlers)
{
	auto* viewport = static_cast<TViewport*>(
	    GetRenderer()->CreateResource(&TViewport::m_sClass, name, parent != nullptr ? parent : m_pViewportRoot));
	viewport->Create(defaultHandlers);
	return viewport;
}

bool TScene::Begin()
{
	m_bInScene = true;
	m_oRenderMatrixStack.Reset().Identity();
	++m_uiSceneStamp;
	return true;
}

bool TScene::Update(float deltaTime)
{
	if (m_bInScene)
	{
		m_fDeltaTime = deltaTime;
		m_fAbsoluteTime += deltaTime;
		ForEachSceneChild(*this, [&](TSceneObject& child) { child.Update(*this); });
	}
	return true;
}

bool TScene::Render()
{
	if (m_bInScene)
	{
		m_pCurrentCamera = nullptr;
		m_pViewportRoot->Render(*this);
	}
	return true;
}

bool TScene::End()
{
	m_bInScene = false;
	return true;
}

bool TScene::RenderScene()
{
	if (m_bInScene && GetRenderer()->GetCurrentRenderContext() != nullptr)
		ForEachSceneChild(*this, [&](TSceneObject& child) { child.Render(*this); });
	return true;
}

bool TScene::Recurse(float)
{
	ForEachSceneChild(*this, [&](TSceneObject& child) { child.Recurse(*this); });
	return true;
}

float TScene::GetDeltaTime() const
{
	return m_fDeltaTime;
}

float TScene::GetAbsoluteTime() const
{
	return m_fAbsoluteTime;
}

unsigned int TScene::GetSceneStamp()
{
	return m_uiSceneStamp;
}

TNullSceneResource* TScene::GetViewportRoot()
{
	return m_pViewportRoot;
}

TCameraObject* TScene::GetDefaultCamera(DEFCAMERA camera)
{
	return m_apDefaultCameras[camera];
}

TCameraObject* TScene::GetCurrentCamera()
{
	return m_pCurrentCamera;
}

void TScene::SetCurrentCamera(TCameraObject* camera)
{
	m_pCurrentCamera = camera;
}

TStack<TMatrix44, 20>& TScene::GetRenderMatrixStack()
{
	return m_oRenderMatrixStack;
}

const TVector4& TScene::GetAmbientColour() const
{
	return m_oAmbientColour;
}

void TScene::GetAmbientColour(TVector4& colour) const
{
	colour = m_oAmbientColour;
}

void TScene::SetAmbientColour(const TVector4& colour)
{
	m_oAmbientColour = colour;
}

void TScene::SetAmbientColour(float red, float green, float blue)
{
	m_oAmbientColour.Set(red, green, blue, 0.0f);
}

} // namespace Toshi

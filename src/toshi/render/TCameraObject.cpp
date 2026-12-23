#include "toshi/render/TCameraObject.h"

#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TRenderContext.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/render/TScene.h"

#include <cmath>
#include <utility>

namespace Toshi
{

JPOG_DEFINE_CLASS(TCameraObject, TSceneObject)

// ---------------------------------------------------------------------------------------------
// TCameraViewportHandler
// ---------------------------------------------------------------------------------------------

TCameraViewportHandler::TCameraViewportHandler(TCameraObject& camera) : m_pCamera(&camera)
{
}

TCameraViewportHandler::TCameraViewportHandler(const TCameraViewportHandler& other) = default;
TCameraViewportHandler::~TCameraViewportHandler() = default;

TCameraObject& TCameraViewportHandler::GetCamera()
{
	return *m_pCamera;
}

TRenderInterface* TCameraViewportHandler::GetRenderer()
{
	const TViewport* viewport = m_pCamera->GetViewport();
	return viewport != nullptr ? viewport->GetRenderer() : nullptr;
}

void TCameraViewportHandler::ConnectEventHandlers()
{
	TViewport* viewport = m_pCamera->GetViewport();
	if (viewport == nullptr)
		return;
	m_oUpdateListener.Connect(&viewport->GetUpdateEmitter(), this, OnUpdateEvent, 0);
	m_oBeginRenderListener.Connect(&viewport->GetBeginRenderEmitter(), this, OnBeginRenderEvent, 0);
	m_oRenderListener.Connect(&viewport->GetRenderEmitter(), this, OnRenderEvent, 0);
	m_oEndRenderListener.Connect(&viewport->GetEndRenderEmitter(), this, OnEndRenderEvent, 0);
}

void TCameraViewportHandler::DisconnectEventHandlers()
{
	m_oUpdateListener.Disconnect();
	m_oBeginRenderListener.Disconnect();
	m_oRenderListener.Disconnect();
	m_oEndRenderListener.Disconnect();
}

bool TCameraViewportHandler::OnUpdateEvent(TCameraViewportHandler*, TViewport*, TViewport::UpdateEvent*)
{
	return true;
}

// Sets the projection and the matrices of the viewport's render context.
bool TCameraViewportHandler::OnBeginRenderEvent(TCameraViewportHandler* handler, TViewport* viewport,
                                                TViewport::BeginRenderEvent*)
{
	TCameraObject& camera = handler->GetCamera();
	if (!camera.IsEnabled())
		return true;
	TRenderContext& context = *viewport->GetRenderContext();
	const TRenderContext::VIEWPORTPARAMS& size = context.GetViewportParameters();
	const bool isPerspective = camera.GetProjType() == TCameraObject::PROJTYPE_PERSPECTIVE;
	TRenderContext::PROJECTIONPARAMS params;
	params.fCentreX = camera.GetProjectionCentreX() * size.fWidth;
	params.fCentreY = camera.GetProjectionCentreY() * size.fHeight;

	const bool isHorizontal = camera.GetFOVMode() == TCameraObject::FOVMODE_HORIZONTAL;
	const float halfSize = 0.5f * (isHorizontal ? size.fWidth : size.fHeight);
	const float halfAngle = camera.GetFOV() * 0.5f;
	// The original divides by the unrounded tangent.
	params.fProjX = static_cast<float>(halfSize / std::tan(static_cast<double>(halfAngle)));
	params.fProjY = params.fProjX;
	if (isPerspective)
	{
		const float aspectRatio = TRenderInterface::GetRenderer()->GetPixelAspectRatio();
		if (isHorizontal)
			params.fProjY *= aspectRatio;
		else
			params.fProjX /= aspectRatio;
	}
	params.fNearClip = camera.GetNear();
	params.fFarClip = camera.GetFar();
	context.SetProjectionParameters(params);
	if (isPerspective || camera.GetProjType() == TCameraObject::PROJTYPE_ORTHOGRAPHIC)
		context.SetProjType(static_cast<TRenderContext::PROJTYPE>(camera.GetProjType()));

	TMatrix44 worldView;
	camera.GetTransformObject()->GetLocalMatrix(worldView);
	worldView.InvertOrthogonal();
	context.SetWorldViewMatrix(worldView);
	context.SetModelViewMatrix(worldView);
	context.Update();
	return true;
}

// Draws the scene with this camera.
bool TCameraViewportHandler::OnRenderEvent(TCameraViewportHandler* handler, TViewport* viewport,
                                           TViewport::RenderEvent* event)
{
	TCameraObject& camera = handler->GetCamera();
	if (!camera.IsEnabled())
		return true;
	TScene& scene = *event->m_pScene;
	scene.GetRenderMatrixStack().Push(viewport->GetRenderContext()->GetWorldViewMatrix());
	TCameraObject* old = scene.GetCurrentCamera();
	scene.SetCurrentCamera(&camera);
	scene.RenderScene();
	scene.SetCurrentCamera(old);
	scene.GetRenderMatrixStack().Pop();
	return true;
}

bool TCameraViewportHandler::OnEndRenderEvent(TCameraViewportHandler* handler, TViewport*, TViewport::EndRenderEvent*)
{
	if (handler->GetCamera().IsEnabled())
		handler->GetRenderer()->FlushShaders();
	return true;
}

// ---------------------------------------------------------------------------------------------
// TCameraObject
// ---------------------------------------------------------------------------------------------

namespace
{

constexpr float RADIANS_PER_PI_DEGREE = 0.0055555556900799274f; // 1 / 180

float ClampToOne(float value)
{
	const float upper = 1.0f >= value ? value : 1.0f;
	return upper >= 0.0f ? upper : 0.0f;
}

} // namespace

TCameraObject::TCameraObject()
    : m_oHandler(*this), m_fNear(1.0f), m_fFar(100.0f), m_fFOV(TMath::PI * RADIANS_PER_PI_DEGREE * 90.0f),
      m_eFOVMode(FOVMODE_HORIZONTAL), m_eProjType(PROJTYPE_PERSPECTIVE), m_fProjectionCentreX(0.5f),
      m_fProjectionCentreY(0.5f), m_pTransformObject(nullptr), m_pLookatTarget(nullptr), m_pViewport(nullptr),
      m_bEnabled(true)
{
}

TCameraObject::~TCameraObject() = default;

bool TCameraObject::Create()
{
	m_pTransformObject =
	    static_cast<TTransformObject*>(GetRenderer()->CreateResource(&TTransformObject::m_sClass, nullptr, Parent()));
	m_pTransformObject->Create();
	SetParent(m_pTransformObject);
	return TResource::Create();
}

void TCameraObject::OnDestroy()
{
}

TViewport* TCameraObject::GetViewport() const
{
	return m_pViewport;
}

TViewport* TCameraObject::SetViewport(TViewport* viewport)
{
	if (m_pViewport != nullptr)
		m_oHandler.DisconnectEventHandlers();
	m_pViewport = viewport;
	if (viewport != nullptr)
		m_oHandler.ConnectEventHandlers();
	return m_pViewport;
}

TTransformObject* TCameraObject::GetTransformObject()
{
	return m_pTransformObject;
}

TSceneObject* TCameraObject::SetLookatTarget(TSceneObject* target)
{
	return std::exchange(m_pLookatTarget, target);
}

float TCameraObject::GetNear()
{
	return m_fNear;
}

float TCameraObject::SetNear(float distance)
{
	return std::exchange(m_fNear, distance);
}

float TCameraObject::GetFar()
{
	return m_fFar;
}

float TCameraObject::SetFar(float distance)
{
	return std::exchange(m_fFar, distance);
}

float TCameraObject::GetFOV()
{
	return m_fFOV;
}

float TCameraObject::SetFOV(float angle)
{
	const float minimum = RADIANS_PER_PI_DEGREE * TMath::PI;
	const float maximum = RADIANS_PER_PI_DEGREE * TMath::PI * 180.0f;
	if (minimum >= angle)
		angle = minimum;
	return std::exchange(m_fFOV, maximum > angle ? angle : maximum);
}

TCameraObject::FOVMODE TCameraObject::GetFOVMode()
{
	return m_eFOVMode;
}

TCameraObject::FOVMODE TCameraObject::SetFOVMode(FOVMODE mode)
{
	return std::exchange(m_eFOVMode, mode);
}

float TCameraObject::GetProjectionCentreX()
{
	return m_fProjectionCentreX;
}

float TCameraObject::SetProjectionCentreX(float x)
{
	return std::exchange(m_fProjectionCentreX, ClampToOne(x));
}

float TCameraObject::GetProjectionCentreY()
{
	return m_fProjectionCentreY;
}

float TCameraObject::SetProjectionCentreY(float y)
{
	return std::exchange(m_fProjectionCentreY, ClampToOne(y));
}

TCameraObject::PROJTYPE TCameraObject::GetProjType()
{
	return m_eProjType;
}

void TCameraObject::SetProjType(PROJTYPE type)
{
	m_eProjType = type;
}

bool TCameraObject::IsEnabled()
{
	return m_bEnabled;
}

bool TCameraObject::Enable(bool enable)
{
	return std::exchange(m_bEnabled, enable);
}

} // namespace Toshi

#include "toshi/render/TViewport.h"

#include "toshi/render/DefineClass.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/render/TScene.h"

#include <utility>

namespace Toshi
{

JPOG_DEFINE_CLASS(TViewport, TSceneObject)

// ---------------------------------------------------------------------------------------------
// Events and handlers
// ---------------------------------------------------------------------------------------------

TViewport::BeginUpdateEvent::BeginUpdateEvent() : m_iUnknown(0)
{
}
TViewport::UpdateEvent::UpdateEvent() : m_iUnknown(0)
{
}
TViewport::EndUpdateEvent::EndUpdateEvent() : m_iUnknown(0)
{
}
TViewport::BeginRenderEvent::BeginRenderEvent() : m_iUnknown(0)
{
}
TViewport::EndRenderEvent::EndRenderEvent() : m_iUnknown(0)
{
}
TViewport::RenderEvent::RenderEvent(TScene& scene) : m_pScene(&scene)
{
}

TViewport::BeginUpdateEvent& TViewport::BeginUpdateEvent::operator=(const BeginUpdateEvent& other) = default;
TViewport::UpdateEvent& TViewport::UpdateEvent::operator=(const UpdateEvent& other) = default;
TViewport::EndUpdateEvent& TViewport::EndUpdateEvent::operator=(const EndUpdateEvent& other) = default;
TViewport::BeginRenderEvent& TViewport::BeginRenderEvent::operator=(const BeginRenderEvent& other) = default;
TViewport::EndRenderEvent& TViewport::EndRenderEvent::operator=(const EndRenderEvent& other) = default;
TViewport::RenderEvent::RenderEvent(const RenderEvent& other) = default;

TViewport::THandler::THandler(TViewport& viewport) : m_pViewport(&viewport)
{
	viewport.AddHandler(*this);
}

TViewport::THandler::THandler(const THandler& other) = default;
TViewport::THandler::~THandler() = default;

TViewport& TViewport::THandler::GetViewport()
{
	return *m_pViewport;
}

// ---------------------------------------------------------------------------------------------
// TViewport
// ---------------------------------------------------------------------------------------------

namespace
{

// A viewport without a size gets the display's.
void FitToDisplay(TViewport& viewport)
{
	TRenderInterface* renderer = viewport.GetRenderer();
	if (renderer == nullptr)
		return;
	if (viewport.GetWidth() < 0.0f)
		viewport.SetWidth(static_cast<float>(renderer->GetCurrentDevice()->GetMode()->GetWidth()));
	if (viewport.GetHeight() < 0.0f)
		viewport.SetHeight(static_cast<float>(renderer->GetCurrentDevice()->GetMode()->GetHeight()));
}

template <class Event> void ThrowEvent(TEmitter<TViewport, Event>& emitter)
{
	Event event;
	emitter.Throw(&event);
}

float SetParameter(TViewport& viewport, float TRenderContext::VIEWPORTPARAMS::* parameter, float value)
{
	TRenderContext* context = viewport.GetRenderContext();
	TRenderContext::VIEWPORTPARAMS params = context->GetViewportParameters();
	const float old = std::exchange(params.*parameter, value);
	context->SetViewportParameters(params);
	ThrowEvent(viewport.GetChangeEmitter());
	return old;
}

} // namespace

TViewport::TViewport()
    : m_pRenderContext(nullptr), m_oBeginUpdateEmitter(this), m_oUpdateEmitter(this), m_oEndUpdateEmitter(this),
      m_oBeginRenderEmitter(this), m_oRenderEmitter(this), m_oEndRenderEmitter(this), m_oDestroyEmitter(this),
      m_oChangeEmitter(this), m_aBackgroundColour{}, m_bAllowBackgroundClear(true), m_bAllowDepthClear(true),
      m_bDefaultBeginRender(true), m_bEnabled(true)
{
}

TViewport::~TViewport()
{
	DeleteHandlers();
	delete m_pRenderContext;
}

bool TViewport::Create(bool defaultHandlers)
{
	m_pRenderContext = GetRenderer()->CreateRenderContext();
	SetWidth(-1.0f);
	SetHeight(-1.0f);
	if (defaultHandlers)
		GetRenderer()->ConnectDefaultViewportHandlers(*this);
	return TResource::Create();
}

bool TViewport::Update(TScene& scene)
{
	if (m_bEnabled)
	{
		FitToDisplay(*this);
		ThrowEvent(m_oBeginUpdateEmitter);
		ThrowEvent(m_oUpdateEmitter);
		ThrowEvent(m_oEndUpdateEmitter);
	}
	return TSceneObject::Update(scene);
}

bool TViewport::Render(TScene& scene)
{
	if (m_bEnabled)
	{
		FitToDisplay(*this);
		TRenderContext* old = GetRenderer()->GetCurrentRenderContext();
		GetRenderer()->SetCurrentRenderContext(m_pRenderContext);
		m_pRenderContext->SetAmbientColour(scene.GetAmbientColour());
		ThrowEvent(m_oBeginRenderEmitter);
		RenderEvent event(scene);
		m_oRenderEmitter.Throw(&event);
		ThrowEvent(m_oEndRenderEmitter);
		GetRenderer()->SetCurrentRenderContext(old);
	}
	return TSceneObject::Render(scene);
}

float TViewport::GetX()
{
	return m_pRenderContext->GetViewportParameters().fX;
}

float TViewport::GetY()
{
	return m_pRenderContext->GetViewportParameters().fY;
}

float TViewport::GetWidth()
{
	return m_pRenderContext->GetViewportParameters().fWidth;
}

float TViewport::GetHeight()
{
	return m_pRenderContext->GetViewportParameters().fHeight;
}

float TViewport::GetMinZ()
{
	return m_pRenderContext->GetViewportParameters().fMinZ;
}

float TViewport::GetMaxZ()
{
	return m_pRenderContext->GetViewportParameters().fMaxZ;
}

float TViewport::SetX(float x)
{
	return SetParameter(*this, &TRenderContext::VIEWPORTPARAMS::fX, x);
}

float TViewport::SetY(float y)
{
	return SetParameter(*this, &TRenderContext::VIEWPORTPARAMS::fY, y);
}

float TViewport::SetWidth(float width)
{
	return SetParameter(*this, &TRenderContext::VIEWPORTPARAMS::fWidth, width);
}

float TViewport::SetHeight(float height)
{
	return SetParameter(*this, &TRenderContext::VIEWPORTPARAMS::fHeight, height);
}

float TViewport::SetMinZ(float z)
{
	return SetParameter(*this, &TRenderContext::VIEWPORTPARAMS::fMinZ, z);
}

float TViewport::SetMaxZ(float z)
{
	return SetParameter(*this, &TRenderContext::VIEWPORTPARAMS::fMaxZ, z);
}

void TViewport::GetBackgroundColour(unsigned char& red, unsigned char& green, unsigned char& blue, unsigned char& alpha)
{
	red = m_aBackgroundColour[0];
	green = m_aBackgroundColour[1];
	blue = m_aBackgroundColour[2];
	alpha = m_aBackgroundColour[3];
}

void TViewport::SetBackgroundColour(unsigned char red, unsigned char green, unsigned char blue, unsigned char alpha)
{
	m_aBackgroundColour[0] = red;
	m_aBackgroundColour[1] = green;
	m_aBackgroundColour[2] = blue;
	m_aBackgroundColour[3] = alpha;
	ThrowEvent(m_oChangeEmitter);
}

bool TViewport::IsBackgroundClearAllowed()
{
	return m_bAllowBackgroundClear;
}

bool TViewport::AllowBackgroundClear(bool allow)
{
	return std::exchange(m_bAllowBackgroundClear, allow);
}

bool TViewport::IsDepthClearAllowed()
{
	return m_bAllowDepthClear;
}

bool TViewport::AllowDepthClear(bool allow)
{
	return std::exchange(m_bAllowDepthClear, allow);
}

bool TViewport::IsEnableDefaultBeginRender()
{
	return m_bDefaultBeginRender;
}

bool TViewport::EnableDefaultBeginRender(bool enable)
{
	return std::exchange(m_bDefaultBeginRender, enable);
}

bool TViewport::IsEnabled()
{
	return m_bEnabled;
}

void TViewport::Enable(bool enable)
{
	m_bEnabled = enable;
}

TRenderContext* TViewport::GetRenderContext()
{
	return m_pRenderContext;
}

void TViewport::AddHandler(THandler& handler)
{
	m_oHandlers.InsertTail(&handler);
}

void TViewport::DeleteHandlers()
{
	while (m_oHandlers.Begin() != m_oHandlers.End())
	{
		THandler* handler = m_oHandlers.Begin();
		m_oHandlers.Remove(handler);
		delete handler;
	}
}

TNodeList<TViewport::THandler>& TViewport::GetHandlers()
{
	return m_oHandlers;
}

TEmitter<TViewport, TViewport::BeginUpdateEvent>& TViewport::GetBeginUpdateEmitter()
{
	return m_oBeginUpdateEmitter;
}

TEmitter<TViewport, TViewport::UpdateEvent>& TViewport::GetUpdateEmitter()
{
	return m_oUpdateEmitter;
}

TEmitter<TViewport, TViewport::EndUpdateEvent>& TViewport::GetEndUpdateEmitter()
{
	return m_oEndUpdateEmitter;
}

TEmitter<TViewport, TViewport::BeginRenderEvent>& TViewport::GetBeginRenderEmitter()
{
	return m_oBeginRenderEmitter;
}

TEmitter<TViewport, TViewport::RenderEvent>& TViewport::GetRenderEmitter()
{
	return m_oRenderEmitter;
}

TEmitter<TViewport, TViewport::EndRenderEvent>& TViewport::GetEndRenderEmitter()
{
	return m_oEndRenderEmitter;
}

TEmitter<TViewport, TNullEvent>& TViewport::GetDestroyEmitter()
{
	return m_oDestroyEmitter;
}

TEmitter<TViewport, TNullEvent>& TViewport::GetChangeEmitter()
{
	return m_oChangeEmitter;
}

} // namespace Toshi

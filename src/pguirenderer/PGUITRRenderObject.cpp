#include "pguirenderer/PGUITRRenderObject.h"

#include "pguirenderer/PGUITRDisplayContext.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/render/DefineClass.h"

using namespace Toshi;

namespace
{

void FitScreen(TGUIScreen& screen, TViewport& viewport)
{
	// The GUI has no other kind of display context.
	auto* context = static_cast<PGUITRDisplayContext*>(screen.GetDisplayContext());
	context->SetScaleX(viewport.GetWidth() / static_cast<float>(screen.GetWidth()));
	context->SetScaleY(viewport.GetHeight() / static_cast<float>(screen.GetHeight()));
}

} // namespace

PGUITRViewportHandler::PGUITRViewportHandler(PGUITRRenderObject& object) : m_pRenderObject(&object)
{
}

// The original copies the links of the listeners too, which would break the emitters' lists.
PGUITRViewportHandler::PGUITRViewportHandler(const PGUITRViewportHandler& other)
    : m_pUnknown0(other.m_pUnknown0), m_pRenderObject(other.m_pRenderObject)
{
}

PGUITRViewportHandler::~PGUITRViewportHandler()
{
}

PGUITRRenderObject& PGUITRViewportHandler::GetRenderObject()
{
	return *m_pRenderObject;
}

TViewport* PGUITRViewportHandler::GetViewport()
{
	return m_pRenderObject->GetViewport();
}

TRenderInterface* PGUITRViewportHandler::GetRenderer()
{
	TViewport* viewport = GetViewport();
	return viewport != nullptr ? viewport->GetRenderer() : nullptr;
}

void PGUITRViewportHandler::ConnectEventHandlers()
{
	TViewport* viewport = GetViewport();
	if (viewport == nullptr)
		return;
	m_oUpdateListener.Connect(&viewport->GetUpdateEmitter(), this, OnUpdateEvent, 0);
	m_oBeginRenderListener.Connect(&viewport->GetBeginRenderEmitter(), this, OnBeginRenderEvent, 0);
	m_oRenderListener.Connect(&viewport->GetRenderEmitter(), this, OnRenderEvent, 0);
	m_oEndRenderListener.Connect(&viewport->GetEndRenderEmitter(), this, OnEndRenderEvent, 0);
}

void PGUITRViewportHandler::DisconnectEventHandlers()
{
	m_oUpdateListener.Disconnect();
	m_oBeginRenderListener.Disconnect();
	m_oRenderListener.Disconnect();
	m_oEndRenderListener.Disconnect();
}

bool PGUITRViewportHandler::OnUpdateEvent(PGUITRViewportHandler*, TViewport*, TViewport::UpdateEvent*)
{
	return true;
}

bool PGUITRViewportHandler::OnBeginRenderEvent(PGUITRViewportHandler* handler, TViewport*, TViewport::BeginRenderEvent*)
{
	if (TGUIScreen* screen = handler->m_pRenderObject->GetScreen())
		screen->GetDisplayContext()->BeginScene();
	return true;
}

bool PGUITRViewportHandler::OnRenderEvent(PGUITRViewportHandler* handler, TViewport*, TViewport::RenderEvent*)
{
	TGUIScreen* screen = handler->m_pRenderObject->GetScreen();
	if (screen == nullptr)
		return true;
	if (handler->m_pRenderObject->GetRenderOrder() == 0)
		screen->RestartPaint();
	else
		screen->ContinuePaint();
	return true;
}

bool PGUITRViewportHandler::OnEndRenderEvent(PGUITRViewportHandler* handler, TViewport*, TViewport::EndRenderEvent*)
{
	if (TGUIScreen* screen = handler->m_pRenderObject->GetScreen())
		screen->GetDisplayContext()->EndScene();
	return true;
}

JPOG_DEFINE_CLASS(PGUITRRenderObject, TResource)

PGUITRRenderObject::PGUITRRenderObject() : m_oHandler(*this)
{
}

PGUITRRenderObject::~PGUITRRenderObject()
{
}

bool PGUITRRenderObject::Create(int order)
{
	m_iOrder = order;
	return TResource::Create();
}

void PGUITRRenderObject::OnDestroy()
{
}

TViewport* PGUITRRenderObject::SetViewport(TViewport* viewport)
{
	if (m_pViewport != nullptr)
		m_oHandler.DisconnectEventHandlers();
	m_pViewport = viewport;
	if (viewport != nullptr)
	{
		m_oHandler.ConnectEventHandlers();
		if (m_pScreen != nullptr)
			FitScreen(*m_pScreen, *viewport);
	}
	return m_pViewport;
}

TGUIScreen* PGUITRRenderObject::SetScreen(TGUIScreen* screen)
{
	TGUIScreen* old = m_pScreen;
	m_pScreen = screen;
	if (m_pViewport != nullptr && screen != nullptr)
		FitScreen(*screen, *m_pViewport);
	return old;
}

TViewport* PGUITRRenderObject::GetViewport() const
{
	return m_pViewport;
}

TGUIScreen* PGUITRRenderObject::GetScreen()
{
	return m_pScreen;
}

int PGUITRRenderObject::GetRenderOrder() const
{
	return m_iOrder;
}

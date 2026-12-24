#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/render/TResource.h"
#include "toshi/render/TViewport.h"

namespace Toshi
{

class TGUIScreen;
class TRenderInterface;

} // namespace Toshi

class PGUITRRenderObject;

// Paints a render object's screen when its viewport renders (PGUIRenderer.dll).
class PGUITRViewportHandler
{
	friend class PGUITRRenderObject;

public:
	explicit PGUITRViewportHandler(PGUITRRenderObject& object);
	PGUITRViewportHandler(const PGUITRViewportHandler& other); // not connected
	~PGUITRViewportHandler();
	PGUITRViewportHandler& operator=(const PGUITRViewportHandler&) = delete;

	PGUITRRenderObject& GetRenderObject();
	Toshi::TViewport* GetViewport();
	Toshi::TRenderInterface* GetRenderer();

	static bool TSTDCALL OnUpdateEvent(PGUITRViewportHandler* handler, Toshi::TViewport* viewport,
	                                   Toshi::TViewport::UpdateEvent* event);
	static bool TSTDCALL OnBeginRenderEvent(PGUITRViewportHandler* handler, Toshi::TViewport* viewport,
	                                        Toshi::TViewport::BeginRenderEvent* event);
	static bool TSTDCALL OnRenderEvent(PGUITRViewportHandler* handler, Toshi::TViewport* viewport,
	                                   Toshi::TViewport::RenderEvent* event);
	static bool TSTDCALL OnEndRenderEvent(PGUITRViewportHandler* handler, Toshi::TViewport* viewport,
	                                      Toshi::TViewport::EndRenderEvent* event);

private:
	template <class Event> using Listener = Toshi::TListener<PGUITRViewportHandler, Toshi::TViewport, Event>;

	void ConnectEventHandlers();
	void DisconnectEventHandlers();

	void* m_pUnknown0 = nullptr; // nothing sets it in the original
	PGUITRRenderObject* m_pRenderObject;
	Listener<Toshi::TViewport::UpdateEvent> m_oUpdateListener;
	Listener<Toshi::TViewport::BeginRenderEvent> m_oBeginRenderListener;
	Listener<Toshi::TViewport::RenderEvent> m_oRenderListener;
	Listener<Toshi::TViewport::EndRenderEvent> m_oEndRenderListener;
};

JPOG_ASSERT_SIZE(PGUITRViewportHandler, 0x58);

// Paints a screen when its viewport renders. Several objects can share one screen: the one with
// the lowest order starts painting, the next ones go on where it stopped. The engine creates it.
class PGUITRRenderObject final : public Toshi::TResource
{
public:
	PGUITRRenderObject();
	~PGUITRRenderObject() override;

	Toshi::TClass& GetClass() const override;
	void OnDestroy() override;
	virtual bool Create(int order);
	using Toshi::TResource::Create;

	// Both also set the scale of the screen's display context, once there are a viewport and a screen.
	Toshi::TViewport* SetViewport(Toshi::TViewport* viewport); // returns the new one
	Toshi::TGUIScreen* SetScreen(Toshi::TGUIScreen* screen);   // returns the old one
	Toshi::TViewport* GetViewport() const;
	Toshi::TGUIScreen* GetScreen();
	int GetRenderOrder() const;

	PGUIRENDERER_DATA static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	PGUITRViewportHandler m_oHandler;
	Toshi::TViewport* m_pViewport = nullptr;
	Toshi::TGUIScreen* m_pScreen = nullptr;
	int m_iOrder = 0;
};

JPOG_ASSERT_SIZE(PGUITRRenderObject, 0x94);

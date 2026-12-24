#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/render/TRenderContext.h"
#include "toshi/render/TSceneObject.h"

namespace Toshi
{

// The part of the display a scene is drawn to, in pixels (TRenderInterface.dll), with a render context
// of its own. It draws nothing itself: whoever draws in it, such as a camera, listens to its emitters.
class TViewport : public TSceneObject
{
	JPOG_DECLARE_SCENE_CLASS()

	// The events' member is always 0, except for RenderEvent.
	class BeginUpdateEvent
	{
	public:
		BeginUpdateEvent();
		BeginUpdateEvent& operator=(const BeginUpdateEvent& other);

	private:
		int m_iUnknown;
	};
	class UpdateEvent
	{
	public:
		UpdateEvent();
		UpdateEvent& operator=(const UpdateEvent& other);

	private:
		int m_iUnknown;
	};
	class EndUpdateEvent
	{
	public:
		EndUpdateEvent();
		EndUpdateEvent& operator=(const EndUpdateEvent& other);

	private:
		int m_iUnknown;
	};
	class BeginRenderEvent
	{
	public:
		BeginRenderEvent();
		BeginRenderEvent& operator=(const BeginRenderEvent& other);

	private:
		int m_iUnknown;
	};
	class RenderEvent
	{
	public:
		explicit RenderEvent(TScene& scene);
		RenderEvent(const RenderEvent& other);

		TScene* m_pScene;
	};
	class EndRenderEvent
	{
	public:
		EndRenderEvent();
		EndRenderEvent& operator=(const EndRenderEvent& other);

	private:
		int m_iUnknown;
	};

	// Something that belongs to the viewport and is deleted with it. The constructor adds it to the viewport.
	class THandler : public TNodeList<THandler>::TNode
	{
	public:
		explicit THandler(TViewport& viewport);
		THandler(const THandler& other);
		virtual ~THandler();

		TViewport& GetViewport();

	private:
		TViewport* m_pViewport;
	};

	TViewport();
	~TViewport() override;

	// Both do nothing but Update or Render the children while the viewport is disabled.
	bool Update(TScene& scene) override;
	bool Render(TScene& scene) override;
	// Covers the whole display at first. The renderer's default handlers clear it.
	virtual bool Create(bool defaultHandlers);
	using TResource::Create;

	float GetX();
	float GetY();
	float GetWidth(); // the width and height are below 0 until the first Update or Render if they aren't set
	float GetHeight();
	float GetMinZ();
	float GetMaxZ();
	// The setters return the old value.
	float SetX(float x);
	float SetY(float y);
	float SetWidth(float width);
	float SetHeight(float height);
	float SetMinZ(float z);
	float SetMaxZ(float z);

	void GetBackgroundColour(unsigned char& red, unsigned char& green, unsigned char& blue, unsigned char& alpha);
	void SetBackgroundColour(unsigned char red, unsigned char green, unsigned char blue, unsigned char alpha);
	bool IsBackgroundClearAllowed();
	bool AllowBackgroundClear(bool allow);
	bool IsDepthClearAllowed();
	bool AllowDepthClear(bool allow);
	bool IsEnableDefaultBeginRender();
	bool EnableDefaultBeginRender(bool enable);
	bool IsEnabled();
	void Enable(bool enable);

	TRenderContext* GetRenderContext();
	void AddHandler(THandler& handler);
	void DeleteHandlers();
	TNodeList<THandler>& GetHandlers();

	TEmitter<TViewport, BeginUpdateEvent>& GetBeginUpdateEmitter();
	TEmitter<TViewport, UpdateEvent>& GetUpdateEmitter();
	TEmitter<TViewport, EndUpdateEvent>& GetEndUpdateEmitter();
	TEmitter<TViewport, BeginRenderEvent>& GetBeginRenderEmitter();
	TEmitter<TViewport, RenderEvent>& GetRenderEmitter();
	TEmitter<TViewport, EndRenderEvent>& GetEndRenderEmitter();
	TEmitter<TViewport, TNullEvent>& GetDestroyEmitter(); // never thrown
	TEmitter<TViewport, TNullEvent>& GetChangeEmitter();

private:
	TRenderContext* m_pRenderContext;
	TNodeList<THandler> m_oHandlers;
	TEmitter<TViewport, BeginUpdateEvent> m_oBeginUpdateEmitter;
	TEmitter<TViewport, UpdateEvent> m_oUpdateEmitter;
	TEmitter<TViewport, EndUpdateEvent> m_oEndUpdateEmitter;
	TEmitter<TViewport, BeginRenderEvent> m_oBeginRenderEmitter;
	TEmitter<TViewport, RenderEvent> m_oRenderEmitter;
	TEmitter<TViewport, EndRenderEvent> m_oEndRenderEmitter;
	TEmitter<TViewport, TNullEvent> m_oDestroyEmitter;
	TEmitter<TViewport, TNullEvent> m_oChangeEmitter;
	unsigned char m_aBackgroundColour[4]; // red, green, blue, alpha
	bool m_bAllowBackgroundClear;
	bool m_bAllowDepthClear;
	bool m_bDefaultBeginRender;
	bool m_bEnabled;
};

JPOG_ASSERT_SIZE(TViewport, 0xB0);

} // namespace Toshi

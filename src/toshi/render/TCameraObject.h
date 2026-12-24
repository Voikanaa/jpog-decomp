#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/render/TViewport.h"

namespace Toshi
{

class TCameraObject;
class TRenderInterface;

// Renders a camera's viewport (TRenderInterface.dll). Part of TCameraObject.
class TCameraViewportHandler
{
	friend class TCameraObject;

public:
	explicit TCameraViewportHandler(TCameraObject& camera);
	TCameraViewportHandler(const TCameraViewportHandler& other);
	~TCameraViewportHandler();

	TCameraObject& GetCamera();
	TRenderInterface* GetRenderer(); // null without a viewport

	static bool TSTDCALL OnUpdateEvent(TCameraViewportHandler* handler, TViewport* viewport,
	                                   TViewport::UpdateEvent* event);
	static bool TSTDCALL OnBeginRenderEvent(TCameraViewportHandler* handler, TViewport* viewport,
	                                        TViewport::BeginRenderEvent* event);
	static bool TSTDCALL OnRenderEvent(TCameraViewportHandler* handler, TViewport* viewport,
	                                   TViewport::RenderEvent* event);
	static bool TSTDCALL OnEndRenderEvent(TCameraViewportHandler* handler, TViewport* viewport,
	                                      TViewport::EndRenderEvent* event);

private:
	void ConnectEventHandlers();
	void DisconnectEventHandlers();

	TCameraObject* m_pCamera;
	TListener<TCameraViewportHandler, TViewport, TViewport::UpdateEvent> m_oUpdateListener;
	TListener<TCameraViewportHandler, TViewport, TViewport::BeginRenderEvent> m_oBeginRenderListener;
	TListener<TCameraViewportHandler, TViewport, TViewport::RenderEvent> m_oRenderListener;
	TListener<TCameraViewportHandler, TViewport, TViewport::EndRenderEvent> m_oEndRenderListener;
};

JPOG_ASSERT_SIZE(TCameraViewportHandler, 0x54);

// Shows the scene in a viewport (TRenderInterface.dll). It is placed and turned with its transform object,
// which it creates as its parent.
class TCameraObject : public TSceneObject
{
	JPOG_DECLARE_SCENE_CLASS()

	enum FOVMODE : int // our names
	{
		FOVMODE_HORIZONTAL, // what the angle of view is measured across
		FOVMODE_VERTICAL,
	};
	enum PROJTYPE : int // our names
	{
		PROJTYPE_PERSPECTIVE,
		PROJTYPE_ORTHOGRAPHIC,
	};

	TCameraObject();
	~TCameraObject() override;

	bool Create() override;
	void OnDestroy() override;

	TViewport* GetViewport() const;
	TViewport* SetViewport(TViewport* viewport); // returns the new one
	TTransformObject* GetTransformObject();
	// Returns the old one. The original never uses it.
	TSceneObject* SetLookatTarget(TSceneObject* target);

	// These setters return the old value.
	float GetNear();
	float SetNear(float distance);
	float GetFar();
	float SetFar(float distance);
	float GetFOV();
	float SetFOV(float angle); // from 1 to 180 degrees, in radians
	FOVMODE GetFOVMode();
	FOVMODE SetFOVMode(FOVMODE mode);
	// Where in the viewport the middle of the view is, from 0 to 1.
	float GetProjectionCentreX();
	float SetProjectionCentreX(float x);
	float GetProjectionCentreY();
	float SetProjectionCentreY(float y);

	PROJTYPE GetProjType();
	void SetProjType(PROJTYPE type);
	bool IsEnabled();
	bool Enable(bool enable); // returns the old value

private:
	TCameraViewportHandler m_oHandler;
	float m_fNear;
	float m_fFar;
	float m_fFOV;
	FOVMODE m_eFOVMode;
	PROJTYPE m_eProjType;
	float m_fProjectionCentreX;
	float m_fProjectionCentreY;
	TTransformObject* m_pTransformObject;
	TSceneObject* m_pLookatTarget;
	TViewport* m_pViewport;
	bool m_bEnabled;
};

JPOG_ASSERT_SIZE(TCameraObject, 0xB4);

} // namespace Toshi

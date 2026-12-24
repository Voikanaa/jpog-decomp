#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/containers/TStack.h"
#include "toshi/kernel/math/TMatrix44.h"
#include "toshi/kernel/math/TVector4.h"
#include "toshi/render/TCameraObject.h"
#include "toshi/render/TSceneObject.h"
#include "toshi/render/TViewport.h"

namespace Toshi
{

// The root of a scene graph (TRenderInterface.dll). Rendering it renders its viewports; each viewport's
// camera then renders the scene's objects.
class TScene : public TResource
{
	friend class TSceneObject;

	JPOG_DECLARE_SCENE_CLASS()

	enum DEFCAMERA : int // our names, after the cameras' own
	{
		DEFCAMERA_LEFT,
		DEFCAMERA_RIGHT,
		DEFCAMERA_TOP,
		DEFCAMERA_BOTTOM,
		DEFCAMERA_USER,
		NUM_DEFCAMERAS,
	};

	TScene();
	~TScene() override;

	bool Create() override;
	// A null parent means the scene itself.
	TCameraObject* CreateCamera(const char* name, TResource* parent);
	// A null parent means the scene's own viewport list.
	TViewport* CreateViewport(const char* name, TResource* parent, bool defaultHandlers);

	// Update and Render only do something between Begin and End.
	bool Begin();
	bool Update(float deltaTime);
	bool Render();
	bool End();
	bool RenderScene(); // the objects, with the current render context
	bool Recurse(float unused);

	float GetDeltaTime() const;
	float GetAbsoluteTime() const; // the sum of all delta times
	unsigned int GetSceneStamp();  // counts the calls of Begin

	TNullSceneResource* GetViewportRoot();
	TCameraObject* GetDefaultCamera(DEFCAMERA camera);
	TCameraObject* GetCurrentCamera(); // the one that is being rendered
	void SetCurrentCamera(TCameraObject* camera);
	TStack<TMatrix44, 20>& GetRenderMatrixStack(); // model-view matrices

	const TVector4& GetAmbientColour() const;
	void GetAmbientColour(TVector4& colour) const;
	void SetAmbientColour(const TVector4& colour);
	void SetAmbientColour(float red, float green, float blue);

private:
	unsigned int m_uiOtherResources; // counted by TSceneObject::Recurse
	unsigned int m_aUnknown34[3];
	bool m_bInScene;
	unsigned int m_uiSceneStamp;
	float m_fDeltaTime;
	float m_fAbsoluteTime;
	TStack<TMatrix44, 20> m_oRenderMatrixStack;
	TNullSceneResource* m_pViewportRoot;
	TCameraObject* m_apDefaultCameras[NUM_DEFCAMERAS];
	TCameraObject* m_pCurrentCamera;
	TVector4 m_oAmbientColour;
};

JPOG_ASSERT_SIZE(TScene, 0x580);

} // namespace Toshi

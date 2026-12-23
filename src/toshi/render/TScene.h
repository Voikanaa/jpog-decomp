#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/render/TResource.h"

// The scene graph (TRenderInterface.dll): a scene renders its viewports, and whoever draws in a
// viewport listens to its emitters. Declarations only; the engine creates the objects
// (TRenderInterface::CreateResource, TScene::CreateViewport), never we.
namespace Toshi
{

class TMatrix44;
class TScene;

// A resource that takes part in a scene's update and render.
class TSceneObject : public TResource
{
public:
	TClass& GetClass() const override;
	virtual bool Update(TScene& scene);
	virtual bool Render(TScene& scene);
	virtual bool Recurse(TScene& scene);
	virtual void GetLocalMatrix(TMatrix44& matrix);

private:
	unsigned int m_uiFlags; // +0x30
};

JPOG_ASSERT_SIZE(TSceneObject, 0x34);

// The part of the display a scene is drawn to, in pixels.
class TViewport : public TSceneObject
{
public:
	TClass& GetClass() const override;
	bool Update(TScene& scene) override;
	bool Render(TScene& scene) override;
	virtual bool Create(bool defaultHandlers);
	using TResource::Create;

	// The setters return the old value.
	float SetX(float x);
	float SetY(float y);
	float SetWidth(float width);
	float SetHeight(float height);
	float SetMinZ(float z);
	float SetMaxZ(float z);
	void SetBackgroundColour(unsigned char red, unsigned char green, unsigned char blue, unsigned char alpha);
	bool AllowBackgroundClear(bool allow);
	bool AllowDepthClear(bool allow);

private:
	unsigned char m_aUnknown34[0x7C];
};

JPOG_ASSERT_SIZE(TViewport, 0xB0);

class TScene : public TResource
{
public:
	TClass& GetClass() const override;
	bool Create() override;

	// A null parent means the scene's own viewport list.
	TViewport* CreateViewport(const char* name, TResource* parent, bool defaultHandlers);
	// Update and Render only do something between Begin and End.
	bool Begin();
	bool Update(float deltaTime);
	bool Render();
	bool End();

	TIMPORT_DATA static TClass m_sClass;

private:
	unsigned char m_aUnknown30[0x550];
};

JPOG_ASSERT_SIZE(TScene, 0x580);

} // namespace Toshi

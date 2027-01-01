#pragma once

#include "common/layout.h"
#include "game/DeclareWidget.h"
#include "toshi/gui/TGUIWidget.h"
#include "toshi/kernel/containers/TArray.h"
#include "toshi/kernel/containers/TGenericPriList.h"

class AAnimatableObject;

namespace jpog
{
class RenderObjectList;
}

namespace Toshi
{
class TCameraObject;
class TCString;
class TGUIRectangle;
class TLightingNode;
class TQuaternion;
class TScene;
class TTransformObject;
class TVector3;
class TViewport;
} // namespace Toshi

// A widget that shows models (SimJP.exe): it has a scene of its own, with a camera and lights. The renderer calls
// OnUpdate and OnRender of those it knows (ARenderer::AddRenderObject), as OnPaint can't draw into another scene.
class AGUIRenderObject : public Toshi::TGUIWidget, public Toshi::TGenericPriList::TNode
{
	friend class jpog::RenderObjectList;
	JPOG_DECLARE_GAME_WIDGET()

public:
	AGUIRenderObject();
	~AGUIRenderObject() override;

	AGUIRenderObject* Clone() const override; // without a scene: only good for its place in a dialog
	bool OnPaint(Toshi::TGUIDisplayContext* context) override;
	void Pack() override;
	void Layout(short width, short height) override;
	virtual bool OnUpdate(float deltaTime);
	virtual void OnRender(float deltaTime);

	void SetViewRectangle(const Toshi::TGUIRectangle& box); // on the GUI's screen
	bool IsViewportVisible() const;                         // painted since the last OnRender
	void SetViewportVisible(bool visible);

	// Puts a model into the scene, lit by one of the lights. Without a folder it comes from "Data/Models/". The last
	// parameter isn't used.
	AAnimatableObject* InsertAnimatable(const char* name, const Toshi::TVector3& position,
	                                    const Toshi::TQuaternion& rotation, const char* folder,
	                                    const Toshi::TCString* unused);
	AAnimatableObject* InsertAnimatable(int light, const char* name, const Toshi::TVector3& position,
	                                    const Toshi::TQuaternion& rotation, const char* folder,
	                                    const Toshi::TCString* unused);
	void Clear(); // the models, and all lights but the first
	void ForceModelUpdate();

	// Both return the light's index.
	int AddLight(const Toshi::TVector3& ambientColour);
	int AddLight(const Toshi::TVector3& colour, const Toshi::TVector3& direction);

	Toshi::TLightingNode* GetLight(int index);
	Toshi::TCameraObject& GetCamera();
	Toshi::TViewport* GetViewport();
	Toshi::TScene* GetScene();

protected:
	AGUIRenderObject(const AGUIRenderObject& other);

	Toshi::TScene* m_pScene = nullptr;
	Toshi::TViewport* m_pViewport = nullptr;
	Toshi::TCameraObject* m_pCamera = nullptr;
	Toshi::TArray<Toshi::TLightingNode*> m_oLights;
	Toshi::TTransformObject* m_pTransform = nullptr; // of all models
	bool m_bViewportVisible = false;
	Toshi::TArray<AAnimatableObject*> m_oAnimatables;
};

JPOG_ASSERT_SIZE(AGUIRenderObject, 0xCC);

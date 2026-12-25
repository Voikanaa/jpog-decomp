#include "game/AGUIRenderObject.h"

#include "game/AAnimatableObject.h"
#include "game/AGUISystem.h"
#include "game/AModel.h"
#include "game/StateLink.h"
#include "pguicore/PGUIClassDefinition.h"
#include "pguirenderer/PGUITRDisplayContext.h"
#include "toshi/gui/TGUIRectangle.h"
#include "toshi/kernel/file/TFile.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TMatrix44.h"
#include "toshi/render/TCameraObject.h"
#include "toshi/render/TGFXFileObject.h"
#include "toshi/render/TRenderContext.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/render/TScene.h"

using namespace jpog::pguicore;
using namespace Toshi;

namespace
{

const TVector3 DEFAULT_DIRECTION(0.47f, -0.74f, 0.47f);
const TVector3 DEFAULT_COLOUR(0.7f, 0.7f, 0.7f);
const TVector3 BLACK(0.0f, 0.0f, 0.0f);

// Each light has a node of the scene, whose first light it is.
TMatrix44 MakeFirstRow(const TVector3& row)
{
	return {row.x, row.y, row.z, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
}

void SetLight(TLightingNode& light, const TVector3& direction, const TVector3& colour)
{
	light.SetLightDirectionMatrix(MakeFirstRow(direction));
	light.SetLightColourMatrix(MakeFirstRow(colour));
}

template <class T> T* CreateNode(TResource* parent)
{
	return static_cast<T*>(jpog::GetRenderInterface()->CreateResource(&T::m_sClass, nullptr, parent));
}

} // namespace

PGUI_DEFINE_CLASS(AGUIRenderObject, TGUIWidget, TGUIWidgetInfo, ms_widget_info)
PGUI_DEFINE_STATIC_WIDGET_INFO(AGUIRenderObject)

void AGUIRenderObject::InitialiseStatic()
{
	const PropertyLists<AGUIRenderObject> properties(ms_oPropertySet, ms_oPropertySetOrdered,
	                                                 TGUIWidget::ms_oPropertySet);
	ms_widget_info = RegisterWidgetClass("AGUIRenderObject", "GUI Render Object", ms_oPropertySetOrdered,
	                                     TGUIWidget::ms_widget_info, true, 0, {});
}

AGUIRenderObject::AGUIRenderObject() : m_oLights(1, 1), m_oAnimatables(4, 4)
{
	m_pWidgetInfo = ms_widget_info;
	m_pScene = static_cast<TScene*>(jpog::GetRenderInterface()->CreateResource(&TScene::m_sClass, "Scene", nullptr));
	m_pScene->Create();

	m_pViewport = m_pScene->CreateViewport("Viewport1", nullptr, true);
	SetViewRectangle({0, 0, 2, 2});
	m_pViewport->SetMinZ(0.0f);
	m_pViewport->SetMaxZ(1.0f);
	m_pViewport->SetBackgroundColour(0x40, 0x40, 0x7F, 0xFF);
	m_pViewport->AllowBackgroundClear(false);
	m_pViewport->AllowDepthClear(true);

	m_pTransform = CreateNode<TTransformObject>(m_pScene);
	m_oLights.Push(CreateNode<TLightingNode>(m_pTransform));
	SetLight(*m_oLights[0], DEFAULT_DIRECTION, DEFAULT_COLOUR);

	m_pCamera = m_pScene->CreateCamera("Camera1", nullptr);
	m_pCamera->SetViewport(m_pViewport);
	m_pCamera->SetFOV(TMath::PI / 180.0f * 60.0f);
	m_pCamera->SetProjType(TCameraObject::PROJTYPE_PERSPECTIVE);
	m_pCamera->GetTransformObject()->SetTranslate(TVector3(0.0f, -2.0f, -13.0f));
	m_pCamera->GetTransformObject()->SetEuler(TVector3(0.0f, 0.0f, 0.0f));

	const TVector3 white(1.0f, 1.0f, 1.0f);
	TAtmosphere& atmosphere = m_pViewport->GetRenderContext()->GetAtmosphere();
	atmosphere.SetNear(0.5f);
	atmosphere.SetFar(1.0f);
	atmosphere.SetAll(0.46f, 0.14f, white, white, 3.375f, 0.5f, -0.108f);
	m_pViewport->GetRenderContext()->GetSun().Set(1.0362f, 1.8f, white, 0.0f);
}

AGUIRenderObject::AGUIRenderObject(const AGUIRenderObject& other)
    : TGUIWidget(other), Toshi::TGenericPriList::TNode(), m_oLights(10, 0), m_oAnimatables(10, 0)
{
	m_pWidgetInfo = ms_widget_info;
}

AGUIRenderObject::~AGUIRenderObject()
{
	if (m_pScene == nullptr) // a copy; the original crashes
		return;
	Clear();
	m_oLights[0]->DestroyResource();
	jpog::GetRenderInterface()->DestroyResource(m_pScene);
}

AGUIRenderObject* AGUIRenderObject::Clone() const
{
	return new AGUIRenderObject(*this);
}

bool AGUIRenderObject::OnPaint(TGUIDisplayContext*)
{
	TGUIRectangle box{0, 0, m_iWidth, m_iHeight};
	TransformWidgetToDevice(0, 0, box.iX, box.iY);
	SetViewRectangle(box);
	SetViewportVisible(true);
	return true;
}

void AGUIRenderObject::Pack()
{
	m_bValidated = true;
}

void AGUIRenderObject::Layout(short, short)
{
	m_bLayoutValid = true;
}

bool AGUIRenderObject::OnUpdate(float deltaTime)
{
	for (int i = 0; i < m_oAnimatables.GetNumElements(); ++i)
		m_oAnimatables[i]->UpdateAnims(deltaTime, nullptr);
	return true;
}

void AGUIRenderObject::OnRender(float deltaTime)
{
	if (m_iWidth > 0 && m_iHeight > 0)
	{
		m_pScene->Begin();
		m_pScene->Update(deltaTime);
		m_pScene->Render();
		m_pScene->End();
	}
	SetViewportVisible(false);
}

void AGUIRenderObject::SetViewRectangle(const TGUIRectangle& box)
{
	const PGUITRDisplayContext& context = *AGUISystem::GetGUISystem()->GetDisplayContext();
	m_pViewport->SetX(static_cast<float>(box.iX) * context.GetScaleX());
	m_pViewport->SetY(static_cast<float>(box.iY) * context.GetScaleY());
	m_pViewport->SetWidth(static_cast<float>(box.iWidth) * context.GetScaleX());
	m_pViewport->SetHeight(static_cast<float>(box.iHeight) * context.GetScaleY());
}

bool AGUIRenderObject::IsViewportVisible() const
{
	return m_bViewportVisible;
}

void AGUIRenderObject::SetViewportVisible(bool visible)
{
	m_bViewportVisible = visible;
}

AAnimatableObject* AGUIRenderObject::InsertAnimatable(const char* name, const TVector3& position,
                                                      const TQuaternion& rotation, const char* folder,
                                                      const TCString* unused)
{
	return InsertAnimatable(0, name, position, rotation, folder, unused);
}

AAnimatableObject* AGUIRenderObject::InsertAnimatable(int light, const char* name, const TVector3& position,
                                                      const TQuaternion& rotation, const char* folder, const TCString*)
{
	const TCString path = TFile::ConcatPath(TCString(folder != nullptr ? folder : "Data/Models/"), TCString(name));
	AAnimatableObject* object =
	    AAnimatableObject::LoadAnimatableObject(path, AFadeDist::TYPE_BUILDING, m_oLights[light], false);
	object->SetTranslateDirect(position);
	object->SetQuatDirect(rotation);
	object->SetUpdateModel(false);
	object->GetModelInstance()->GetSequence()->SetVisible(true);
	m_oAnimatables.Push(object);
	return object;
}

void AGUIRenderObject::Clear()
{
	for (int i = 0; i < m_oAnimatables.GetNumElements(); ++i)
		delete m_oAnimatables[i];
	m_oAnimatables.Clear();

	TLightingNode* first = m_oLights[0];
	for (int i = 1; i < m_oLights.GetNumElements(); ++i)
		m_oLights[i]->DestroyResource();
	m_oLights.Clear();
	m_oLights.Push(first);
	SetLight(*first, DEFAULT_DIRECTION, DEFAULT_COLOUR);
	first->SetAmbientColour(TVector4(0.8f, 0.8f, 0.8f, 1.0f));
}

int AGUIRenderObject::AddLight(const TVector3& ambientColour)
{
	const int index = AddLight(BLACK, DEFAULT_DIRECTION);
	m_oLights[index]->SetAmbientColour(ambientColour.x, ambientColour.y, ambientColour.z);
	return index;
}

int AGUIRenderObject::AddLight(const TVector3& colour, const TVector3& direction)
{
	m_oLights.Push(CreateNode<TLightingNode>(m_pTransform));
	const int index = m_oLights.GetNumElements() - 1;
	SetLight(*m_oLights[index], direction, colour);
	return index;
}

void AGUIRenderObject::ForceModelUpdate()
{
	for (int i = 0; i < m_oAnimatables.GetNumElements(); ++i)
		m_oAnimatables[i]->UpdateAllBones();
}

TLightingNode* AGUIRenderObject::GetLight(int index)
{
	return m_oLights[index];
}

TCameraObject& AGUIRenderObject::GetCamera()
{
	return *m_pCamera;
}

TViewport* AGUIRenderObject::GetViewport()
{
	return m_pViewport;
}

TScene* AGUIRenderObject::GetScene()
{
	return m_pScene;
}

#include "game/AGUIRenderModel.h"

#include "game/AAnimatableObject.h"
#include "game/ANamedAnimation.h"
#include "game/AUnit.h"
#include "game/AUnitFactory.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "game/TreeBones.h"
#include "pguicore/PGUIClassDefinition.h"
#include "ppropertyparser/PProperties.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/TCameraObject.h"
#include "toshi/render/TSceneObject.h"

using namespace jpog::pguicore;
using namespace Toshi;

namespace
{

constexpr float TURN_TIME = 12.0f; // seconds for the camera to go round

const char* const SCENE = "PreviewScene";

float ToRadians(float degrees)
{
	return TMath::PI / 180.0f * degrees;
}

// Models lie on their back in their files.
TQuaternion MakeUpright()
{
	TQuaternion rotation = TQuaternion::IDENTITY;
	rotation.RotateAroundAxis(TVector3::VEC_POSX, TMath::HALF_PI);
	return rotation;
}

// Calls `function` with the contents of each of the blocks, and the name in its brackets.
template <class Function> void ForEachBlock(const PProperties& properties, const char* name, Function function)
{
	const TPCString pooledName = Name(name);
	auto position = properties.Begin();
	while (const PProperties::PProperty* block = properties.FindProperty(pooledName, position))
		function(block->GetValue()->GetProperties(), block->GetName().GetSubName());
}

} // namespace

PGUI_DEFINE_CLASS(AGUIRenderModel, AGUIRenderObject, TGUIWidgetInfo, ms_widget_info)
PGUI_DEFINE_STATIC_WIDGET_INFO(AGUIRenderModel)

void AGUIRenderModel::InitialiseStatic()
{
	const PropertyLists<AGUIRenderModel> properties(ms_oPropertySet, ms_oPropertySetOrdered,
	                                                AGUIRenderObject::ms_oPropertySet);
	ms_widget_info = RegisterWidgetClass("AGUIRenderModel", "GUI Model Render Object", ms_oPropertySetOrdered,
	                                     AGUIRenderObject::ms_widget_info, true, 0, {});
}

AGUIRenderModel::AGUIRenderModel(bool isTurning, bool unused)
    : m_oRotation(TQuaternion::IDENTITY), m_bTurning(isTurning), m_bUnused(unused), m_oModelOffset(TVector3::VEC_ZERO),
      m_oViewPosition(TVector3::VEC_ZERO)
{
	m_pWidgetInfo = ms_widget_info;
}

AGUIRenderModel::AGUIRenderModel(const AGUIRenderModel& other)
    : AGUIRenderObject(other), m_oRotation(other.m_oRotation), m_fViewAngle(other.m_fViewAngle),
      m_fViewRadius(other.m_fViewRadius), m_bTurning(other.m_bTurning), m_bUnused(other.m_bUnused),
      m_oModelOffset(other.m_oModelOffset), m_oViewPosition(other.m_oViewPosition)
{
	m_pWidgetInfo = ms_widget_info;
}

AGUIRenderModel::~AGUIRenderModel()
{
}

AGUIRenderModel* AGUIRenderModel::Clone() const
{
	return new AGUIRenderModel(*this);
}

bool AGUIRenderModel::OnUpdate(float deltaTime)
{
	UpdateCamera(deltaTime);
	return AGUIRenderObject::OnUpdate(deltaTime);
}

void AGUIRenderModel::Load(AUnitFactoryUnitType* type)
{
	float viewAngle = 0.0f; // the original leaves these undefined without a value
	type->GetUnitAttribute(viewAngle, "CamAngle", SCENE);
	SetViewAngle(ToRadians(viewAngle));
	TVector3 position = TVector3::VEC_ZERO;
	type->GetUnitAttribute(position, "CamPosition", SCENE);
	SetViewPosition(position);
	TPCString projection;
	const bool isOrthographic =
	    type->GetUnitAttribute(projection, "CamProjection", SCENE) && projection == Name("orthographic");
	m_pCamera->SetProjType(isOrthographic ? TCameraObject::PROJTYPE_ORTHOGRAPHIC : TCameraObject::PROJTYPE_PERSPECTIVE);
	SetModelAngle(0.0f);

	const PProperties* scene = type->GetSubSection(SCENE);
	if (scene == nullptr) // a crash in the original
		return;
	ForEachBlock(*scene, "Light",
	             [&](const PProperties* properties, const TPCString& name)
	             {
		             TVector3 colour = TVector3::VEC_ZERO;
		             AUnitFactoryUnitType::GetUnitAttribute(colour, "Colour", properties);
		             m_oLights[AddLight(colour)]->SetName(name.GetCString().GetString(0));
	             });
	ForEachBlock(*scene, "Model",
	             [&](const PProperties* properties, const TPCString&)
	             {
		             TPCString model;
		             AUnitFactoryUnitType::GetUnitAttribute(model, "Model", properties);
		             AUnitFactoryUnitType::GetUnitAttribute(position, "Position",
		                                                    properties); // or that of the one before
		             TQuaternion rotation = MakeUpright();
		             float angle = 0.0f;
		             AUnitFactoryUnitType::GetUnitAttribute(angle, "RotationY", properties);
		             rotation.RotateAroundAxis(TVector3::VEC_POSZ, ToRadians(angle));

		             int light = 0;
		             TPCString lightName;
		             if (AUnitFactoryUnitType::GetUnitAttribute(lightName, "Light", properties))
		             {
			             for (int i = 0; i < m_oLights.GetNumElements(); ++i)
			             {
				             if (lightName.GetCString().CompareNoCase(m_oLights[i]->GetName(), -1) == 0)
				             {
					             light = i;
					             break;
				             }
			             }
		             }
		             AAnimatableObject* object =
		                 InsertAnimatable(light, model.GetCString().GetString(0), position, rotation, nullptr, nullptr);

		             TPCString animation;
		             if (AUnitFactoryUnitType::GetUnitAttribute(animation, "Animation", properties))
			             object->PlayAnim(ANamedAnimation(animation.GetCString().GetString(0)), true, false);

		             AUnitFactoryUnitType* unitType =
		                 AUnitManager::GetUnitManager()->GetUnitFactory()->GetUnitType(Name(type->GetName()));
		             unsigned int flags = 0;
		             if (unitType != nullptr && unitType->GetUnitAttribute(flags, "UnitFlags", "Flags") &&
		                 (flags & AUnit::FLAG_BUILDING) != 0)
			             AddTreesToPreview(object);
	             });
}

AAnimatableObject* AGUIRenderModel::SetModel(const char* name, const char* folder)
{
	Clear();
	return InsertAnimatable(0, name, TVector3::VEC_ZERO, MakeUpright(), folder, nullptr);
}

void AGUIRenderModel::AddTreesToPreview(AAnimatableObject* object)
{
	if (object == nullptr)
		return;
	for (const jpog::TreeBone& bone : jpog::FindTreeBones(*object->GetModelInstance()))
	{
		// AUnitBuilding rounds instead.
		const auto direction =
		    static_cast<signed char>(static_cast<int>(jpog::TREE_DIRECTIONS * TMath::ONEOVER_PI * bone.m_fAngle));
		TQuaternion rotation = MakeUpright();
		rotation.RotateAroundAxis(TVector3::VEC_POSZ,
		                          TMath::PI / jpog::TREE_DIRECTIONS * static_cast<float>(direction));
		InsertAnimatable(0, bone.m_sTree.GetString(0), bone.m_oPosition, rotation, nullptr, nullptr);
	}
}

void AGUIRenderModel::SetModelAngle(float angle)
{
	m_oRotation = TQuaternion::IDENTITY;
	m_oRotation.RotateAroundAxis(TVector3::VEC_NEGY, angle);
	m_pTransform->SetQuat(m_oRotation);
}

void AGUIRenderModel::SetModelOffset(const TVector3& offset)
{
	m_oModelOffset = offset;
	UpdateCameraSettings();
}

void AGUIRenderModel::SetViewPosition(const TVector3& position)
{
	m_pCamera->GetTransformObject()->SetTranslate(position);
	m_oViewPosition = position;
	TVector3 distance;
	distance.Add(m_oViewPosition, m_oModelOffset);
	m_fViewRadius = distance.Magnitude();
}

void AGUIRenderModel::SetViewAngle(float angle)
{
	m_fViewAngle = angle;
	UpdateCameraSettings();
}

void AGUIRenderModel::SetViewRadius(float radius)
{
	m_fViewRadius = radius;
	UpdateCameraSettings();
}

void AGUIRenderModel::UpdateCamera(float deltaTime)
{
	TTransformObject& camera = *m_pCamera->GetTransformObject();
	if (!m_bTurning)
	{
		camera.SetEuler(TVector3(-m_fViewAngle, 0.0f, 0.0f));
		camera.SetTranslate(m_oViewPosition);
		return;
	}
	m_fTime += deltaTime;
	const float turn = m_fTime * TMath::TWO_PI / TURN_TIME;
	const float angles[] = {-m_fViewAngle, turn, 0.0f};
	m_oRotation.SetFromEulerYX(angles);
	TVector3 position;
	position.Subtract(m_oViewPosition, m_oModelOffset);
	position.RotateY(turn);
	camera.SetTranslate(position);
	camera.SetQuat(m_oRotation);
}

void AGUIRenderModel::UpdateCameraSettings()
{
}

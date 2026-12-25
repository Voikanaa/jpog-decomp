#include "game/AAnimatableObject.h"
#include "game/AGUIRenderModel.h"
#include "game/AModel.h"
#include "game/AUnitFactory.h"
#include "game/AUnitManager.h"
#include "game/AnimationFixture.h"
#include "game/GuiSystem.h"
#include "toshi/gui/TGUIRectangle.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TMatrix44.h"
#include "toshi/render/TCameraObject.h"
#include "toshi/render/TGFXFileObject.h"
#include "toshi/render/TRenderContext.h"
#include "toshi/render/TScene.h"
#include "toshi/render/TViewport.h"

#include <doctest/doctest.h>
#include <memory>

using doctest::Approx;
using jpog::test::MakeModel;
using jpog::test::MakeSkeleton;
using jpog::test::Pooled;
using Toshi::TMath;
using Toshi::TQuaternion;
using Toshi::TVector3;

namespace
{

// Shows what it has.
class TestRenderModel : public AGUIRenderModel
{
public:
	using AGUIRenderModel::AGUIRenderModel;

	int CountModels() const { return m_oAnimatables.GetNumElements(); }
	AAnimatableObject& GetModel(int index) { return *m_oAnimatables[index]; }
	int CountLights() const { return m_oLights.GetNumElements(); }
	Toshi::TTransformObject& GetTransform() { return *m_pTransform; }
};

struct PreviewFixture : jpog::test::AnimationFixture
{
	PreviewFixture() : AnimationFixture("jpog_preview"), m_oGui(folder), m_oAccess(m_oGui)
	{
		jpog::test::SetGameFolder(folder.Get());
		jpog::test::g_oStates.renderer = &renderer;
		jpog::test::g_oStates.guiSystem = &m_oAccess.m_oSystem;
		m_oAccess.m_oSystem.GetDisplayContext()->SetScaleX(2.0f);
		m_oAccess.m_oSystem.GetDisplayContext()->SetScaleY(0.5f);

		jpog::test::SkeletonOptions options;
		options.boneNames[0] = "Root";
		options.boneNames[1] = "T_palm01";
		options.boneNames[2] = "t_fern2";
		options.sequenceNames[0] = "idle_brth_lp";
		folder.Write("Data/Models/tower.tmd", MakeModel(MakeSkeleton(options)));
		for (const char* model : {"palm", "fern", "flag"})
			folder.Write((std::string("Data/Models/") + model + ".tmd").c_str(), MakeModel(MakeSkeleton()));
	}
	~PreviewFixture() { jpog::test::g_oStates = {}; }

	AUnitFactoryUnitType& LoadType(const char* name, const std::string& text)
	{
		jpog::test::WriteUnit(folder, (std::string(name) + ".ini").c_str(), text);
		AUnitFactoryUnitType* type = m_oUnits.GetUnitFactory()->GetUnitType(Pooled(name));
		REQUIRE(type != nullptr);
		return *type;
	}

	jpog::test::TestGui m_oGui;
	jpog::test::GuiSystemAccess m_oAccess;
	AUnitManager m_oUnits;
};

Toshi::TTransformObject& GetTransform(AAnimatableObject& object)
{
	return *object.GetModelInstance()->GetSequence()->GetTransformObject();
}

void CheckVector(const TVector3& vector, float x, float y, float z)
{
	CHECK(vector.x == Approx(x));
	CHECK(vector.y == Approx(y));
	CHECK(vector.z == Approx(z));
}

void CheckQuaternion(const TQuaternion& a, const TQuaternion& b)
{
	CHECK(a.x == Approx(b.x));
	CHECK(a.y == Approx(b.y));
	CHECK(a.z == Approx(b.z));
	CHECK(a.w == Approx(b.w));
}

} // namespace

TEST_CASE_FIXTURE(PreviewFixture, "AGUIRenderObject has a scene with a camera and a light")
{
	AGUIRenderObject widget;
	CHECK(&widget.GetClass() == Toshi::TClass::Find("AGUIRenderObject", nullptr));
	CHECK(std::string(widget.GetWidgetInfo()->GetWidgetName().GetCString().GetString(0)) == "AGUIRenderObject");

	Toshi::TCameraObject& camera = widget.GetCamera();
	CHECK(camera.GetViewport() == widget.GetViewport());
	CHECK(camera.GetFOV() == Approx(TMath::PI / 3.0f));
	CHECK(camera.GetProjType() == Toshi::TCameraObject::PROJTYPE_PERSPECTIVE);
	CheckVector(camera.GetTransformObject()->GetTranslate(), 0.0f, -2.0f, -13.0f);

	Toshi::TViewport& viewport = *widget.GetViewport();
	CHECK(viewport.GetWidth() == 4.0f); // 2 units of the GUI
	CHECK(viewport.GetHeight() == 1.0f);
	CHECK_FALSE(viewport.IsBackgroundClearAllowed());
	CHECK(viewport.IsDepthClearAllowed());
	CHECK(viewport.GetRenderContext()->GetAtmosphere().GetNear() == 0.5f);
	CHECK(viewport.GetRenderContext()->GetAtmosphere().GetFar() == 1.0f);
	CHECK(viewport.GetRenderContext()->GetSun().GetIntensity() == 1.8f);

	CHECK(widget.GetLight(0)->GetLightDirectionMatrix()(0, 1) == -0.74f);
	CHECK(widget.GetLight(0)->GetLightDirectionMatrix()(3, 3) == 0.0f);
	CHECK(widget.GetLight(0)->GetLightColourMatrix()(0, 2) == 0.7f);
}

TEST_CASE_FIXTURE(PreviewFixture, "AGUIRenderObject remembers that it was painted until it is drawn")
{
	AGUIRenderObject widget;
	widget.SetPosition(10, 20);
	widget.SetSize(100, 50);
	CHECK_FALSE(widget.IsViewportVisible());
	CHECK(widget.OnPaint(nullptr));
	CHECK(widget.IsViewportVisible());
	CHECK(widget.GetViewport()->GetX() == 20.0f);
	CHECK(widget.GetViewport()->GetY() == 10.0f);
	CHECK(widget.GetViewport()->GetWidth() == 200.0f);
	CHECK(widget.GetViewport()->GetHeight() == 25.0f);

	const unsigned int stamp = widget.GetScene()->GetSceneStamp();
	widget.OnRender(0.25f);
	CHECK_FALSE(widget.IsViewportVisible());
	CHECK(widget.GetScene()->GetSceneStamp() == stamp + 1);
	CHECK(widget.GetScene()->GetDeltaTime() == 0.25f);

	widget.SetSize(0, 50); // nothing to draw
	widget.OnRender(0.25f);
	CHECK(widget.GetScene()->GetSceneStamp() == stamp + 1);

	const std::unique_ptr<AGUIRenderObject> copy(widget.Clone());
	CHECK(copy->GetHeight() == 50);
	CHECK(copy->GetScene() == nullptr);
}

TEST_CASE_FIXTURE(PreviewFixture, "AGUIRenderObject keeps only its first light when it is cleared")
{
	TestRenderModel widget;
	CHECK(widget.AddLight(TVector3(0.1f, 0.2f, 0.3f)) == 1);
	CHECK(widget.GetLight(1)->GetAmbientColour().y == 0.2f);
	CHECK(widget.GetLight(1)->GetAmbientColour().w == 0.0f);
	CHECK(widget.GetLight(1)->GetLightColourMatrix()(0, 0) == 0.0f);
	CHECK(widget.GetLight(1)->GetLightDirectionMatrix()(0, 0) == 0.47f);
	CHECK(widget.AddLight(TVector3(0.4f, 0.5f, 0.6f), TVector3(0.0f, 1.0f, 0.0f)) == 2);
	CHECK(widget.GetLight(2)->GetLightColourMatrix()(0, 1) == 0.5f);
	CHECK(widget.GetLight(2)->GetLightDirectionMatrix()(0, 1) == 1.0f);

	AAnimatableObject* flag =
	    widget.InsertAnimatable(2, "flag", TVector3(1.0f, 2.0f, 3.0f), TQuaternion::IDENTITY, nullptr, nullptr);
	REQUIRE(flag != nullptr);
	CHECK(GetTransform(*flag).Parent() == widget.GetLight(2));
	CHECK(flag->GetModelInstance()->GetSequence()->IsVisibile());
	CheckVector(GetTransform(*flag).GetTranslate(), 1.0f, 2.0f, 3.0f);
	CHECK(widget.CountModels() == 1);
	widget.ForceModelUpdate();
	CHECK(widget.OnUpdate(0.1f));

	Toshi::TLightingNode* first = widget.GetLight(0);
	widget.Clear();
	CHECK(widget.CountModels() == 0);
	CHECK(widget.CountLights() == 1);
	CHECK(widget.GetLight(0) == first);
	CHECK(first->GetAmbientColour().x == 0.8f);
	CHECK(first->GetAmbientColour().w == 1.0f);
}

TEST_CASE_FIXTURE(PreviewFixture, "AGUIRenderModel shows the preview of a type of units")
{
	AUnitFactoryUnitType& type = LoadType(
	    "tower", "Unit { TClass = AUnitBuilding; }\nFlags { UnitFlags = 8192; }\n"
	             "PreviewScene {\nCamAngle = 30.0;\nCamPosition = {0.0, -3.0, -4.0};\nCamProjection = orthographic;\n"
	             "Light[Lamp] { Colour = {0.5, 0.25, 1.0}; }\nLight[Sun] { Colour = {0.1, 0.2, 0.3}; }\n"
	             "Model { Model = tower; Position = {1.0, 2.0, 3.0}; RotationY = 90.0; Light = SUN; "
	             "Animation = idle_brth_lp; }\n}\n");
	TestRenderModel widget(false);
	widget.Load(&type);
	CHECK(widget.GetCamera().GetProjType() == Toshi::TCameraObject::PROJTYPE_ORTHOGRAPHIC);
	CheckVector(widget.GetCamera().GetTransformObject()->GetTranslate(), 0.0f, -3.0f, -4.0f);
	REQUIRE(widget.CountLights() == 3);
	CHECK(std::string(widget.GetLight(1)->GetName()) == "Lamp");
	CHECK(widget.GetLight(1)->GetAmbientColour().y == 0.25f);

	// A building gets its trees, lit by the first light.
	REQUIRE(widget.CountModels() == 3);
	AAnimatableObject& tower = widget.GetModel(0);
	CHECK(GetTransform(tower).Parent() == widget.GetLight(2));
	CheckVector(GetTransform(tower).GetTranslate(), 1.0f, 2.0f, 3.0f);
	TQuaternion rotation = TQuaternion::IDENTITY;
	rotation.RotateAroundAxis(TVector3::VEC_POSX, TMath::HALF_PI);
	const TQuaternion upright = rotation;
	rotation.RotateAroundAxis(TVector3::VEC_POSZ, TMath::HALF_PI);
	CheckQuaternion(GetTransform(tower).GetQuat(), rotation);
	CHECK(tower.IsAnimStatePlaying(OBJECT_ANIM_IDLE, false));

	AAnimatableObject& palm = widget.GetModel(1);
	CHECK(GetTransform(palm).Parent() == widget.GetLight(0));
	// The bone is 1 along x of the tower, which is turned by 90 degrees: along its y, which is z in the world.
	Toshi::TMatrix44 matrix;
	GetTransform(tower).GetLocalMatrix(matrix);
	CheckVector(GetTransform(palm).GetTranslate(), 1.0f + matrix(0, 0), 2.0f + matrix(0, 1), 3.0f + matrix(0, 2));

	// Without the flag there are no trees; what isn't given keeps the defaults.
	AUnitFactoryUnitType& hut =
	    LoadType("hut", "Unit { TClass = AUnitBuilding; }\nPreviewScene { Model { Model = tower; Light = Moon; } }\n");
	TestRenderModel plain;
	plain.Load(&hut);
	CHECK(plain.CountModels() == 1);
	CHECK(plain.GetCamera().GetProjType() == Toshi::TCameraObject::PROJTYPE_PERSPECTIVE);
	CHECK(GetTransform(plain.GetModel(0)).Parent() == plain.GetLight(0));
	CheckQuaternion(GetTransform(plain.GetModel(0)).GetQuat(), upright);

	AUnitFactoryUnitType& empty = LoadType("empty", "Unit { TClass = AUnitBuilding; }\n");
	plain.Load(&empty);
	CHECK(plain.CountModels() == 1);
}

TEST_CASE_FIXTURE(PreviewFixture, "AGUIRenderModel turns trees in steps")
{
	TestRenderModel widget;
	AAnimatableObject* tower = widget.SetModel("tower", nullptr);
	REQUIRE(tower != nullptr);
	CHECK(widget.CountModels() == 1);
	GetTransform(*tower).SetQuat(TQuaternion::IDENTITY);
	widget.AddTreesToPreview(tower);
	widget.AddTreesToPreview(nullptr);
	REQUIRE(widget.CountModels() == 3);
	// A quarter turn is 63.5 steps of 127 in half a turn: cut off to 63.
	TQuaternion rotation = TQuaternion::IDENTITY;
	rotation.RotateAroundAxis(TVector3::VEC_POSX, TMath::HALF_PI);
	rotation.RotateAroundAxis(TVector3::VEC_POSZ, TMath::PI * 63.0f / 127.0f);
	CheckQuaternion(GetTransform(widget.GetModel(2)).GetQuat(), rotation);
	CheckVector(GetTransform(widget.GetModel(1)).GetTranslate(), 1.0f, 0.0f, 0.0f);
	CheckVector(GetTransform(widget.GetModel(2)).GetTranslate(), 2.0f, 0.0f, 0.0f);

	widget.SetModel("flag", "Data/Models");
	CHECK(widget.CountModels() == 1);
}

TEST_CASE_FIXTURE(PreviewFixture, "AGUIRenderModel's camera goes round the model")
{
	TestRenderModel widget;
	widget.SetViewPosition(TVector3(0.0f, -1.0f, -9.0f));
	widget.SetModelOffset(TVector3(0.0f, 0.0f, 1.0f));
	widget.SetViewRadius(4.0f); // no effect
	widget.SetViewAngle(0.5f);
	widget.OnUpdate(3.0f); // a quarter turn
	Toshi::TTransformObject& camera = *widget.GetCamera().GetTransformObject();
	TVector3 position(0.0f, -1.0f, -10.0f);
	position.RotateY(TMath::HALF_PI);
	CHECK(TMath::Abs(position.x) == Approx(10.0f));
	CHECK(camera.GetTranslate().x == Approx(position.x));
	CHECK(camera.GetTranslate().y == Approx(-1.0f));
	const float angles[] = {-0.5f, TMath::HALF_PI, 0.0f};
	TQuaternion rotation;
	rotation.SetFromEulerYX(angles);
	CheckQuaternion(camera.GetQuat(), rotation);

	TestRenderModel still(false);
	still.SetViewPosition(TVector3(0.0f, -1.0f, -9.0f));
	still.SetViewAngle(0.5f);
	still.OnUpdate(3.0f);
	CheckVector(still.GetCamera().GetTransformObject()->GetTranslate(), 0.0f, -1.0f, -9.0f);
	CHECK(still.GetCamera().GetTransformObject()->GetEuler().x == -0.5f);

	still.SetModelAngle(1.0f);
	TQuaternion turned = TQuaternion::IDENTITY;
	turned.RotateAroundAxis(TVector3::VEC_NEGY, 1.0f);
	CheckQuaternion(still.GetTransform().GetQuat(), turned);
}

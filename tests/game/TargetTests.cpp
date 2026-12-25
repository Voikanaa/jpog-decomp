// ATarget and ACameraManager: what the player sees and points at.

#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/ADebugCamera.h"
#include "game/AFollowCamera.h"
#include "game/AGeom.h"
#include "game/AParkEvent.h"
#include "game/APrimShapes.h"
#include "game/ATarget.h"
#include "game/AWorldCamera.h"
#include "game/CameraFixture.h"
#include "game/GameKernel.h"
#include "game/OriginalIsland.h"
#include "game/OriginalSaves.h"
#include "game/SaveFixture.h"
#include "game/TestGameKernel.h"
#include "game/TestSoundManager.h"
#include "game/TestVisibleUnit.h"
#include "game/WallPark.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/render/DefineClass.h"

#include <doctest/doctest.h>
#include <string>

using doctest::Approx;
using jpog::test::CameraManagerFixture;
using jpog::test::WallPark;
using Toshi::TClass;
using Toshi::TObject;
using Toshi::TVector2;
using Toshi::TVector3;

// A unit whose shape is smaller than the sphere around it, which has a radius of 3.
class TestBall : public TestVisibleUnit
{
public:
	TestBall() : m_oPrim(1.0f), m_oGeom(&m_oPrim, ATransform()) {}
	TClass& GetClass() const override;
	const Toshi::TSphere& GetBoundingSphere() const override
	{
		m_oSphere.Set(const_cast<TestBall*>(this)->GetSteer().GetPosition(), 3.0f);
		return m_oSphere;
	}
	const AGeom* GetCollisionGeom() override
	{
		m_oGeom.SetTranslate(GetSteer().GetPosition());
		return &m_oGeom;
	}
	bool IsUnitDead() const override { return m_bIsDead; }

	static TClass m_sClass;

	bool m_bIsDead = false;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	APrimSphere m_oPrim;
	AGeom m_oGeom;
	mutable Toshi::TSphere m_oSphere;
};

JPOG_DEFINE_CLASS(TestBall, TestVisibleUnit)

namespace
{

struct TargetPark : WallPark
{
	explicit TargetPark(const char* folderName) : WallPark(folderName)
	{
		jpog::test::WriteUnit(folder, "ball.ini",
		                      "Unit { TClass = TestBall; } Flags { UnitFlags = " +
		                          std::to_string(AUnit::FLAG_SELECTABLE | AUnit::FLAG_HASHING) +
		                          "; }\nAnimations { Model = flag; }\n");
	}
	TestBall& Create(float x, float y, float z)
	{
		AUnit* unit = manager->CreateUnit("ball", TVector3(x, y, z), TVector3(1.0f, 0.0f, 0.0f));
		REQUIRE(unit != nullptr);
		return static_cast<TestBall&>(*unit);
	}
};

void CheckVector(const TVector3& vector, float x, float y, float z)
{
	CHECK(vector.x == Approx(x));
	CHECK(vector.y == Approx(y));
	CHECK(vector.z == Approx(z));
}

} // namespace

TEST_SUITE("ATarget")
{
#if JPOG_TEST_TERRAIN
	TEST_CASE("points at the ground")
	{
		TargetPark park("jpog_target_ground");
		ATarget target;
		CHECK(target.GetTargetType() == ATarget::TARGET_POINT);
		CHECK(target.GetTargettedTerrain() == TVector3::VEC_ZERO);

		target.SetTargetPoint(TVector3(20.0f, -30.0f, 40.0f));
		CheckVector(target.GetTargettedTerrain(), 20.0f, 0.0f, 40.0f);

		// Down is a positive y.
		target.SetTargetRay(TVector3(20.0f, -30.0f, 40.0f), TVector3(0.6f, 0.8f, 0.0f));
		CHECK(target.GetTargetType() == ATarget::TARGET_RAY);
		CheckVector(target.GetTargettedTerrain(), 42.5f, 0.0f, 40.0f);
		CHECK(target.GetTargettedTerrain2D().IsEqual(TVector2(42.5f, 40.0f)));

		// Into the sky it ends after 200, but on the island of 128.
		target.SetTargetRay(TVector3(20.0f, -30.0f, 40.0f), TVector3(0.6f, -0.8f, 0.0f));
		CheckVector(target.GetTargettedTerrain(), 128.0f, -190.0f, 40.0f);

		target.SetTargetUnit(&park.Create(60.0f, 0.0f, 70.0f));
		CheckVector(target.GetTargettedTerrain(), 60.0f, 0.0f, 70.0f);
	}

	TEST_CASE("finds the nearest unit at a place")
	{
		TargetPark park("jpog_target_place");
		ATarget target;
		TestBall& a = park.Create(30.0f, 0.0f, 90.0f);
		TestBall& b = park.Create(36.0f, 0.0f, 90.0f);
		target.SetTargetPoint(TVector3(32.0f, 0.0f, 90.0f));
		CHECK(target.GetTargettedUnit(nullptr, nullptr, nullptr) == &a);
		CHECK(target.GetTargettedUnitPrecise(&a, nullptr, nullptr) == &b);
		a.SetSelectable(false);
		CHECK(target.GetTargettedUnit(nullptr, nullptr, nullptr) == &b);
		target.SetTargetPoint(TVector3(100.0f, 0.0f, 90.0f));
		CHECK(target.GetTargettedUnit(nullptr, nullptr, nullptr) == nullptr);

		// Units come before fences unless they are more than sqrt(5) times as far away.
		REQUIRE(park.Build(24.0f, 100.0f, 64.0f, 100.0f));
		target.SetTargetPoint(TVector3(40.0f, 0.0f, 94.0f));
		CHECK(target.GetTargettedUnit(nullptr, nullptr, nullptr) == &b);
		target.SetTargetPoint(TVector3(40.0f, 0.0f, 98.0f));
		CHECK(target.GetTargettedUnit(nullptr, nullptr, nullptr) == park.WallAt(40, 100).GetWallUnit());
	}

	TEST_CASE("finds the first unit that a ray hits")
	{
		TargetPark park("jpog_target_ray");
		ATarget target;
		TestBall& near = park.Create(50.0f, 0.0f, 60.0f);
		TestBall& far = park.Create(70.0f, 0.0f, 60.0f);
		target.SetTargetRay(TVector3(20.0f, 0.0f, 60.0f), TVector3(1.0f, 0.0f, 0.0f));
		const AGeom* geom = nullptr;
		TVector3 place;
		CHECK(target.GetTargettedUnit(nullptr, &geom, &place) == &near);
		CHECK(geom == near.GetCollisionGeom());
		CheckVector(place, 49.0f, 0.0f, 60.0f);
		CHECK(target.GetTargettedUnit(&near, &geom, &place) == &far);
		CheckVector(place, 69.0f, 0.0f, 60.0f);

		// Through the sphere of the first, but not through its shape.
		target.SetTargetRay(TVector3(20.0f, 0.0f, 62.0f), TVector3(1.0f, 0.0f, 0.0f));
		CHECK(target.GetTargettedUnit(nullptr, &geom, &place) == nullptr);
		CHECK(geom == nullptr);
		CheckVector(place, 220.0f, 0.0f, 62.0f);
	}

	TEST_CASE("a ray hits fences")
	{
		TargetPark park("jpog_target_fence");
		ATarget target;
		TestBall& ball = park.Create(65.0f, -3.0f, 30.0f);
		REQUIRE(park.Build(24.0f, 52.0f, 96.0f, 52.0f));
		target.SetTargetRay(TVector3(65.0f, -3.0f, 72.0f), TVector3(0.0f, 0.0f, -1.0f));
		TVector3 place;
		CHECK(target.GetTargettedUnit(nullptr, nullptr, &place) == park.WallAt(64, 52).GetWallUnit());
		CheckVector(place, 65.0f, -3.0f, 52.5f);
		// Small ones don't count when the shape matters.
		const AGeom* geom = nullptr;
		CHECK(target.GetTargettedUnit(nullptr, &geom, &place) == &ball);
		CHECK(geom == ball.GetCollisionGeom());
	}
#endif
}

TEST_SUITE("ACameraManager")
{
#if JPOG_TEST_TERRAIN
	TEST_CASE("changes the camera")
	{
		CameraManagerFixture fixture("jpog_cameras_changes");
		ACameraManager& manager = *fixture.cameras;
		CHECK(ACameraManager::GetCameraManager() == &manager);
		ACamera* first = manager.GetActiveCamera();
		REQUIRE(first != nullptr);
		CHECK(first->IsA(ADebugCamera::m_sClass));
		CHECK(first->IsActive());
		CHECK(manager.SetDefaultCamera());
		CHECK(manager.GetActiveCamera() == first);

		first->SetFocalPoint(TVector3(12.0f, 0.0f, 34.0f), false);
		CHECK(manager.SetCameraType(Toshi::TCString("AFollowCamera")));
		ACamera* second = manager.GetActiveCamera();
		CHECK(second->IsA(AFollowCamera::m_sClass));
		CHECK(second->IsActive());
		CHECK_FALSE(first->IsActive()); // but it still exists
		CHECK(manager.Attached() == second);
		CHECK(second->GetFocalPoint().x == 12.0f);
		CHECK(manager.SetCameraType(&AFollowCamera::m_sClass));
		CHECK(manager.GetActiveCamera() == second);

		CHECK(manager.SetDefaultCamera());
		CHECK(manager.GetActiveCamera() == first);
		CHECK(first->IsActive());
		CHECK(manager.Attached() == first);
		CHECK(first->Next() == first); // the other one is gone

		manager.Activate(false);
		CHECK_FALSE(first->IsActive());
		manager.Activate(true);
		CHECK(first->IsActive());
	}

	TEST_CASE("moves the target to what the camera sees")
	{
		CameraManagerFixture fixture("jpog_cameras_moves");
		ATarget target;
		target.SetTargetController(*fixture.cameras);
		fixture.cameras->GetActiveCamera()->SetFocalPoint(TVector3(12.0f, 0.0f, 34.0f), false);
		target.OnUpdate(0.1f);
		const ACamera& camera = *fixture.cameras->GetActiveCamera();
		CHECK(target.GetTargetType() == camera.GetTargetSelectionType());
		target.ClearTargetController();
		target.SetTargetPoint(TVector3::VEC_ZERO);
		target.OnUpdate(0.1f);
		CHECK(target.GetTargetType() == ATarget::TARGET_POINT);
	}

	TEST_CASE("goes to the place of a message")
	{
		CameraManagerFixture fixture("jpog_cameras_message");
		AParkEventInfo info;
		AParkEventLocation event(&info, Toshi::TLString(), 0.0f, nullptr, 0, TVector3(5.0f, 0.0f, 6.0f));
		AParkEvent::ActionType action = AParkEvent::ACTION_NONE;
		CHECK(event.CanDoAction(action));
		CHECK(action == AParkEvent::ACTION_GO_TO);
		event.DoAction();
		const TVector3 focus = fixture.cameras->GetActiveCamera()->GetFocalPoint();
		CHECK(focus.x == Approx(5.0f));
		CHECK(focus.z == Approx(6.0f));
	}

	TEST_CASE("loads and saves the original's cameras")
	{
		CameraManagerFixture fixture("jpog_cameras_original");
		// Our text files can't have the "not a number" of the original's.
		const int count = jpog::test::CheckOriginalSaves(
		    "ACameraManager", [&](ASaveData& data) { CHECK(fixture.cameras->Deserialise(data)); },
		    [&](ASaveData& data) { CHECK(fixture.cameras->Serialise(data)); }, "#QNAN");
		CHECK((count == 19 || !std::filesystem::exists(jpog::test::ORIGINAL_ISLANDS)));
	}
#endif
}

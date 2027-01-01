// A building with a security camera. Expected values are worked out by hand.

#include "game/ASecurityCameraComponent.h"
#include "game/ASecurityManager.h"
#include "game/BuildingFixture.h"
#include "game/OriginalSaves.h"
#include "game/SpeciesPark.h"
#include "game/TestDinosaur.h"
#include "game/TestParkManagers.h"
#include "game/TestTerrain.h"
#include "game/TestVisibleUnit.h"
#include "game/TestVisitors.h"
#include "game/UnitFiles.h"
#include "ppropertyparser/PPropertyValue.h"

#include <algorithm>
#include <cmath>
#include <doctest/doctest.h>
#include <memory>

using jpog::test::g_aEvents;
using Toshi::TVector2;
using Toshi::TVector3;

namespace
{

class TestCamera : public ASecurityCameraComponent
{
public:
	using ASecurityCameraComponent::FindVisitorInArea;
	using ASecurityCameraComponent::GetRandomLookAtTarget;
	using ASecurityCameraComponent::Imp_UpdateControl;
	using ASecurityCameraComponent::LookAtTarget;
	using ASecurityCameraComponent::m_fYaw;
	using ASecurityCameraComponent::m_iCameraLookState;
	using ASecurityCameraComponent::m_vLocatorFacing;
	using ASecurityCameraComponent::ScanForSickOrEnragedDino;
	using ASecurityCameraComponent::SetFollowTarget;
	using ASecurityCameraComponent::UpdateLookAt;
	using ASecurityCameraComponent::UpdateVisitorSecurity;
	enum
	{
		FOLLOW = LOOK_FOLLOW,
		TURN = LOOK_TURN,
		WAIT = LOOK_WAIT
	};
};

constexpr unsigned char DRIVE_STRESS = 0x10;

// One that the unit manager can find.
class KnownGuest : private TestBuildingMap, public Guest
{
public:
	explicit KnownGuest(const TVector3& position)
	{
		m_oMap.Store(*this, m_pProxy);
		REQUIRE(m_pSteer->Create(position, *this, 0)); // it has to know the proxy
	}
};

// It looks along x, sees 20 far, and follows up to 10.
struct Fixture : jpog::test::DinosaurPark, VisitorTypes
{
	Fixture() : VisitorTypes(folder), terrain(8)
	{
		AddConstants("VisNearCameraCheckPeriod = 5; VisSecBoostNearCamera = 0.125; ", "");
		ASecurityCameraComponent::m_sClass.InitialiseStatic();
		AnimatedBuilding::m_sClass.InitialiseStatic();
		TestVisibleUnit::m_sClass.InitialiseStatic();
		jpog::test::SkeletonOptions skeleton;
		skeleton.boneNames[1] = "D";
		folder.Write("Data/Models/tower.tmd", jpog::test::MakeModel(jpog::test::MakeSkeleton(skeleton)));
		folder.Write("Data/Models/lens.tmd", jpog::test::MakeModel(jpog::test::MakeSkeleton()));
		jpog::test::WriteUnit(folder, "tower.ini",
		                      "Unit { TClass = AnimatedBuilding; FootprintX = 4; FootprintY = 2; }\n"
		                      "Animations { Model = tower; }\n"
		                      "Building { NumComponents = 1; Component[0] { Type = ASecurityCameraComponent; "
		                      "LocatorName = D; MailInterval = 30; VisionRange = 20; FollowTargetRange = 10; } }\n");
		jpog::test::WriteUnit(folder, "camera.ini",
		                      "Unit { TClass = TestVisibleUnit; }\nAnimations { Model = lens; }\n");
		jpog::test::ParkManagerAccess::SetTerrain(&terrain.Get());
		jpog::test::ParkManagerAccess::SetSecurityManager(&security);
		building = static_cast<AnimatedBuilding*>(
		    units->CreateUnit("tower", TVector3(64.0f, 0.0f, 64.0f), TVector3(0.0f, 0.0f, 1.0f)));
		REQUIRE(building != nullptr);
		building->SetVar(0, 1.0f); // health
		camera = static_cast<TestCamera*>(building->GetComponent(ASecurityCameraComponent::m_sClass));
		REQUIRE(camera != nullptr);
		if (camera->GetCameraUnit() == nullptr)
			camera->OnPostCreate();
		camera->m_vLocatorFacing = TVector3(1.0f, 0.0f, 0.0f);
		camera->ForceFacingUpdate(true);
		g_aEvents.clear();
	}
	~Fixture()
	{
		units->DestroyAllUnits();
		jpog::test::ParkManagerAccess::SetSecurityManager(nullptr);
		jpog::test::ParkManagerAccess::SetTerrain(nullptr);
	}

	jpog::test::TestTerrain terrain;
	ASecurityManager security;
	AnimatedBuilding* building;
	TestCamera* camera;
};

} // namespace

TEST_SUITE("ASecurityCameraComponent")
{
	TEST_CASE_FIXTURE(Fixture, "its model is a unit at the building")
	{
		AVisibleUnit* lens = camera->GetCameraUnit();
		REQUIRE(lens != nullptr);
		CHECK(lens->GetSteer().GetPosition().x == 64.0f);
		camera->HideCameraAttachment();
		camera->ShowCameraAttachment();
		const TVector3 facing = building->GetSteer().GetFacingDir();
		CHECK(camera->CameraFacing().x == facing.x);
		CHECK(camera->CameraFacing().y == facing.z);
	}

	TEST_CASE_FIXTURE(Fixture, "turns slowly and then waits")
	{
		camera->LookAtTarget(TVector3(74.0f, 0.0f, 64.0f));
		camera->UpdateLookAt(0.0f); // the first facing isn't that of the camera
		CHECK(camera->CameraFacing().x == doctest::Approx(1.0f));
		CHECK(camera->m_iCameraLookState == TestCamera::TURN);
		camera->UpdateLookAt(1.0f);
		CHECK(camera->m_iCameraLookState == TestCamera::WAIT);

		camera->LookAtTarget(TVector3(64.0f, 0.0f, 74.0f));
		camera->UpdateLookAt(1.0f);
		const float yaw = camera->m_fYaw;
		CHECK(std::fabs(yaw) == doctest::Approx(0.3f));
		camera->UpdateLookAt(1.0f);
		CHECK(camera->m_fYaw == doctest::Approx(2.0f * yaw));
		int steps = 0;
		for (; camera->m_iCameraLookState == TestCamera::TURN && steps < 100; ++steps)
			camera->UpdateLookAt(0.1f);
		CHECK(steps < 100);
		CHECK(camera->CameraFacing().y == doctest::Approx(1.0f).epsilon(0.01));

		building->HurtUnit(-1.0f, static_cast<AUnit::UnitHurtType>(0), nullptr); // broken
		camera->LookAtTarget(TVector3(74.0f, 0.0f, 64.0f));
		const float last = camera->m_fYaw;
		camera->UpdateLookAt(1.0f);
		CHECK(camera->m_fYaw == last);
	}

	TEST_CASE_FIXTURE(Fixture, "follows who is near")
	{
		TestDinosaur& steg = Create("steg", TVector3(70.0f, 0.0f, 64.0f));
		Create("raptor", TVector3(64.0f, 0.0f, 84.0f)); // too far away
		CHECK(camera->FindVisitorInArea() == &steg);
		camera->m_iCameraLookState = TestCamera::WAIT;
		camera->UpdateLookAt(4.0f);
		CHECK(camera->m_iCameraLookState == TestCamera::WAIT);
		camera->UpdateLookAt(0.5f);
		CHECK(camera->m_iCameraLookState == TestCamera::FOLLOW);
		camera->UpdateLookAt(0.5f);
		CHECK(camera->m_iCameraLookState == TestCamera::FOLLOW);
		steg.SetVar(AActiveUnit::VAR_HEALTH, 0.0f);
		camera->UpdateLookAt(0.5f);
		CHECK(camera->m_iCameraLookState == TestCamera::WAIT);
		CHECK(camera->FindVisitorInArea() == nullptr);
	}

	TEST_CASE_FIXTURE(Fixture, "sees only to its sides and not through buildings")
	{
		TestDinosaur& steg = Create("steg", TVector3(70.0f, 0.0f, 67.0f)); // 27 degrees
		camera->SetMaxCameraRange(0.4f);
		CHECK(camera->FindVisitorInArea() == nullptr);
		camera->SetMaxCameraRange(0.5f);
		CHECK(camera->FindVisitorInArea() == &steg);
		const TVector3 target = camera->GetRandomLookAtTarget();
		CHECK(std::hypot(target.x - 64.0f, target.z - 64.0f) == doctest::Approx(5.0f));
		CHECK(target.x - 64.0f >= 5.0f * std::cos(0.5f) - 0.001f);
		// The terrain skips the cell of the camera, and so looks at the one behind the dinosaur.
		for (unsigned int z = 56; z < 80; z += 8)
			terrain.Get().PlaceBuilding(72, z);
		CHECK(camera->FindVisitorInArea() == nullptr);
	}

	TEST_CASE_FIXTURE(Fixture, "a dinosaur before a visitor")
	{
		KnownGuest guest(TVector3(66.0f, 0.0f, 64.0f));
		units->ForceHashUnit(guest);
		CHECK(camera->FindVisitorInArea() == &guest);
		const TestDinosaur& steg = Create("steg", TVector3(70.0f, 0.0f, 64.0f));
		CHECK(camera->FindVisitorInArea() == &steg);

		const float before = guest.m_afDrives[AVisitorInterface::DRIVE_SECURITY];
		camera->UpdateVisitorSecurity();
		CHECK(guest.m_afDrives[AVisitorInterface::DRIVE_SECURITY] == before + 0.125f);
		guest.m_iState = AVisitorData::VSTATE_PANIC;
		camera->UpdateVisitorSecurity(); // there are no rangers
		CHECK(guest.m_afDrives[AVisitorInterface::DRIVE_SECURITY] == before + 0.125f);
		units->ForceHashUnitRelease(guest);
	}

	TEST_CASE_FIXTURE(Fixture, "finds dinosaurs by their state")
	{
		TestDinosaur& steg = Create("steg", TVector3(70.0f, 0.0f, 64.0f));
		auto state = TestCamera::DINO_ENRAGED;
		CHECK(camera->ScanForSickOrEnragedDino(state, TestCamera::DINO_ANY_TYPE, false, true) == &steg);
		CHECK(state == TestCamera::DINO_ANY_STATE);
		CHECK(camera->ScanForSickOrEnragedDino(state, TestCamera::DINO_HERBIVORE, true, false) == &steg);
		CHECK(camera->ScanForSickOrEnragedDino(state, TestCamera::DINO_CARNIVORE, true, false) == nullptr);
		state = TestCamera::DINO_ENRAGED;
		CHECK(camera->ScanForSickOrEnragedDino(state, TestCamera::DINO_ANY_TYPE, true, false) == nullptr);
		steg.m_uiPrimaryDrive = DRIVE_STRESS;
		CHECK(camera->ScanForSickOrEnragedDino(state, TestCamera::DINO_ANY_TYPE, true, false) == &steg);
		state = TestCamera::DINO_SICK;
		CHECK(camera->ScanForSickOrEnragedDino(state, TestCamera::DINO_ANY_TYPE, true, false) == nullptr);
	}

	TEST_CASE_FIXTURE(Fixture, "reports an enraged dinosaur if it is told to")
	{
		TestDinosaur& steg = Create("steg", TVector3(70.0f, 0.0f, 64.0f));
		steg.m_uiPrimaryDrive = DRIVE_STRESS;
		const auto search = [&]
		{
			camera->Imp_UpdateControl(5.5f);
			camera->Imp_UpdateControl(0.0f);
			return std::count(g_aEvents.begin(), g_aEvents.end(), 0x2E);
		};
		CHECK(search() == 0);
		PPropertyValue value;
		camera->GetDinoEnragedState(value);
		CHECK(value.GetInteger() == 0);
		camera->ModifyDinoEnragedState(value);
		camera->GetDinoEnragedState(value);
		CHECK(value.GetInteger() == 1);
		CHECK(search() == 1);
		CHECK(search() == 1); // not again for 30 seconds
		for (int i = 0; i < 6; ++i)
			search();
		CHECK(search() == 2);
	}

	TEST_CASE_FIXTURE(Fixture, "reports a breakout")
	{
		TestDinosaur& steg = Create("steg", TVector3(70.0f, 0.0f, 64.0f));
		const auto unit = jpog::GetUnitProxy(steg);
		CHECK_FALSE(camera->AlertBreakout(TVector2(85.0f, 64.0f), unit)); // too far away
		CHECK(camera->AlertBreakout(TVector2(83.0f, 64.0f), unit));
		CHECK(std::count(g_aEvents.begin(), g_aEvents.end(), 0x2D) == 1);
		CHECK_FALSE(camera->AlertBreakout(TVector2(83.0f, 64.0f), unit)); // too soon
		camera->Imp_UpdateControl(31.0f);
		camera->ModifyBreakoutDetectedState(PPropertyValue());
		CHECK(camera->AlertBreakout(TVector2(83.0f, 64.0f), unit)); // sees it, but says nothing
		CHECK(std::count(g_aEvents.begin(), g_aEvents.end(), 0x2D) == 1);

		bool canDecrease = true;
		bool canIncrease = false;
		camera->CanViewCameraVision(canDecrease, canIncrease);
		CHECK(canDecrease);
		CHECK_FALSE(canIncrease);
		building->HurtUnit(-1.0f, static_cast<AUnit::UnitHurtType>(0), nullptr);
		camera->CanViewCameraVision(canDecrease, canIncrease);
		CHECK_FALSE(canDecrease);
	}

	TEST_CASE("loads and saves the original's")
	{
		if (!jpog::test::OriginalPark::IsAvailable())
			return;
		jpog::test::OriginalPark park;
		ASecurityCameraComponent::m_sClass.InitialiseStatic();
		struct SavedCamera : ASecurityCameraComponent
		{
			using ASecurityCameraComponent::Deserialise;
			using ASecurityCameraComponent::Serialise;
		};
		std::unique_ptr<SavedCamera> component;
		const int count = jpog::test::CheckOriginalSaves(
		    "ASecurityCameraComponent",
		    [&](ASaveData& data)
		    {
			    component = std::make_unique<SavedCamera>();
			    CHECK(component->Deserialise(data));
		    },
		    [&](ASaveData& data) { CHECK(component->Serialise(data)); }, "^\\t*UnitPtr = "); // the units aren't there
		CHECK(count == 5);
	}
}

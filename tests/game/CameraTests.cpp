#include "game/AConstants.h"
#include "game/ADebugCamera.h"
#include "game/AFreeCamera.h"
#include "game/AGeom.h"
#include "game/AMiniGameFollowCamera.h"
#include "game/APrimShapes.h"
#include "game/ASteer.h"
#include "game/ATacMapCamera.h"
#include "game/AUnitManager.h"
#include "game/AUnitTraits.h"
#include "game/SaveFixture.h"
#include "game/TestGameKernel.h"
#include "game/TestParkManagers.h"
#include "game/TestSoundManager.h"
#include "game/TestTerrain.h"
#include "game/TestUnit.h"
#include "game/UnitFiles.h"
#include "game/WallPark.h"
#include "toshi/kernel/math/TMath.h"

#include <cmath>
#include <doctest/doctest.h>
#include <fstream>
#include <memory>

using doctest::Approx;
using Toshi::TMath;
using Toshi::TQuaternion;
using Toshi::TVector2;
using Toshi::TVector3;

namespace
{

void CheckVector(const TVector3& vector, float x, float y, float z)
{
	CHECK(vector.x == Approx(x).epsilon(1e-4));
	CHECK(vector.y == Approx(y).epsilon(1e-4));
	CHECK(vector.z == Approx(z).epsilon(1e-4));
}

struct TestWorldCamera : AWorldCamera
{
	using AWorldCamera::operator=;
	using ACamera::SetLockDefaultPitch;
};

struct TestDebugCamera : ADebugCamera
{
	using ADebugCamera::operator=;
	using ACamera::GetPitchToPosition;
	using ACamera::m_aShakes;
	using ACamera::m_iNumShakes;
};

// An island of 128x128 with a unit that is selected, and the cameras' constants.
struct CameraPark
{
	CameraPark() : folder("jpog_cameras"), manager(std::make_unique<AUnitManager>()), terrain(8)
	{
		jpog::test::SetGameFolder(folder.Get());
		std::filesystem::create_directories(folder.Get() / "Data");
		std::ofstream(folder.Get() / "Data" / "Constant.ini")
		    << "FloatConstants { FollowCamMinPitch = -30; FollowCamMaxPitch = 10; FollowCamMaxDistanceOffset = 20; "
		       "WorldCamMinPitch = -52; WorldCamMaxPitch = -5; WorldCamMinDistance = 12; WorldCamMaxDistance = 100; "
		       "WorldCamTerrainOffset = -2; WorldCamFOVWhenLow = 35; WorldCamFOVWhenHigh = 55; "
		       "WorldCamMinFOVHeight = 10; WorldCamMaxFOVHeight = 83; }\n";
		AConstants::Initialise();
		REQUIRE(AConstants::GetFloatConstant(AConstantTypes::WorldCamMaxDistance) == 100.0f);
		jpog::test::ParkManagerAccess::SetTerrain(&terrain.Get());
		const std::string distance = AUnitTraits::GetTraitString(9);
		jpog::test::WriteUnit(folder, "jeep.ini", "Unit { TClass = TestUnit; } Traits { " + distance + " = 15; }\n");
		unit = manager->CreateUnit("jeep", TVector3(60.0f, 0.0f, 60.0f), TVector3(1.0f, 0.0f, 0.0f));
		REQUIRE(unit != nullptr);
		managers.unitSelection.SetSelectedUnit(unit);
		jpog::test::WriteWallUnits(folder);
		walls = std::make_unique<AWallManager>();
		jpog::test::ParkManagerAccess::SetWallManager(walls.get());
	}
	~CameraPark()
	{
		jpog::test::ParkManagerAccess::SetWallManager(nullptr);
		walls.reset();
		jpog::test::ParkManagerAccess::ForgetUnits();
		manager->DestroyAllUnits();
		jpog::test::ParkManagerAccess::SetTerrain(nullptr);
	}

	TestGameKernel kernel;
	ASoundManager sounds;
	jpog::test::TemporaryFolder folder;
	jpog::test::ParkManagerAccess managers;
	std::unique_ptr<AUnitManager> manager;
	jpog::test::TestTerrain terrain;
	std::unique_ptr<AWallManager> walls;
	AUnit* unit;
};

} // namespace

TEST_CASE("ACamera: looks at the focal point from a distance")
{
	const jpog::test::TestVibrationManager vibrations;
	ASoundManager sounds;
	ADebugCamera camera;
	CHECK(camera.GetDistance() == 50.0f);
	CHECK(camera.GetFieldOfView() == Approx(TMath::PI / 4.0f));
	// Down is a positive y.
	CheckVector(camera.GetPosition(), 500.0f, -7.0f - 25.0f, 500.0f - 43.30127f);
	TVector3 origin;
	TVector3 direction;
	camera.GetTargetRay(origin, direction);
	CheckVector(origin, 500.0f, -32.0f, 456.69873f);
	CheckVector(direction, 0.0f, 0.5f, 0.8660254f);

	SUBCASE("at once")
	{
		camera.InputPushForwards(1.0f); // 20 + 7 high
		CheckVector(camera.GetFocalPoint(), 500.0f, -7.0f, 527.0f);
		camera.InputPushLeft(1.0f);
		CheckVector(camera.GetFocalPoint(), 473.0f, -7.0f, 527.0f);
		camera.InputPushDown(1.0f);
		CheckVector(camera.GetFocalPoint(), 473.0f, 20.0f, 527.0f);
		camera.InputPushDown(1.0f); // at least 3
		CheckVector(camera.GetFocalPoint(), 473.0f, 23.0f, 527.0f);
		camera.InputZoomOut(100.0f);
		CHECK(camera.GetDistance() == 300.0f);
		camera.InputRotateUp(10.0f);
		camera.GetFacing(direction);
		CHECK(TMath::ASin(direction.y) == Approx(TMath::PI * 0.1f));
		camera.InputRotateRight(4.0f);
		camera.GetHorizontalForward(direction);
		CheckVector(direction, std::sin(4.0f), 0.0f, std::cos(4.0f));
		camera.SetFacing(TVector3(1.0f, 0.0f, 0.0f));
		CheckVector(camera.GetPosition(), 173.0f, 23.0f, 527.0f);
	}
	SUBCASE("smoothly")
	{
		camera.SetFocalPoint(TVector3(600.0f, -7.0f, 500.0f), true); // 0.8 s
		camera.SetDistance(100.0f, true);                            // 0.4 s
		camera.SetProjectionCentre(0.7f, 0.5f, true);                // 0.6 s
		CHECK(camera.OnUpdate(0.2f));
		CHECK(camera.GetDistance() == Approx(75.0f));
		CHECK(camera.GetFocalPoint().x > 500.0f);
		CHECK(camera.GetFocalPoint().x < 525.0f); // starts slowly
		camera.OnUpdate(0.2f);
		CHECK(camera.GetDistance() == 100.0f);
		CHECK(camera.GetFocalPoint().x == Approx(550.0f));
		// While it moves this changes what is left of the way.
		camera.SetFocalPoint(TVector3(700.0f, -7.0f, 500.0f), false);
		TVector3 target;
		camera.GetTargetPosition(target);
		CHECK(target.x == Approx(650.0f));
		camera.OnUpdate(0.5f);
		CHECK(camera.GetFocalPoint().x == Approx(650.0f));
		CHECK(camera.GetProjectionCentreX() == 0.7f);

		camera.SetRotation(TMath::PI / 2.0f, true, true);
		camera.OnUpdate(0.3f);
		camera.GetHorizontalForward(direction);
		CheckVector(direction, 0.70710678f, 0.0f, 0.70710678f);
		camera.StopAllInterpolations();
		camera.GetHorizontalForward(direction);
		CheckVector(direction, 1.0f, 0.0f, 0.0f);
		camera.GetHorizontalRight(direction);
		CheckVector(direction, 0.0f, 0.0f, -1.0f);
	}
	SUBCASE("the pitch from the orientation has the wrong sign, as in the original")
	{
		CHECK(camera.GetPitch() == Approx(TMath::PI / 6.0f));
		camera.SetPitch(-0.4f, false);
		CHECK(camera.GetPitch() == -0.4f);
	}
	SUBCASE("saved")
	{
		const TestGameKernel kernel;
		camera.SetDistance(120.0f, true);
		camera.InputRotateLeft(0.5f);
		ADebugCamera other;
		const std::string text = jpog::test::CheckSaved(camera, other);
		CHECK(text.find("DestinationDistance = 120") != std::string::npos);
	}
}

TEST_CASE("ACamera: the player hears and feels from there")
{
	ASoundManager sounds;
	const jpog::test::TestVibrationManager vibrations;
	ADebugCamera camera;
	camera.OnUpdate(0.1f);
	CheckVector(jpog::test::g_oListener.position, 500.0f, -32.0f, 456.69873f);
	CheckVector(jpog::test::g_oListener.forward, 0.0f, 0.5f, 0.8660254f);
	CheckVector(jpog::test::g_oListener.up, 0.0f, -0.8660254f, 0.5f);
	CHECK(vibrations.GetFeelerPosition().y == Approx(-32.0f));
	CHECK(vibrations.GetFeelerPosition().w == 1.0f);
}

TEST_CASE("ACamera: goes on from another camera")
{
	TestDebugCamera from;
	from.InputPushForwards(1.0f);
	from.AddShake({from.GetPosition(), 10.0f, 1.0f, 1.0f, 1.0f}, true);
	TestDebugCamera to;
	to.CopyFromPrevious(from);
	CHECK(to.GetFocalPoint().z == 500.0f); // ADebugCamera stays where it is
	to.ADebugCamera::operator=(from);      // unlike this
	CHECK(to.GetFocalPoint().z == 527.0f);
	CHECK(to.m_iNumShakes == 1);
}

TEST_CASE("ACamera: shaking")
{
	TestDebugCamera camera;
	const TVector3 position = camera.GetPosition();
	const auto getPitch = [&camera]
	{
		TVector3 direction;
		TQuaternion::RotateVector(direction, camera.GetOrientation(), TQuaternion::VEC3_ZERO_ROTATION);
		return TMath::ASin(-direction.y);
	};

	SUBCASE("in its range, until it has decayed")
	{
		// 1 second, and then 2 more until it is over.
		camera.InputShake({position, 10.0f, 4.0f, 1.0f, 2.0f});
		CHECK(camera.m_aShakes[0].decay == 2.0f);
		camera.UpdateShake(0.5f);
		CHECK(std::abs(getPitch() + TMath::PI / 6.0f) <= 0.2f); // 4 * 0.05
		camera.UpdateShake(1.0f);
		CHECK(camera.m_aShakes[0].strength == 2.0f);
		camera.UpdateShake(1.5f);
		CHECK(getPitch() == Approx(-TMath::PI / 6.0f));
		CHECK(camera.m_iNumShakes == 1); // the last one stays
		camera.AddShake({position, 10.0f, 4.0f, 1.0f, 0.0f}, false);
		CHECK(camera.m_aShakes[1].decay == Approx(800.0f));
		camera.UpdateShake(0.1f);
		CHECK(camera.m_iNumShakes == 1);
		CHECK(camera.m_aShakes[0].strength == 4.0f);
	}
	SUBCASE("too many")
	{
		for (int i = 0; i < 20; ++i)
			camera.AddShake({position, 10.0f, 5.0f + static_cast<float>(i), 1.0f, 1.0f}, true);
		camera.AddShake({position, 10.0f, 1.0f, 1.0f, 1.0f}, true); // felt less than all others
		CHECK(camera.m_iNumShakes == 20);
		CHECK(camera.m_aShakes[0].strength == 5.0f);
		camera.AddShake({position, 10.0f, 50.0f, 1.0f, 1.0f}, true);
		CHECK(camera.m_aShakes[0].strength == 50.0f);
	}
}

TEST_CASE("ACamera: the screen")
{
	ADebugCamera camera;
	TVector2 point;
	ACamera::ConvertGuiScreenToRenderScreen(TVector2(400.0f, 300.0f), point); // from 800x600 to 1600x1200
	CHECK(point.x == 800.0f);
	CHECK(point.y == 600.0f);
	ACamera::ConvertRenderScreenToGuiScreen(TVector2(-10.0f, 5000.0f), point);
	CHECK(point.x == 0.0f);
	CHECK(point.y == 600.0f);
	CHECK(camera.GetWideScreenMargin() == 0.0f);
	camera.SetWideScreenMode(true);
	CHECK(camera.GetWideScreenMargin() == 120.0f);
	CHECK(camera.GetWideScreenMarginInGuiCoords() == 60.0f);
}

TEST_CASE("AWorldCamera: over the park" * doctest::skip(JPOG_TEST_TERRAIN == 0))
{
	CameraPark park;
	TestWorldCamera camera;
	camera.SetFocalPoint(TVector3(64.0f, -7.0f, 64.0f), false);
	camera.OnUpdate(1.0f);
	CHECK(camera.GetFocalPoint().x == 64.0f);
	CHECK(camera.GetDistance() == 100.0f);
	CHECK(camera.ConstMaxPitch() == Approx(-52.0f * TMath::PI / 180.0f)); // from far away

	SUBCASE("zoom and rotation in steps")
	{
		camera.SetZoomLevel(0);
		camera.OnUpdate(1.0f);
		CHECK(camera.GetDistance() == Approx(12.0f));
		CHECK(camera.ConstMaxPitch() == Approx(-5.0f * TMath::PI / 180.0f));
		camera.InputZoomOut();
		CHECK(camera.GetZoomLevel() == 1);
		camera.OnUpdate(1.0f);
		CHECK(camera.GetDistance() == Approx(12.0f + 88.0f * 0.25f));
		camera.SetZoomLevel(7);
		CHECK(camera.GetZoomLevel() == 3);
		camera.InputRotateRight();
		CHECK(camera.GetDirection() == 1);
		camera.OnUpdate(1.0f);
		TVector3 direction;
		camera.GetHorizontalForward(direction);
		CheckVector(direction, -1.0f, 0.0f, 0.0f);
		camera.InputRotateLeft();
		camera.InputRotateLeft();
		CHECK(camera.GetDirection() == 3);
	}
	SUBCASE("moves softly")
	{
		camera.InputPushForwards(1.0f);
		camera.OnUpdate(0.01f);
		CHECK(camera.GetFocalPoint().z == Approx(64.0f + 100.0f * 0.4f)); // the full speed from here is 100
		camera.OnUpdate(0.01f);
		CHECK(camera.GetFocalPoint().z == Approx(127.0f)); // the end of the island
		camera.InputZoomIn(1.0f);
		camera.OnUpdate(0.01f);
		CHECK(camera.GetDistance() == Approx(100.0f - 35.0f * 0.4f));
		camera.InputZoomOut(1.0f);
		camera.InputZoomIn(1.0f);
		camera.OnUpdate(0.01f);
		CHECK(camera.GetDistance() < 86.0f);
	}
	SUBCASE("stays above the ground")
	{
		camera.SetPitch(0.0f, false);
		camera.SetLockDefaultPitch(false);
		camera.SetFacing(TVector3(0.0f, -0.6f, 0.8f)); // up
		CHECK(camera.GetPosition().y == Approx(-2.0f + 0.5f));
		camera.SetIgnoreTerrain(true);
		camera.SetFacing(TVector3(0.0f, -0.6f, 0.8f));
		CHECK(camera.GetPosition().y > 10.0f);
	}
	SUBCASE("the field of view follows the height")
	{
		camera.SetInterpFovDirect(false);
		camera.OnUpdate(0.01f);
		const float height = -camera.GetPosition().y;
		CHECK(height > 70.0f);
		CHECK(camera.GetFieldOfView() ==
		      Approx((35.0f + 20.0f * (height - 10.0f) / 73.0f) * TMath::PI / 180.0f).epsilon(1e-3));
		camera.SetAutoFieldOfView(false);
		camera.SetFieldOfViewDegrees(90.0f);
		camera.OnUpdate(0.01f);
		CHECK(camera.GetFieldOfView() == Approx(TMath::PI / 2.0f));
	}
	SUBCASE("fences push it away")
	{
		APrim::InitialiseAllPrimStatics();
		const APrimSphere sphere(2.0f);
		auto fence = std::make_unique<AGeom>(&sphere, ATransform(Toshi::TMatrix44::IDENTITY));
		// The camera's own sphere is as large, so they overlap by 1.
		TVector3 position = camera.GetPosition();
		position.y += -7.0f - camera.GetFocalPoint().y; // where it looks for them
		fence->SetTranslate(TVector3(position.x + 3.0f, position.y, position.z));
		fence->UpdateGeom();
		jpog::test::WallManagerAccess::SetCollisionGeom(*park.walls, std::move(fence));
		camera.OnUpdate(0.01f);
		CHECK(camera.GetFocalPoint().x == Approx(63.0f));
		jpog::test::WallManagerAccess::SetCollisionGeom(*park.walls, nullptr);
	}
}

TEST_CASE("AFollowCamera: follows the selected unit" * doctest::skip(JPOG_TEST_TERRAIN == 0))
{
	CameraPark park;
	AFollowCamera camera;
	camera.SetFocalPoint(TVector3(64.0f, -7.0f, 64.0f), false);
	CHECK(camera.ConstMinDistance() == 15.0f);
	CHECK(camera.ConstMaxDistance() == 35.0f);
	CHECK(camera.GetDesiredDist() == 35.0f);
	CHECK(camera.ConstDefaultPitch() == Approx(-20.0f * TMath::PI / 180.0f)); // -30 + 40 / 4
	camera.OnUpdate(0.01f);
	camera.OnUpdate(1.0f);
	CheckVector(camera.GetFocalPoint(), 60.0f, 0.0f, 60.0f);
	CHECK(camera.GetDistance() == Approx(35.0f));

	SUBCASE("behind it")
	{
		camera.LockHorizAngle(-0.5f, 0.5f, false);
		for (int i = 0; i < 5; ++i)
			camera.OnUpdate(1.0f);
		CHECK(std::abs(camera.GetRotation() - TMath::PI / 2.0f) <= 0.501f);
		camera.UnlockHorizAngle();
		camera.LockVertAngle(0.2f, -0.4f);
		CHECK(camera.GetVertMinLockAngle() == 0.2f);
		CHECK(camera.ConstMaxPitch() == 0.0f);
		camera.OnUpdate(0.1f);
		CHECK(camera.ConstDefaultPitch() == Approx(-0.1f));
		camera.UnlockVertAngle();
	}
	SUBCASE("a unit further away")
	{
		AUnit* other = park.manager->CreateUnit("jeep", TVector3(20.0f, 0.0f, 30.0f), TVector3(1.0f, 0.0f, 0.0f));
		park.managers.unitSelection.SetSelectedUnit(other);
		camera.SetForwardsOffsetHack(5.0f);
		camera.OnUpdate(0.1f);
		CHECK(camera.GetFocalPoint().x > 55.0f); // starts to move
		camera.OnUpdate(1.0f);
		CheckVector(camera.GetFocalPoint(), 25.0f, 0.0f, 30.0f);
	}
	SUBCASE("up and down")
	{
		const float pitch = camera.ConstDefaultPitch();
		camera.InputPushBackwards(0.01f); // the end is 30 degrees away, so at full speed
		CHECK(camera.ConstDefaultPitch() == Approx(pitch + 0.01f * 2.0f * 0.4f));
		for (int i = 0; i < 100; ++i)
			camera.InputPushForwards(1.0f);
		CHECK(camera.ConstDefaultPitch() >= -30.001f * TMath::PI / 180.0f);
	}

	TVector3 position;
	TQuaternion orientation;
	AFollowCamera::CalcCameraParameters(park.unit, 0.0f, 0.0f, position, orientation, 2.0f, 5.0f);
	CheckVector(position, 60.0f + 2.0f - 40.0f, 0.0f, 60.0f);

	AMiniGameFollowCamera mini;
	mini.SetExtraDist(5.0f);
	CHECK(mini.GetDesiredDist() == 40.0f);
	mini.ClearInterpolateFlag();
	mini.OnUpdate(0.01f); // there at once
	const TVector3 unitPosition = park.managers.unitSelection.GetSelectedUnit()->GetSteer().GetPosition();
	CheckVector(mini.GetFocalPoint(), unitPosition.x, 0.0f, unitPosition.z);
}

TEST_CASE("ATacMapCamera: looks down on the map" * doctest::skip(JPOG_TEST_TERRAIN == 0))
{
	CameraPark park;
	AWorldCamera world;
	ATacMapCamera camera;
	camera = world;
	CHECK_FALSE(camera.HasFinished());
	camera.StopAllInterpolations();
	CHECK(camera.HasFinished());
	TVector3 direction;
	camera.GetFacing(direction);
	CheckVector(direction, 0.0f, 1.0f, 0.0f);
	CHECK(camera.GetDistance() == Approx(60.0f));

	camera.SetFocalPoint(TVector3(64.0f, -7.0f, 64.0f), false);
	camera.InputPushForwards(0.1f);
	CHECK(camera.GetFocalPoint().z == Approx(69.5f));
	camera.InputPushBackwards(0.1f); // as in the original
	CHECK(camera.GetFocalPoint().z == Approx(75.0f));
	camera.InputPushLeft(0.1f);
	CHECK(camera.GetFocalPoint().x == Approx(58.5f));

	camera.SettMaxDistance(200.0f);
	CHECK(camera.ConstMaxDistance() == 200.0f);
	camera.Reset();
	camera.ZoomOutTo(50.0f); // it is further already
	camera.SetUpdateModifier(2.0f);
	CHECK(camera.OnUpdate(0.01f));
	CHECK(camera.HasFinished());
}

TEST_CASE("AFreeCamera: flies" * doctest::skip(JPOG_TEST_TERRAIN == 0))
{
	CameraPark park;
	AFreeCamera camera;
	camera.StopAllInterpolations();
	camera.SetFocalPoint(TVector3(64.0f, -7.0f, 64.0f), false);
	camera.SetFacing(TVector3(0.6f, -0.8f, 0.0f));
	camera.InputPushForwards(0.1f); // 10 m
	CheckVector(camera.GetFocalPoint(), 70.0f, -15.0f, 64.0f);
	camera.InputPushBackwards(0.1f);
	CheckVector(camera.GetFocalPoint(), 64.0f, -7.0f, 64.0f);
	camera.SetLockHeight(true);
	camera.InputPushForwards(0.1f);
	CheckVector(camera.GetFocalPoint(), 74.0f, -7.0f, 64.0f);
	camera.InputPushBackwards(0.1f);
	CheckVector(camera.GetFocalPoint(), 64.0f, -7.0f, 64.0f);
	const float rotation = camera.GetRotation();
	camera.InputRotateLeft(0.1f);
	CHECK(camera.GetRotation() == Approx(rotation - 0.2f));
	const float pitch = camera.GetPitch();
	camera.InputZoomOut(0.1f); // turns up
	CHECK(camera.GetPitch() == Approx(pitch + 0.2f));
}

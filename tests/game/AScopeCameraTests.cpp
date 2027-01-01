#include "game/AConstants.h"
#include "game/AGUISystem.h"
#include "game/AScopeCamera.h"
#include "game/SecurityPark.h"
#include "toshi/kernel/math/TMath.h"

#include <cmath>
#include <doctest/doctest.h>

using Toshi::TMath;
using Toshi::TVector2;
using Toshi::TVector3;
using Types = AConstantTypes;

namespace
{

TVector3 Facing(const ACamera& camera)
{
	TVector3 direction;
	camera.GetFacing(direction);
	return direction;
}

void CheckNear(const TVector3& actual, const TVector3& expected)
{
	CHECK(actual.x == doctest::Approx(expected.x).epsilon(0.001));
	CHECK(actual.y == doctest::Approx(expected.y).epsilon(0.001));
	CHECK(actual.z == doctest::Approx(expected.z).epsilon(0.001));
}

struct ScopePark : jpog::test::SecurityPark
{
	AScopeCamera camera;
	TVector2 size;
	ScopePark() : SecurityPark("ASecurityCameraComponent", "")
	{
		const AWorldCamera previous; // the flags are only set when it takes over
		camera.operator=(previous);
		ACamera::GetGuiScreenSize(size);
	}
};

} // namespace

TEST_SUITE("AScopeCamera")
{
	TEST_CASE_FIXTURE(ScopePark, "starts with the cursor in the middle")
	{
		CHECK(camera.GetAimCursorInScreenCoords().x == size.x * 0.5f);
		CHECK(camera.GetAimCursorInScreenCoords().y == size.y * 0.5f);
		CHECK_FALSE(camera.IsAimCursorLocked());
		CHECK(camera.GetTargetSelectionType() == 1);
		CHECK(camera.ConstMinPitch() == doctest::Approx(-TMath::PI / 4.0f));
		CHECK(camera.ConstMaxPitch() == doctest::Approx(TMath::PI / 6.0f));
	}

	TEST_CASE_FIXTURE(ScopePark, "looks from its base")
	{
		camera.SetBasePosition(TVector3(10.0f, -20.0f, 30.0f));
		camera.SetBaseFacing(TVector3(0.0f, 0.0f, 1.0f));
		camera.OnUpdate(0.1f);
		CheckNear(camera.GetPosition(), TVector3(10.0f, -20.0f, 30.0f));
		CheckNear(Facing(camera), TVector3(0.0f, 0.0f, 1.0f));

		const TVector3 aside(0.6f, 0.0f, 0.8f);
		camera.SetFacing(aside);
		CheckNear(Facing(camera), aside);
		camera.SnapFacingToBaseFacing();
		camera.OnUpdate(0.1f);
		CheckNear(Facing(camera), TVector3(0.0f, 0.0f, 1.0f));
	}

	TEST_CASE_FIXTURE(ScopePark, "turns only as far as the bounds")
	{
		camera.SetBaseFacing(TVector3(0.0f, 0.0f, 1.0f));
		camera.SetHorizBoundAngle(0.5f);
		camera.SetFacing(TVector3(1.0f, 0.0f, 0.0f));
		CheckNear(Facing(camera), TVector3(std::sin(0.5f), 0.0f, std::cos(0.5f)));
		camera.SetFacing(TVector3(-1.0f, 0.0f, 0.0f));
		CheckNear(Facing(camera), TVector3(-std::sin(0.5f), 0.0f, std::cos(0.5f)));

		camera.SetVertBoundAngleUp(0.25f);
		camera.SetFacing(TVector3(0.0f, -1.0f, 0.001f));
		CheckNear(Facing(camera), TVector3(0.0f, -std::sin(0.25f), std::cos(0.25f)));
		camera.SetVertBoundAngleDown(0.125f);
		camera.SetFacing(TVector3(0.0f, 1.0f, 0.001f));
		CheckNear(Facing(camera), TVector3(0.0f, std::sin(0.125f), std::cos(0.125f)));
	}

	TEST_CASE_FIXTURE(ScopePark, "the input moves the cursor, and at a border the view")
	{
		camera.SetBaseFacing(TVector3(0.0f, 0.0f, 1.0f));
		const TVector2 start = camera.GetAimCursorInScreenCoords();
		AddConstants("MiniGameScopeXMinSpeed = 0.5; MiniGameScopeYMinSpeed = 0.5; MiniGameScopeLockXSpeed = 1; "
		             "MiniGameScopeLockYSpeed = 1; ",
		             "");
		const float speed = AConstants::GetFloatConstant(Types::MiniGameScopeXMinSpeed);
		REQUIRE(speed > 0.0f);
		camera.InputPushRight(0.01f);
		CHECK(camera.GetAimCursorInScreenCoords().x == doctest::Approx(start.x + speed * 0.01f * size.x));
		CHECK(camera.GetAimCursorInScreenCoords().y == start.y);
		camera.InputPushLeft(0.01f);
		camera.InputPushForwards(0.01f);
		CHECK(camera.GetAimCursorInScreenCoords().x == doctest::Approx(start.x));
		CHECK(camera.GetAimCursorInScreenCoords().y < start.y);
		camera.InputPushBackwards(0.01f);
		camera.OnUpdate(0.1f);
		CheckNear(Facing(camera), TVector3(0.0f, 0.0f, 1.0f));

		camera.InputPushRight(1000.0f);
		const float right = camera.GetAimCursorInScreenCoords().x;
		CHECK(right > start.x);
		CHECK(right < size.x);
		camera.SnapFacingToBaseFacing();
		camera.InputPushRight(0.01f);
		CHECK(camera.GetAimCursorInScreenCoords().x == right);
		camera.OnUpdate(0.1f);
		CHECK(Facing(camera).x > 0.0f);
	}

	TEST_CASE_FIXTURE(ScopePark, "a locked cursor stays in the middle")
	{
		camera.SetBaseFacing(TVector3(0.0f, 0.0f, 1.0f));
		AddConstants("MiniGameScopeXMinSpeed = 0.5; MiniGameScopeYMinSpeed = 0.5; MiniGameScopeLockXSpeed = 1; "
		             "MiniGameScopeLockYSpeed = 1; ",
		             "");
		camera.OnUpdate(0.1f);
		camera.InputPushRight(0.05f);
		TVector3 origin;
		TVector3 aim;
		camera.GetTargetRay(origin, aim);
		CHECK(aim.x > 0.0f);
		camera.LockAimCursor(true);
		CHECK(camera.IsAimCursorLocked());
		CHECK(camera.GetAimCursorInScreenCoords().x == size.x * 0.5f);
		CheckNear(Facing(camera), aim);

		camera.InputPushLeft(0.1f);
		CHECK(camera.GetAimCursorInScreenCoords().x == size.x * 0.5f);
		camera.OnUpdate(0.1f);
		CHECK(Facing(camera).x < aim.x);
		camera.LockAimCursor(false);
		CHECK_FALSE(camera.IsAimCursorLocked());
	}

	TEST_CASE_FIXTURE(ScopePark, "aims at a place")
	{
		camera.SetBasePosition(TVector3(0.0f, -10.0f, 0.0f));
		camera.SetBaseFacing(TVector3(0.0f, 0.0f, 1.0f));
		camera.OnUpdate(0.1f);
		const TVector3 place(5.0f, -12.0f, 50.0f);
		camera.SetAimToPos(place);
		TVector3 origin;
		TVector3 aim;
		camera.GetTargetRay(origin, aim);
		TVector3 expected(5.0f, -2.0f, 50.0f);
		expected.Normalise();
		CheckNear(origin, TVector3(0.0f, -10.0f, 0.0f));
		CheckNear(aim, expected);
	}

	TEST_CASE_FIXTURE(ScopePark, "a recoil moves the view but not the base ray")
	{
		camera.SetBaseFacing(TVector3(0.0f, 0.0f, 1.0f));
		camera.OnUpdate(0.1f);
		camera.Recoil(0.2f, 1.0f);
		camera.OnUpdate(0.5f);
		CheckNear(Facing(camera), TVector3(0.0f, -std::sin(0.1f), std::cos(0.1f)));
		TVector3 origin;
		TVector3 base;
		camera.GetBaseTargetRay(origin, base);
		CheckNear(base, TVector3(0.0f, 0.0f, 1.0f));
		camera.OnUpdate(0.6f);
		CheckNear(Facing(camera), TVector3(0.0f, 0.0f, 1.0f));
	}

	TEST_CASE_FIXTURE(ScopePark, "zooms")
	{
		camera.SetZoomEffect(4.0f);
		CHECK(camera.GetFieldOfView() == doctest::Approx(ACamera::DEFAULT_FIELDOFVIEW / 4.0f));
	}

	TEST_CASE_FIXTURE(ScopePark, "follows a unit until it is gone")
	{
		CreateTower();
		AUnit* unit = building;
		const TVector3 place = unit->GetSteer().GetPosition();
		camera.AttachToUnit(unit, -1, false, true);
		CheckNear(camera.GetPosition(), place);
		unit->GetSteer().SetPosition(place + TVector3(5.0f, 0.0f, 0.0f));
		camera.OnUpdate(0.1f);
		CheckNear(camera.GetPosition(), place);

		camera.AttachToUnit(unit, "no locator", true, false);
		unit->GetSteer().SetPosition(place);
		camera.OnUpdate(0.1f);
		CheckNear(camera.GetPosition(), place);
		camera.StopAttachToUnit();
		unit->GetSteer().SetPosition(place + TVector3(5.0f, 0.0f, 0.0f));
		camera.OnUpdate(0.1f);
		CheckNear(camera.GetPosition(), place);
	}
}

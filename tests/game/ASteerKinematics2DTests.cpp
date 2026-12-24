#include "game/AStationarySteer.h"
#include "game/ASteerKinematics2D.h"
#include "game/ASteerTraits.h"
#include "game/SaveFixture.h"
#include "game/TestGameKernel.h"

#include <cmath>
#include <doctest/doctest.h>

using Toshi::TVector3;

namespace
{

ASteerTraits Traits()
{
	ASteerTraits traits;
	traits.m_fMass = 2.0f;
	traits.m_fMaxForce = 60.0f;   // 30 m/s²: 1 m/s in each step
	traits.m_fMaxTurnRate = 3.0f; // 0.1 radians in each step
	traits.m_fMaxSpeed = 10.0f;
	traits.m_fGoalToleranceSquared = 0.25f;
	return traits;
}

void SetGround(float slope)
{
	jpog::test::g_fnGroundHeight = [slope](float x, float) { return slope * x; };
}

} // namespace

TEST_CASE("ASteerKinematics2D: moves in steps of a 30th of a second")
{
	SetGround(0.5f);
	const ASteerTraits traits = Traits();
	ASteerKinematics2D kinematics;
	kinematics.Create(TVector3(0.0f, 0.0f, 0.0f), TVector3::VEC_POSX, traits, 0.0f);
	kinematics.SetDesiredSpeed(3.0f);

	kinematics.Update(0.02f, nullptr); // less than a step: all of it at once
	CHECK(kinematics.GetSpeed() == doctest::Approx(0.6f));
	CHECK(kinematics.GetPosition().x == doctest::Approx(0.012f));
	CHECK(kinematics.GetPosition().y == doctest::Approx(-0.006f)); // y points down

	kinematics.Update(0.04f, nullptr); // a bit more than a step: two halves
	CHECK(kinematics.GetSpeed() == doctest::Approx(1.8f));
	CHECK(kinematics.GetPosition().x == doctest::Approx(0.012f + 0.02f * 1.2f + 0.02f * 1.8f));

	kinematics.Update(0.1f, nullptr);
	CHECK(kinematics.GetSpeed() == 3.0f);
	kinematics.SetDesiredSpeed(0.0f);
	kinematics.Update(1.0f, nullptr);
	CHECK(kinematics.GetSpeed() == 0.0f);

	const float x = kinematics.GetPosition().x;
	kinematics.SetSpeed(5.0f);
	kinematics.SetPinnedPosition(true);
	kinematics.Update(1.0f, nullptr);
	CHECK(kinematics.GetPosition().x == x);
	kinematics.SetPinnedPosition(false);
	kinematics.SetLockToGround(false);
	SetGround(100.0f);
	const float y = kinematics.GetPosition().y;
	kinematics.Update(0.01f, nullptr);
	CHECK(kinematics.GetPosition().x > x);
	CHECK(kinematics.GetPosition().y == y);
}

TEST_CASE("ASteerKinematics2D: turns to a target")
{
	SetGround(0.0f);
	const ASteerTraits traits = Traits();
	ASteerKinematics2D kinematics;
	kinematics.Create(TVector3(0.0f, 0.0f, 0.0f), TVector3::VEC_POSX, traits, 0.0f);
	CHECK(kinematics.Seek(TVector3(0.4f, 9.0f, 0.0f))); // the height doesn't count
	CHECK_FALSE(kinematics.Seek(TVector3(0.0f, 0.0f, 4.0f)));
	CHECK_FALSE(kinematics.IsFacingAtDesiredFacing());
	kinematics.Update(1.0f / 30.0f, nullptr);
	CHECK(kinematics.GetFacingDir().x == doctest::Approx(std::cos(0.1f)));
	CHECK(kinematics.GetFacingDir().z == doctest::Approx(std::sin(0.1f)));
	kinematics.Update(1.0f, nullptr);
	CHECK(kinematics.IsFacingAtDesiredFacing());
	CHECK(kinematics.GetFacingDir().z == 1.0f);

	CHECK_FALSE(kinematics.SeekFacing(TVector3(3.0f, 0.0f, 0.0f), TVector3::VEC_POSX, 4.0f, 16.0f));
	CHECK(kinematics.IsFacingAtDesiredFacing()); // too near to turn
	CHECK(kinematics.SeekFacing(TVector3(3.0f, 0.0f, 0.0f), TVector3::VEC_POSX, 9.0f, 9.0f));
	CHECK_FALSE(kinematics.IsFacingAtDesiredFacing());

	kinematics.SetSeekConstant(TVector3(-2.0f, 0.0f, 0.0f));
	CHECK(kinematics.IsSeekingConstant());
	kinematics.SetSpeed(2.0f);
	for (int i = 0; i < 150 && kinematics.IsSeekingConstant(); ++i)
		kinematics.Update(1.0f / 30.0f, nullptr);
	CHECK_FALSE(kinematics.IsSeekingConstant());
	CHECK((kinematics.GetPosition() - TVector3(-2.0f, 0.0f, 0.0f)).Magnitude() < 0.7f);

	// An offset puts the target to the side.
	kinematics.SetPosition(TVector3(0.0f, 0.0f, 0.0f));
	kinematics.SetSeekOffset(2.0f);
	kinematics.SetSeekConstant(TVector3(10.0f, 0.0f, 0.0f));
	CHECK(kinematics.GetSeekTarget().x == 10.0f);
	CHECK(std::fabs(kinematics.GetSeekTarget().z) == 2.0f);
}

TEST_CASE("ASteerKinematics2D: is saved, and continues another movement")
{
	const TestGameKernel kernel;
	SetGround(0.0f);
	const ASteerTraits traits = Traits();
	ASteerKinematics2D kinematics;
	kinematics.Create(TVector3(1.0f, 2.0f, 3.0f), TVector3::VEC_POSZ, traits, 2.0f);
	kinematics.SetSeekConstant(TVector3(5.0f, 0.0f, 5.0f));

	const jpog::test::TemporaryFolder folder("jpog_save_kinematics");
	const std::string text = jpog::test::SaveText(folder, [&](ASaveData& data) { CHECK(kinematics.Serialise(data)); });
	ASteerKinematics2D loaded;
	jpog::test::LoadText(folder, [&](ASaveData& data) { CHECK(loaded.Deserialise(data, traits)); });
	CHECK(loaded.IsSeekingConstant());
	CHECK(loaded.GetPosition().IsEqual(kinematics.GetPosition()));
	CHECK(jpog::test::SaveText(folder, [&](ASaveData& data) { CHECK(loaded.Serialise(data)); }) == text);
}

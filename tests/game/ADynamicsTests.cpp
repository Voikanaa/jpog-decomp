#include "game/ADynamics.h"
#include "game/ADynamicsSteer.h"
#include "game/AServoMotor.h"
#include "game/Airfield.h"
#include "game/TestSoundManager.h"

#include <cmath>
#include <doctest/doctest.h>

using jpog::test::Airfield;
using Toshi::TQuaternion;
using Toshi::TVector3;

TEST_SUITE("ADynamics")
{
	TEST_CASE("something thrown falls, bounces and comes to rest")
	{
		Airfield park;
		ADynamics wreck;
		wreck.UseIntegration_Euler();
		wreck.SetCurrentPosition(TVector3(60.0f, -30.0f, 60.0f));
		CHECK_FALSE(wreck.OnUpdate(0.1f)); // not thrown yet
		CHECK(wreck.CurrentPosition().x == 60.0f);
		wreck.SetBounceFactor(0.3f);
		wreck.SetRollSpeedToVelocityRatio(0.5f);
		wreck.StartTumbleEffect(TVector3(2.0f, 0.0f, 0.0f));
		CHECK_FALSE(wreck.OnUpdate(0.1f));
		CHECK(wreck.CurrentPosition().x == doctest::Approx(60.2f));
		CHECK(wreck.CurrentPosition().y == -30.0f); // gravity counts from the next step
		CHECK_FALSE(wreck.OnUpdate(0.1f));
		CHECK(wreck.CurrentPosition().y == doctest::Approx(-29.902f));
		int steps = 0;
		while (steps < 1000 && !wreck.OnUpdate(0.1f))
			++steps;
		CHECK(steps < 1000);
		CHECK(wreck.IsAtRest());
		CHECK(wreck.CurrentPosition().x > 62.0f);
		CHECK(wreck.CurrentOrientation().w != 1.0f);
	}

	TEST_CASE("it stops at the edge of the map")
	{
		Airfield park;
		ADynamics wreck;
		wreck.UseIntegration_Euler();
		wreck.SetCurrentPosition(TVector3(1.0f, -30.0f, 60.0f));
		wreck.StartTumbleEffect(TVector3(-20.0f, 0.0f, 0.0f));
		CHECK(wreck.OnUpdate(0.1f));
		CHECK(wreck.IsAtRest());
		CHECK(wreck.CurrentPosition().x == 1.0f);
	}

	TEST_CASE("the steering turns around an offset")
	{
		ADynamicsSteer steer;
		TVector3 position(5.0f, 6.0f, 7.0f);
		steer.SetPosition(position);
		steer.SetPositionOffset(TVector3(1.0f, 2.0f, 3.0f));
		CHECK(steer.GetPosition().x == 4.0f);
		CHECK(steer.GetPosition().y == 4.0f);
		CHECK(steer.GetPosition().z == 4.0f);
		CHECK(steer.HasQuaternionOrientation());
		TQuaternion orientation;
		steer.GetOrientation(orientation);
		CHECK(orientation.w == 1.0f);
		CHECK_FALSE(steer.IsAtRest());
	}
}

TEST_SUITE("AServoMotor")
{
	TEST_CASE("the pitch follows the speed")
	{
		Airfield park;
		AServoMotor motor;
		motor.SetMotorSpeed(0.5f); // no sound yet
		CHECK(motor.GetSoundChannel() == -1);
		motor.CreateSound(TVector3::VEC_ZERO);
		const int channel = motor.GetSoundChannel();
		REQUIRE(channel != -1);
		motor.SetMotorSpeed(0.5f);
		CHECK(jpog::test::g_aChannels[channel].pitch == 0.5f);
		CHECK(jpog::test::g_aChannels[channel].volume == 0.3f);
		CHECK_FALSE(jpog::test::g_aChannels[channel].isPaused);
		motor.SetMotorSpeed(5.0f);
		CHECK(jpog::test::g_aChannels[channel].pitch == 1.0f);
		motor.SetMotorSpeed(0.0f);
		CHECK(jpog::test::g_aChannels[channel].pitch == 0.1f);
		CHECK(jpog::test::g_aChannels[channel].volume == 0.0f);
		motor.DestroySound();
		CHECK(motor.GetSoundChannel() == -1);
		CHECK(jpog::test::g_aChannels.count(channel) == 0);
	}
}

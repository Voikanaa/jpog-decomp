#include "game/AOptions.h"
#include "game/StateLink.h"
#include "game/TestGameKernel.h"
#include "game/TestVibrations.h"

#include <doctest/doctest.h>

using doctest::Approx;
using Toshi::TVector4;

namespace
{

constexpr float FOREVER = 1000.0f;

class ShakingController : public Toshi::TInputDeviceController
{
public:
	bool Acquire() override { return true; }
	bool Unacquire() override { return true; }
	void Release() override {}
	void Update(float) override {}
	int ProcessEvents(InputEmitter&, float) override { return 0; }
	bool StartRepeat(int, float, float) override { return true; }
	int GetButtonCount() override { return 0; }
	int GetAxisCount() override { return 0; }
	int GetAxisInt(int, int) const override { return 0; }
	float GetAxisFloat(int, int) const override { return 0.0f; }
	void SetVibration(VIBRATION_ACTUATOR actuator, float strength) override
	{
		if (actuator == 0)
			m_afStrengths.push_back(strength);
		else
			++m_iOthers;
	}

	std::vector<float> m_afStrengths;
	int m_iOthers = 0; // calls for another motor
};

struct VibrationFixture
{
	VibrationFixture()
	{
		REQUIRE(manager.OnCreate());
		manager.Activate(true);
		Use(&controller);
		manager.SetFeelerPosition(TVector4(0.0f, 0.0f, 0.0f, 1.0f));
	}
	~VibrationFixture() { manager.OnDestroy(); }

	static void Use(Toshi::TInputDeviceController* device)
	{
		AInputHandler::ControllerChangeEvent event{nullptr, device};
		jpog::GetControllerChangeEmitter()->Throw(&event);
	}
	void Add(float distance, float strength, float duration = FOREVER, int type = 0)
	{
		manager.AddVibration(TVector4(distance, 0.0f, 0.0f, 1.0f), strength, duration, 10.0f, 20.0f, type);
	}
	float Update(float deltaTime = 1.0f)
	{
		manager.OnUpdate(deltaTime);
		return controller.m_afStrengths.empty() ? -1.0f : controller.m_afStrengths.back();
	}

	TestGameKernel kernel;
	AOptions options;
	ShakingController controller;
	jpog::test::TestVibrationManager manager{false};
};

} // namespace

TEST_SUITE("AVibrationManager")
{
	TEST_CASE("It becomes weaker with the distance")
	{
		VibrationFixture fixture;
		CHECK(AVibrationManager::GetVibrationManager() == &fixture.manager);
		CHECK(fixture.Update() == -1.0f); // nothing to tell the controller
		SUBCASE("near")
		{
			fixture.Add(10.0f, 0.5f);
			CHECK(fixture.Update() == 0.5f);
			fixture.Update();
			CHECK(fixture.controller.m_afStrengths.size() == 1); // only when it changes
		}
		SUBCASE("between the radii")
		{
			fixture.Add(15.0f, 0.8f);
			CHECK(fixture.Update() == Approx(0.2f)); // half of the way, squared
		}
		SUBCASE("far")
		{
			fixture.Add(20.0f, 1.0f);
			CHECK(fixture.Update() == -1.0f);
		}
		SUBCASE("the strongest counts, and no more than 1")
		{
			fixture.Add(0.0f, 0.3f);
			fixture.Add(0.0f, 7.0f);
			fixture.Add(0.0f, 0.4f);
			CHECK(fixture.Update() == 1.0f);
		}
	}

	TEST_CASE("It becomes weaker with the time")
	{
		VibrationFixture fixture;
		SUBCASE("evenly")
		{
			fixture.Add(0.0f, 0.8f, 4.0f, 1);
			CHECK(fixture.Update() == 0.8f);
			CHECK(fixture.Update() == Approx(0.6f));
			CHECK(fixture.Update() == Approx(0.4f));
		}
		SUBCASE("fast at first")
		{
			fixture.Add(0.0f, 0.8f, 4.0f, 2);
			CHECK(fixture.Update() == 0.8f);
			CHECK(fixture.Update() == Approx(0.45f));
			CHECK(fixture.Update() == Approx(0.2f));
		}
		SUBCASE("not at all")
		{
			fixture.Add(0.0f, 0.8f, 2.0f);
			for (int i = 0; i < 3; ++i)
				CHECK(fixture.Update() == 0.8f);
			CHECK(fixture.Update() == 0.0f); // over
			CHECK(fixture.manager.GetInnerRadii().empty());
		}
	}

	TEST_CASE("There is room for 128")
	{
		VibrationFixture fixture;
		for (int i = 0; i < 130; ++i)
			fixture.Add(0.0f, 0.5f);
		CHECK(fixture.manager.GetInnerRadii().size() == 128);
		CHECK(fixture.Update() == 0.5f);
		fixture.manager.RemoveAllVibrations();
		CHECK(fixture.controller.m_afStrengths.back() == 0.0f);
		CHECK(fixture.controller.m_iOthers == 1);
		fixture.Add(0.0f, 0.25f);
		CHECK(fixture.manager.GetInnerRadii().size() == 1);
		CHECK(fixture.Update() == 0.25f);
	}

	TEST_CASE("The controller rests while the manager is not active")
	{
		VibrationFixture fixture;
		fixture.Add(0.0f, 0.5f);
		fixture.Update();
		fixture.manager.Activate(false);
		CHECK(fixture.controller.m_afStrengths.back() == 0.0f);
		fixture.manager.Activate(true);
		CHECK(fixture.controller.m_afStrengths.back() == 0.5f);
		// Another controller doesn't change that, but none does.
		VibrationFixture::Use(&fixture.controller);
		CHECK(fixture.manager.IsActive());
		VibrationFixture::Use(nullptr);
		CHECK_FALSE(fixture.manager.IsActive());
		VibrationFixture::Use(&fixture.controller);
		CHECK_FALSE(fixture.manager.IsActive());
	}

	TEST_CASE("The options say whether it is active")
	{
		VibrationFixture fixture;
		CHECK(fixture.manager.SerialiseOptions(fixture.options));
		bool isActive = false;
		CHECK(fixture.options.GetOption("Vibration_Active", isActive));
		CHECK(isActive);
		fixture.options.PutOption("Vibration_Active", false);
		CHECK(fixture.manager.DeserialiseOptions(fixture.options));
		CHECK_FALSE(fixture.manager.IsActive());
	}
}

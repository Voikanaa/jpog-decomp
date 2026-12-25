#include "game/ACameraManager.h"
#include "game/ADriveVehicleState.h"
#include "game/AFollowCamera.h"
#include "game/AGfxTuneStrata.h"
#include "game/AStationarySteer.h"
#include "game/Airfield.h"
#include "game/CameraFixture.h"
#include "game/ScrollingFixture.h"

#include <doctest/doctest.h>
#include <string>

using jpog::test::TestController;
using Toshi::TInputInterface;
using Toshi::TVector3;

namespace
{

// Writes down its commands.
class LoggedSteer : public AStationarySteer
{
public:
	void Command_Elevate(float amount) override { m_oLog << "elevate " << amount << ' '; }
	void Command_Rotate(float amount) override { m_oLog << "rotate " << amount << ' '; }
	void Command_Translate(const Toshi::TVector2& direction) override
	{
		m_oLog << "move " << direction.x << ',' << direction.y << ' ';
	}

	std::ostringstream m_oLog;
};

struct DrivePark : jpog::test::Airfield
{
	DrivePark() : copter(Create(TVector3(40.0f, 0.0f, 40.0f)))
	{
		cameras = static_cast<ACameraManager*>(GetScheduler().CreateTask(ACameraManager::m_sClass, nullptr));
		REQUIRE(cameras->Create());
		jpog::test::g_pCameraManager = cameras;
	}
	~DrivePark()
	{
		jpog::test::g_pCameraManager = nullptr;
		GetScheduler().DestroyTask(*cameras);
		GetScheduler().Update();
	}
	static Toshi::TScheduler& GetScheduler() { return *jpog::GetGameKernel()->GetScheduler(); }

	jpog::test::StateStack states;
	jpog::test::TestHelicopter& copter;
	ACameraManager* cameras;
};

constexpr auto COMMAND_NEXT = static_cast<AGUICommands::eSimJPCommandEnum>(0xA1);
constexpr auto COMMAND_PREVIOUS = static_cast<AGUICommands::eSimJPCommandEnum>(0xA0);
constexpr auto COMMAND_MUCH_MORE = static_cast<AGUICommands::eSimJPCommandEnum>(0xA2);
constexpr auto COMMAND_LESS = static_cast<AGUICommands::eSimJPCommandEnum>(0xA5);

} // namespace

#if JPOG_TEST_TERRAIN
TEST_SUITE("ADriveVehicleState")
{
	TEST_CASE_FIXTURE(DrivePark, "the sticks steer a helicopter")
	{
		auto* below = new AGameState;
		states->TransferControl(below);
		auto* state = new ADriveVehicleState(jpog::GetUnitProxy(copter));
		below->TransferControl(state);
		REQUIRE(&states->GetCurrentGameState() == state);
		CHECK(copter.UserHasControl());
		CHECK(cameras->GetActiveCamera()->IsA(AFollowCamera::m_sClass));
		CHECK(jpog::HudView{state->GetHUDState()}.GetCommand(0) == AGUICommands::COMMAND_BACK);

		auto* steer = new LoggedSteer;
		copter.SwitchToSteering(steer);
		TestController device;
		const TInputInterface::InputEvent left(&device, 0x10019, TInputInterface::EVENT_AXIS_ABSOLUTE, 0.5f, 0.25f);
		CHECK(state->ProcessInput(&left, &states.m_oKeys.m_oMap));
		const TInputInterface::InputEvent right(&device, 0x1001A, TInputInterface::EVENT_AXIS_ABSOLUTE, 0.75f, 0.5f);
		CHECK(state->ProcessInput(&right, &states.m_oKeys.m_oMap));
		CHECK(steer->m_oLog.str() == "move 0.5,-0.25 elevate 0.5 rotate 0.75 ");

		CHECK(state->ProcessCommand(AGUICommands::COMMAND_OK, nullptr));
		CHECK(copter.UserHasControl());
		state->ProcessCommand(AGUICommands::COMMAND_BACK, nullptr);
		CHECK_FALSE(copter.UserHasControl());
		CHECK(ADriveVehicleState::m_sClass.CreateObject() == nullptr);
	}
}

TEST_SUITE("AGfxTuneStrata")
{
	TEST_CASE("changes where the ground looks different")
	{
		jpog::test::ScrollingFixture fixture("jpog_tune_strata");
		auto* state = new AGfxTuneStrata;
		fixture.m_pState->TransferControl(state);
		const auto getMessage = [&]
		{
			state->OnUpdate(0.0f);
			return std::string(
			    Toshi::TCString(jpog::HudView{state->GetHUDState()}.GetStatusMessage().GetLocalisedString())
			        .GetString(0));
		};
		CHECK(getMessage() == "Strata: m_fDeepWaterScale = 0.000000");
		CHECK(state->ProcessCommand(COMMAND_PREVIOUS, nullptr));
		CHECK(state->ProcessCommand(COMMAND_MUCH_MORE, nullptr));
		CHECK(getMessage() == "Strata: m_fDeepWaterScale = 0.500000");
		CHECK(state->ProcessCommand(COMMAND_NEXT, nullptr));
		CHECK(state->ProcessCommand(COMMAND_LESS, nullptr));
		CHECK(getMessage() == "Strata: m_fDeepWaterTranslate = -0.020000");
		for (int i = 0; i < 20; ++i)
			state->ProcessCommand(COMMAND_NEXT, nullptr);
		CHECK(getMessage() == "Detection: m_fPureMountainHeight = 0.000000");
	}
}
#endif

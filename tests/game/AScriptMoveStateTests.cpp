// The camera moves of missions. Expected values are worked out by hand.

#include "game/ACamera.h"
#include "game/AFreeCamera.h"
#include "game/AScriptMoveManager.h"
#include "game/AScriptMoveState.h"
#include "game/AWorldCamera.h"
#include "game/CameraFixture.h"
#include "game/ParkGui.h"
#include "game/TestGameKernel.h"

#include <doctest/doctest.h>
#include <vector>

using ACameraMove::DirectTransition;
using ACameraMove::HermiteTransition;
using Commands = AGUICommands;
using Toshi::TVector3;
using Event = AScriptMoveState::AScriptMoveEvent;

namespace
{

struct Fixture : jpog::test::ParkGui<jpog::test::CameraManagerFixture>
{
	Fixture() : ParkGui("", {}, "jpog_script_move")
	{
		jpog::test::ParkManagerAccess::SetScriptMoveManager(&moves);
		WriteConstants();
		REQUIRE(cameras->SetCameraType(&AWorldCamera::m_sClass));
		GetCamera().StopAllInterpolations();
		from.SetPosition(TVector3(10.0f, -20.0f, 30.0f));
		to.SetPosition(TVector3(50.0f, -20.0f, 30.0f));
	}
	~Fixture()
	{
		listener.Disconnect();
		while (&GetState() != m_pState)
			GetState().RemoveSelf();
		jpog::test::ParkManagerAccess::SetScriptMoveManager(nullptr);
	}

	static bool TSTDCALL OnMove(Fixture* fixture, AScriptMoveState*, Event* event)
	{
		fixture->events.push_back(event->m_eType);
		return true;
	}
	AScriptMoveState& Start(ACameraMove::Transition& transition, bool isFromHere = false, ARootState* next = nullptr)
	{
		auto* state = new AScriptMoveState(&transition, isFromHere, next, 1.0f, 0.5f, 1.0f);
		listener.Connect(&state->GetScriptMoveEventEmitter(), this, OnMove, 0);
		GetState().TransferControl(state);
		return *state;
	}
	AScriptMoveState& Record()
	{
		auto* state = new AScriptMoveState();
		GetState().TransferControl(state);
		return *state;
	}
	ACamera& GetCamera() const { return *cameras->GetActiveCamera(); }
	void MoveCamera(const TVector3& position) const
	{
		GetCamera().SetDistance(0.0f, false);
		GetCamera().SetFocalPoint(position, false);
		GetCamera().StopAllInterpolations();
	}

	AScriptMoveManager moves;
	ACameraMove::Camera from;
	ACameraMove::Camera to;
	std::vector<int> events;
	Toshi::TListener<Fixture, AScriptMoveState, Event> listener;
};

} // namespace

TEST_SUITE("AScriptMoveState")
{
	TEST_CASE_FIXTURE(Fixture, "the camera flies along a way")
	{
		DirectTransition transition(from, to, 4.0f);
		auto* next = new jpog::test::HudState();
		AScriptMoveState& state = Start(transition, false, next);
		CHECK(state.IsPlaying());
		CHECK(events == std::vector<int>{Event::MOVE_STARTED});
		CHECK(GetCamera().IsExactly(AFreeCamera::m_sClass));
		jpog::test::DrawPicture(0.0f);
		CHECK(GetCamera().GetPosition().x == doctest::Approx(10.0f));
		CHECK(AParkManager::GetParkManager()->IsTimeCritical());
		state.OnUpdate(1.0f);
		jpog::test::DrawPicture(1.0f);
		CHECK(GetCamera().GetPosition().x == doctest::Approx(20.0f));

		// Another state in between.
		GetState().TransferControl(new ADissolveState());
		CHECK(events.back() == Event::MOVE_INTERRUPTED);
		CHECK(!AParkManager::GetParkManager()->IsTimeCritical());
		GetState().RemoveSelf();
		REQUIRE(&GetState() == &state);
		CHECK(events.back() == Event::MOVE_STARTED);
		CHECK(GetCamera().GetPosition().x == doctest::Approx(20.0f));

		state.OnUpdate(5.0f);
		jpog::test::DrawPicture(5.0f);
		CHECK(GetCamera().GetPosition().x == doctest::Approx(50.0f));
		CHECK(state.IsPlaying());
		state.OnUpdate(0.1f);
		jpog::test::DrawPicture(0.1f);
		CHECK(events.back() == Event::MOVE_ENDED);
		CHECK(state.GetNextDissolveState() == nullptr);
		CHECK(GetState().IsA(ADissolveState::m_sClass));
		GetState().OnUpdate(1.1f); // black
		CHECK(GetCamera().IsExactly(AWorldCamera::m_sClass));
		GetCamera().StopAllInterpolations(); // it is still on its way
		CHECK(GetCamera().GetFocalPoint().x == doctest::Approx(50.0f));
	}

	TEST_CASE_FIXTURE(Fixture, "a curve starts where the camera is")
	{
		HermiteTransition curve;
		curve.AddKey(from, 0.0f);
		curve.AddKey(to, 2.0f);
		MoveCamera(TVector3(10.0f, -20.0f, 100.0f)); // 70 from the start, which takes 2 seconds
		const float distance = (GetCamera().GetPosition() - from.GetPosition()).Magnitude();
		AScriptMoveState& state = Start(curve, true);
		CHECK(curve.GetLength() == doctest::Approx(2.0f + distance / 35.0f));
		CHECK(state.IsPlaying());
		CHECK(state.ProcessCommand(Commands::COMMAND_CANCEL, nullptr));
		CHECK(!state.IsPlaying());
		CHECK(events.back() == Event::MOVE_ENDED);
	}

	TEST_CASE_FIXTURE(Fixture, "recording")
	{
		AScriptMoveState& state = Record();
		CHECK(!state.IsRecording());
		CHECK(jpog::test::g_iPauses == 1);
		Do(Commands::COMMAND_SEQUENCE);
		CHECK(state.IsRecording());
		Do(Commands::COMMAND_PLACE);
		Do(Commands::COMMAND_FINISH); // one place isn't enough
		CHECK(!state.IsRecording());
		CHECK(GetButton(0) == Commands::COMMAND_BACK);

		for (const auto mode : {Commands::COMMAND_SEQUENCE, Commands::COMMAND_START})
		{
			Do(mode);
			MoveCamera(TVector3(10.0f, 0.0f, 30.0f));
			const TVector3 start = GetCamera().GetPosition();
			Do(Commands::COMMAND_PLACE);
			MoveCamera(TVector3(80.0f, 0.0f, 30.0f));
			const float distance = (GetCamera().GetPosition() - start).Magnitude();
			Do(Commands::COMMAND_PLACE);
			Do(Commands::COMMAND_FINISH);
			CHECK(GetButton(0) == Commands::COMMAND_CANCEL);
			Do(Commands::COMMAND_OK);
			const int index = moves.GetNumTransitions() - 1;
			REQUIRE(index == (mode == Commands::COMMAND_SEQUENCE ? 0 : 1));
			CHECK(distance > 1.0f);
			CHECK(moves.GetTransition(index)->GetLength() == doctest::Approx(distance / 35.0f));
		}
		Do(Commands::COMMAND_BACK);
		state.OnUpdate(0.0f);
		CHECK(&GetState() == m_pState);
		CHECK(jpog::test::g_iPauses == 0);
	}
}

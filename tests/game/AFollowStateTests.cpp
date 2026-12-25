#include "game/ADemoState.h"
#include "game/AFollowState.h"
#include "game/ScrollingFixture.h"

#include <cmath>
#include <string>
#include <vector>

using jpog::test::ScrollingFixture;
using Toshi::TVector3;

namespace
{

class FollowState : public AFollowState
{
public:
	using AFollowState::AFollowState;

	int m_iUpdates = 0;

protected:
	void UpdateSelection() override { ++m_iUpdates; }
};

} // namespace

#if JPOG_TEST_TERRAIN
TEST_SUITE("AFollowState")
{
	TEST_CASE("the camera follows the selected unit")
	{
		ScrollingFixture fixture("jpog_follow_state");
		AUnitSelection& selection = *AParkManager::GetUnitSelection();
		const char* const file = "Flags { UnitFlags = 8193; }\n";
		AUnit& first = fixture.CreateBuilding(file);
		AUnit& second = fixture.CreateBuilding(file, TVector3(0.0f, 0.0f, 1.0f), TVector3(50.0f, 0.0f, 20.0f));
		auto* state = new FollowState(jpog::GetUnitProxy(first));
		CHECK(selection.GetSelectedUnit() == &first);
		fixture.m_pState->TransferControl(state);
		CHECK(fixture.cameras->GetActiveCamera()->IsA(AFollowCamera::m_sClass));
		CHECK(state->GetHUDState().GetHUD() == static_cast<AGUIGameHUD::HUDComponents>(0x59F4B));
		CHECK(state->GetSelectedUnit() == &first);

		state->SetSelectedUnit(nullptr);
		CHECK(state->GetSelectedUnit() == &first);
		CHECK(state->m_iUpdates == 0);
		state->SetSelectedUnit(&second);
		CHECK(state->GetSelectedUnit() == &second);
		CHECK(selection.GetSelectedUnit() == &second);
		CHECK(state->m_iUpdates == 1);

		// Another state selected a unit in the meantime.
		selection.SetSelectedUnit(&first);
		state->OnActivate();
		CHECK(state->GetSelectedUnit() == &first);

		state->OnUpdate(0.1f);
		CHECK(&fixture.m_oStates->GetCurrentGameState() == state);
		state->FlushUnitProxy();
		CHECK(state->GetSelectedUnit() == nullptr);
		state->OnUpdate(0.1f);
		CHECK(&fixture.m_oStates->GetCurrentGameState() == fixture.m_pState);
		CHECK(AFollowState::m_sClass.CreateObject() == nullptr);
	}
}

TEST_SUITE("ADemoState")
{
	// What the camera does at each step, with one update between the steps' ends.
	std::vector<std::string> Play(ScrollingFixture & fixture, ADemoState & state)
	{
		std::vector<std::string> steps;
		for (int i = 0; i < 40 && !state.IsFinished(); ++i)
		{
			state.OnUpdate(0.125f);
			const std::string log = fixture.m_pCamera->TakeLog();
			if (!log.empty())
				steps.push_back(log);
			state.OnUpdate(4.0f); // the next step
			CHECK(fixture.m_pCamera->TakeLog().empty());
		}
		CHECK(state.IsFinished());
		return steps;
	}

	TEST_CASE("shows how the camera moves")
	{
		ScrollingFixture fixture("jpog_demo_state");
		using Steps = std::vector<std::string>;
		ADemoState move(ADemoState::DEMO_MOVE);
		CHECK(Play(fixture, move) == Steps{"L0.125 ", "R0.125 ", "L0.125 ", "F0.125 ", "B0.125 ", "F0.125 "});
		ADemoState rotate(ADemoState::DEMO_ROTATE);
		CHECK(Play(fixture, rotate) == Steps{"<0.125 ", ">0.125 ", "<0.125 "});
		ADemoState zoom(ADemoState::DEMO_ZOOM);
		CHECK(Play(fixture, zoom) == Steps{"+0.125 ", "-0.125 ", "+0.125 "});
	}

	TEST_CASE("the player can only close the mission's messages")
	{
		ScrollingFixture fixture("jpog_demo_input");
		auto* state = new ADemoState(ADemoState::DEMO_MOVE);
		fixture.m_pState->TransferControl(state);
		CHECK(state->ProcessCommand(AGUICommands::COMMAND_NONE, nullptr));
		jpog::test::g_bMissionPaused = true;
		CHECK_FALSE(state->ProcessCommand(AGUICommands::COMMAND_NONE, nullptr));
		state->OnUpdate(4.0f); // time stands still
		jpog::test::g_bMissionPaused = false;
		state->OnUpdate(0.25f);
		state->OnUpdate(0.125f);
		CHECK(fixture.m_pCamera->TakeLog().empty()); // still waits
		state->OnUpdate(0.125f);
		state->OnUpdate(0.125f);
		CHECK(fixture.m_pCamera->TakeLog() == "L0.125 ");
	}
}
#endif

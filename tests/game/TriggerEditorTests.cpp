// The developers' editor for the areas of triggers.

#include "game/AAreaTrigger.h"
#include "game/ATriggerManager.h"
#include "game/ATriggerPlaceState.h"
#include "game/PlacementPark.h"
#include "game/StateFixture.h"
#include "simjpterrain/ASimJPTerrain.h"

#include <cmath>
#include <doctest/doctest.h>
#include <string>
#include <utility>

#if JPOG_TEST_TERRAIN
using Commands = AGUICommands;
using jpog::test::g_aDecals;

namespace
{

struct EditorPark : jpog::test::PlacementPark
{
	EditorPark() : PlacementPark("jpog_trigger_editor")
	{
		jpog::test::ParkManagerAccess::SetTriggerManager(&triggers);
		g_aDecals.clear();
	}
	~EditorPark()
	{
		while (&m_oStates->GetCurrentGameState() != m_pState)
			m_oStates->GetCurrentGameState().RemoveSelf();
		jpog::test::ParkManagerAccess::SetTriggerManager(nullptr);
	}
	static std::string GetMessage(ARootState& state)
	{
		return Toshi::TCString(jpog::HudView{state.GetHUDState()}.GetStatusMessage().GetLocalisedString()).GetString(0);
	}
	// The middles of the marks since the last call; b for blue ones.
	static std::string GetMarks()
	{
		std::string text;
		for (const jpog::test::TestDecal& mark : std::exchange(g_aDecals, {}))
			text += std::to_string(std::lround((mark.min.x + mark.max.x) * 0.5f)) + "," +
			        std::to_string(std::lround((mark.min.y + mark.max.y) * 0.5f)) + (mark.colour.z > 0.0f ? "b " : " ");
		return text;
	}
	void Click(ATriggerPlaceState& state, float x, float z)
	{
		Point(state, x, z);
		CHECK(Do(state, Commands::COMMAND_PLACE));
	}
	AAreaTrigger& Get(int index) { return static_cast<AAreaTrigger&>(*triggers.GetTriggerFromIndex(index)); }
	// A square with the sides 32, whose target is at its first corner.
	void Create(ATriggerPlaceState& state, float x, float z)
	{
		CHECK(Do(state, Commands::COMMAND_PLACE));
		Click(state, x, z);
		Click(state, x + 32.0f, z);
		Click(state, x + 32.0f, z + 32.0f);
		Click(state, x, z + 32.0f);
		Click(state, x, z);
		state.OnUpdate(0.1f);
	}

	ATriggerManager triggers;
};

} // namespace

TEST_SUITE("ATriggerPlaceState")
{
	TEST_CASE_FIXTURE(EditorPark, "makes a trigger with five clicks")
	{
		auto& state = Start(new ATriggerPlaceState());
		CHECK(GetMessage(state) == "MODE: View - TRIGGER: -1");
		CHECK(Do(state, Commands::COMMAND_TOGGLE_VISIBLE)); // nothing to see
		CHECK(Do(state, Commands::COMMAND_DELETE));
		Create(state, 16.0f, 24.0f);
		CHECK(GetMessage(state) == "MODE: View - TRIGGER: 0");
		REQUIRE(triggers.GetTriggerCount() == 1);
		CHECK(Get(0).IsPositionInArea(Toshi::TVector2(20.0f, 50.0f)));
		CHECK_FALSE(Get(0).IsPositionInArea(Toshi::TVector2(60.0f, 50.0f)));
		CHECK(Get(0).GetTargetPos().IsEqual(Toshi::TVector2(16.0f, 24.0f)));
		GetMarks();
		state.Render();
		CHECK(GetMarks() == "16,24 48,24 48,56 16,56 16,24b ");
		state.Render();
		CHECK(GetMarks() == "");
	}

	TEST_CASE_FIXTURE(EditorPark, "takes back points and an unfinished trigger")
	{
		auto& state = Start(new ATriggerPlaceState());
		CHECK(Do(state, Commands::COMMAND_PLACE));
		CHECK(GetMessage(state) == "MODE: Create - TRIGGER: 0");
		Click(state, 16.0f, 16.0f);
		Click(state, 32.0f, 16.0f);
		GetMarks();
		state.Render();
		CHECK(GetMarks() == "16,16 32,16 ");
		CHECK(Do(state, Commands::COMMAND_DELETE));
		CHECK(Do(state, Commands::COMMAND_DELETE)); // the first one stays
		state.Render();
		CHECK(GetMarks() == "16,16 ");
		CHECK(Do(state, Commands::COMMAND_BACK));
		CHECK(triggers.GetTriggerCount() == 0);
		CHECK(GetMessage(state) == "MODE: View - TRIGGER: -1");
	}

	TEST_CASE_FIXTURE(EditorPark, "goes through the triggers and deletes them")
	{
		auto& state = Start(new ATriggerPlaceState());
		Create(state, 16.0f, 16.0f);
		Create(state, 64.0f, 64.0f);
		CHECK(GetMessage(state) == "MODE: View - TRIGGER: 1");
		const auto press = [&](int doodad)
		{
			Toshi::TInputInterface::InputEvent event(&m_oDevice, doodad, Toshi::TInputInterface::EVENT_BUTTON_DOWN);
			CHECK(state.ProcessInput(&event, &m_oStates.m_oKeys.m_oMap));
			return GetMessage(state);
		};
		CHECK(press(0x1000F) == "MODE: View - TRIGGER: 0");
		CHECK(press(0x1000D) == "MODE: View - TRIGGER: 1");
		CHECK(press(0x1000D) == "MODE: View - TRIGGER: 0");
		const bool wasVisible = Get(0).IsVisible();
		CHECK(Do(state, Commands::COMMAND_TOGGLE_VISIBLE));
		CHECK(Get(0).IsVisible() != wasVisible);
		CHECK(Do(state, Commands::COMMAND_TOGGLE_VISIBLE));
		CHECK(Do(state, Commands::COMMAND_DELETE));
		CHECK(triggers.GetTriggerCount() == 1);
	}
}
#endif

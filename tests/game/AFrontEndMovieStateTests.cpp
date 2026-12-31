#include "game/AFrontEndMovieState.h"
#include "game/AMusicManager.h"
#include "game/StateFixture.h"
#include "game/TestSoundManager.h"
#include "pguicore/PGUIDialog.h"

#include <doctest/doctest.h>
#include <string>

using jpog::test::g_oStates;

TEST_CASE("AFrontEndMovieState: ends after ten seconds")
{
	jpog::test::StateFixture states;
	ASoundManager sounds;
	AMusicManager music;
	PGUIDialog dialog;
	std::string name;
	g_oStates.getDialog = [&](const char* wanted)
	{
		name = wanted;
		return &dialog;
	};
	ARootState& parent = states->GetCurrentGameState();
	auto* state = new AFrontEndMovieState();
	CHECK(name == "FrontEndMovie");
	states->TransferControl(state);
	CHECK(dialog.IsVisible());
	CHECK(state->OnUpdate(9.5f));
	CHECK(&states->GetCurrentGameState() == state);
	CHECK(state->OnUpdate(0.5f));
	CHECK(&states->GetCurrentGameState() == &parent);
	CHECK(g_oStates.dialogs.empty());
}

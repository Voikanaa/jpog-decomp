#include "game/ALostControllerState.h"
#include "game/AMoviePlayer.h"
#include "game/AMoviePlayingState.h"
#include "game/AWindowsOptionsDialog.h"
#include "game/StateFixture.h"
#include "game/UnitFiles.h"
#include "gui/TestGui.h"
#include "pguicore/PGUIDialog.h"

#include <doctest/doctest.h>
#include <string>

using jpog::test::g_oStates;
using Toshi::TInputInterface;

namespace
{

// Writes down what it is told.
class LoggedPlayer : public Toshi::AMoviePlayer
{
public:
	bool InitializeMoviePlayer() override
	{
		log += "init ";
		return true;
	}
	bool StartMovie(char* name, bool isLooping, char* sound, bool isLocalised) override
	{
		log += std::string("start ") + name + "/" + sound + (isLooping ? " looping" : "") +
		       (isLocalised ? " localised " : " ");
		isPlaying = true;
		return true;
	}
	bool StopMovie() override
	{
		log += "stop ";
		isPlaying = false;
		return true;
	}
	bool IsMoviePlaying() override { return isPlaying; }

	std::string log;
	bool isPlaying = false;
};

struct MovieFixture : jpog::test::StateFixture
{
	MovieFixture() : base(&(*this)->GetCurrentGameState())
	{
		g_oStates.moviePlayer = &player;
		g_oStates.getGameDialog = [](const Toshi::TClass* dialogClass) -> AGameDialog*
		{
			CHECK(dialogClass == &AWindowsOptionsDialog::m_sClass);
			return nullptr;
		};
	}
	~MovieFixture()
	{
		while (&Current() != base)
			Current().RemoveSelf();
	}
	AMoviePlayingState& Start(ARootState* next = nullptr)
	{
		auto* state = new AMoviePlayingState(AGameController::MOVIE_NONE, "intro", nullptr, false, next, true);
		(*this)->TransferControl(state);
		return *state;
	}
	ARootState& Current() { return (*this)->GetCurrentGameState(); }
	void Send(ARootState& state, int doodad, TInputInterface::EventType type)
	{
		TInputInterface::InputEvent event(&device, doodad, type);
		CHECK(state.ProcessInput(&event, nullptr));
	}

	LoggedPlayer player;
	jpog::test::TestController device;
	ARootState* base;
};

} // namespace

TEST_SUITE("AMoviePlayingState")
{
	TEST_CASE_FIXTURE(MovieFixture, "the game controller plays a movie by its name")
	{
		CHECK(AGameController::PlayMovieExplicit("intro", nullptr));
		CHECK(Current().IsExactly(AMoviePlayingState::m_sClass));
		CHECK(Current().OnUpdate(0.5f));
		CHECK(player.log == "stop init start intro/ ");
	}

	TEST_CASE_FIXTURE(MovieFixture, "plays once and goes back")
	{
		AMoviePlayingState& state = Start();
		CHECK_FALSE(g_oStates.isPointerVisible);
		CHECK(state.OnUpdate(0.5f));
		CHECK(player.log == "init start intro/ localised ");
		CHECK(state.OnUpdate(10.0f));
		CHECK(&Current() == &state);
		player.isPlaying = false;
		player.log = "";
		CHECK(state.OnUpdate(0.5f));
		CHECK(&Current() == base);
		CHECK(g_oStates.isPointerVisible);
		CHECK(player.log == "stop stop ");
	}

	TEST_CASE_FIXTURE(MovieFixture, "keys and mouse buttons skip it, controllers don't")
	{
		AMoviePlayingState& state = Start();
		state.OnUpdate(0.5f);
		Send(state, 0x1000D, TInputInterface::EVENT_BUTTON_DOWN);
		Send(state, 0x3000D, TInputInterface::EVENT_BUTTON_DOWN);
		Send(state, 0x20010, TInputInterface::EVENT_BUTTON_UP);
		state.OnUpdate(0.5f);
		CHECK(&Current() == &state);
		Send(state, 0x20010, TInputInterface::EVENT_BUTTON_DOWN);
		state.OnUpdate(0.5f);
		CHECK(&Current() == base);
		AMoviePlayingState& second = Start();
		Send(second, 0x3000C, TInputInterface::EVENT_BUTTON_DOWN);
		second.OnUpdate(0.5f);
		CHECK(&Current() == base);
	}

	TEST_CASE_FIXTURE(MovieFixture, "another state follows, and a lost controller is told at the end")
	{
		const jpog::test::TemporaryFolder folder("jpog_movie_state");
		jpog::test::SetGameFolder(folder.Get());
		jpog::test::TestGui gui(folder);
		REQUIRE(gui.Load("[style]\ntype = TGUIStyle;\nname = Label;\nwidget = PGUIDialog;\nparam = {text};\n\n"
		                 "[dialog]\ntype = PGUIDialog;\nname = Dialog;\n"
		                 "widget {\ntype = PGUIDialog;\nstyle = Label;\nname = Heading;\n}\n"
		                 "widget {\ntype = PGUIDialog;\nstyle = Label;\nname = Message;\n}\n"));
		g_oStates.getDialog = [&](const char*) { return static_cast<PGUIDialog*>(gui.GetDialog()); };
		g_oStates.screen = gui.m_pScreen;
		auto* next = new ARootState();
		AMoviePlayingState& state = Start(next);
		player.isPlaying = true; // another movie
		state.OnUpdate(0.5f);
		CHECK(player.log == "stop init start intro/ localised ");
		state.ProcessControllerLoss(nullptr);
		CHECK(&Current() == &state);
		player.isPlaying = false;
		state.OnUpdate(0.5f);
		CHECK(Current().IsExactly(ALostControllerState::m_sClass));
		CHECK(Current().GetParent() == next);
		CHECK(next->GetParent() == base);
		next->RemoveSelf(); // before the dialog goes
	}

	TEST_CASE_FIXTURE(MovieFixture, "ends at once without a player")
	{
		g_oStates.moviePlayer = nullptr;
		Start().OnUpdate(0.5f);
		CHECK(&Current() == base);
	}
}

// The codes of the cheats and what they do.

#include "game/ACheatActivator.h"
#include "game/AGUIMenuItem.h"
#include "game/AInputMap.h"
#include "game/AMessagePopupState.h"
#include "game/APlayerInfo.h"
#include "game/MiniGamePark.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"

#include <doctest/doctest.h>
#include <initializer_list>

using Commands = AGUICommands;
using jpog::test::GamePark;
using Toshi::TInputInterface;

namespace
{

constexpr int ANY_KEY = 0x20010;
constexpr int UP_KEY = 0x20011;

struct CheatPark : GamePark
{
	CheatPark() { AParkManager::GetPlayerInfo()->SetInitialMoney(500); }
	~CheatPark()
	{
		while (&GetState() != m_pState) // while the cheats are still there
			GetState().RemoveSelf();
	}

	// How many commands it took until there was a cheat, or 0. Closes the message of the last one without an answer.
	int Enter(std::initializer_list<Commands::eSimJPCommandEnum> commands)
	{
		if (m_pMessage)
			m_pMessage->RemoveSelf();
		m_pMessage = nullptr;
		int count = 0;
		for (Commands::eSimJPCommandEnum command : commands)
		{
			++count;
			if (!cheats.ProcessCheatCodeInput(command))
				continue;
			m_pMessage = &GetState();
			return count;
		}
		return 0;
	}
	static int GetMoney() { return AParkManager::GetPlayerInfo()->GetPlayerMoney(); }

	ACheatActivator cheats;
	ARootState* m_pMessage = nullptr;
};

} // namespace

TEST_SUITE("ACheatActivator")
{
	TEST_CASE_FIXTURE(CheatPark, "a code works once its message is closed")
	{
		CHECK(Enter({Commands::COMMAND_UP, Commands::COMMAND_PREV_SELECTION, Commands::COMMAND_DOWN,
		             Commands::COMMAND_PREV_SELECTION}) == 4);
		REQUIRE(GetState().IsExactly(AMessagePopupState::m_sClass));
		CHECK(GetMoney() == 500);
		static_cast<AMessagePopupState&>(GetState()).OnSelection(Commands::COMMAND_OK);
		CHECK(GetMoney() == 10500);
		CHECK_FALSE(GetState().IsA(AMessagePopupState::m_sClass));
	}

	TEST_CASE_FIXTURE(CheatPark, "only the last eight commands count")
	{
		const auto left = Commands::COMMAND_LEFT;
		CHECK(Enter({Commands::COMMAND_UP, left, left, left, left, left, left, left, left, left}) == 0);
		// Quirk: a code stays there, so that each command starts it again.
		CHECK(Enter({Commands::COMMAND_UP, Commands::COMMAND_PREV_SELECTION, Commands::COMMAND_DOWN,
		             Commands::COMMAND_PREV_SELECTION}) == 4);
		CHECK(Enter({left}) == 1);
		CHECK(Enter({left}) == 1);
		CHECK(Enter({left}) == 1);
		CHECK(Enter({left}) == 1);
		CHECK(Enter({left}) == 0);
		CHECK(Enter({Commands::COMMAND_UP, Commands::COMMAND_PREV_SELECTION, Commands::COMMAND_DOWN}) == 0);
		cheats.ResetCheatCodeInput();
		CHECK(Enter({Commands::COMMAND_PREV_SELECTION}) == 0);
	}

	TEST_CASE_FIXTURE(CheatPark, "takes the keys of six commands")
	{
		AInputMap& map = m_pStates->m_oKeys.m_oMap;
		map.AddInputMapping(Commands::COMMAND_BACK, UP_KEY, TInputInterface::EVENT_BUTTON_DOWN);
		map.AddInputMapping(Commands::COMMAND_UP, UP_KEY, TInputInterface::EVENT_BUTTON_DOWN);
		map.AddInputMapping(Commands::COMMAND_BACK, ANY_KEY, TInputInterface::EVENT_BUTTON_DOWN);
		const auto send = [&](int doodad, TInputInterface::EventType type)
		{
			TInputInterface::InputEvent event(&device, doodad, type);
			return cheats.ProcessCheatCodeInput(&event, &map);
		};
		CHECK_FALSE(send(UP_KEY, TInputInterface::EVENT_BUTTON_DOWN));
		CHECK_FALSE(send(ANY_KEY, TInputInterface::EVENT_BUTTON_DOWN));
		CHECK_FALSE(send(UP_KEY, TInputInterface::EVENT_BUTTON_UP));
		CHECK(Enter({Commands::COMMAND_PREV_SELECTION, Commands::COMMAND_DOWN, Commands::COMMAND_PREV_SELECTION}) == 3);
	}

	TEST_CASE_FIXTURE(CheatPark, "can be started by name")
	{
		Toshi::TLocale* locale = Toshi::TSystem::GetLocale();
		CHECK(cheats.DoMenuCommand(locale->GetTemporary(Toshi::TWString("GiveMoneyBig"))));
		CHECK(GetMoney() == 250500);
		CHECK(cheats.DoMenuCommand(locale->GetTemporary(Toshi::TWString("NoMoney"))));
		CHECK(GetMoney() == 0);
		CHECK_FALSE(cheats.DoMenuCommand(locale->GetTemporary(Toshi::TWString("MoreMoney"))));
	}

	TEST_CASE_FIXTURE(CheatPark, "some stay active")
	{
		CHECK_FALSE(cheats.IsCheatActive(ACheatActivator::CHEAT_DINOSAUR_NO_STRESS));
		cheats.ActivateCheat(ACheatActivator::CHEAT_DINOSAUR_NO_STRESS);
		cheats.ActivateCheat(ACheatActivator::CHEAT_RANGER_RELOAD); // does nothing
		CHECK(cheats.IsCheatActive(ACheatActivator::CHEAT_DINOSAUR_NO_STRESS));
		CHECK_FALSE(cheats.IsCheatActive(ACheatActivator::CHEAT_RANGER_RELOAD));
		cheats.ResetActiveCheats();
		CHECK_FALSE(cheats.IsCheatActive(ACheatActivator::CHEAT_DINOSAUR_NO_STRESS));
	}

	TEST_CASE_FIXTURE(CheatPark, "for all dinosaurs")
	{
		TestDinosaur& carnivore = Create("raptor", Toshi::TVector3(100.0f, 0.0f, 20.0f));
		TestDinosaur& herbivore = Create("brach", Toshi::TVector3(20.0f, 0.0f, 100.0f));
		REQUIRE(carnivore.IsCarnivore() != herbivore.IsCarnivore());
		TestDinosaur& calm = carnivore.IsCarnivore() ? herbivore : carnivore;
		TestDinosaur& stressed = carnivore.IsCarnivore() ? carnivore : herbivore;
		calm.m_afVars[AActiveUnit::VAR_STRESS] = 0.25f;
		cheats.ActivateCheat(ACheatActivator::CHEAT_DINOSAUR_MAX_STRESS);
		CHECK(stressed.m_afVars[AActiveUnit::VAR_STRESS] == 1.0f);
		CHECK(calm.m_afVars[AActiveUnit::VAR_STRESS] == 0.25f);
		cheats.ActivateCheat(ACheatActivator::CHEAT_DINOSAUR_ALL_DIE);
		CHECK(calm.IsUnitDead());
		CHECK(stressed.IsUnitDead());
	}
}

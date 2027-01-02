#pragma once

#include "common/layout.h"
#include "game/AGUICommands.h"
#include "game/AMessagePopupState.h"
#include "game/DeclareClass.h"
#include "toshi/input/TInputInterface.h"
#include "toshi/kernel/TEvent.h"

#include <memory>

class AGUIMenuItem;
class AInputMap;

namespace jpog::test
{
struct CheatAccess;
}

// The cheat codes (SimJP.exe): six keys, in an order that the player must know.
class ACheatActivator : public Toshi::TObject
{
	friend struct jpog::test::CheatAccess;
	JPOG_DECLARE_GAME_CLASS()

public:
	enum Cheats : int // our names, after those in the table
	{
		CHEAT_WEATHER_SUNNY,
		CHEAT_WEATHER_RAIN,
		CHEAT_WEATHER_HEAT,
		CHEAT_WEATHER_NO_TORNADO,
		CHEAT_WEATHER_TORNADO,
		CHEAT_MONEY,
		CHEAT_MONEY_BIG,
		CHEAT_NO_MONEY,
		CHEAT_RESEARCH_ALL,
		CHEAT_DINOSAUR_FULL_DNA,
		CHEAT_DINOSAUR_ALL_DIE,
		CHEAT_DINOSAUR_NO_DISEASE,
		CHEAT_DINOSAUR_ALL_DISEASE,
		CHEAT_DINOSAUR_HALF_DNA,
		CHEAT_DINOSAUR_NO_STRESS,
		CHEAT_DINOSAUR_MAX_STRESS,
		CHEAT_DINOSAUR_SKELETON_TEXTURE,
		CHEAT_FENCE_LOW,
		CHEAT_FENCE_HIGH,
		CHEAT_FENCE_NONE,
		CHEAT_ROAD_NONE,
		CHEAT_VISITOR_NO_DIE_COST,
		CHEAT_VISITOR_ALL_LEAVE,
		CHEAT_VISITOR_MAX_SATISFACTION,
		CHEAT_VISITOR_ALL_DIE,
		CHEAT_PARK_RATING_UP,
		CHEAT_PARK_RATING_THREE_STARS,
		CHEAT_FOSSIL_MARKET_REFRESH,
		CHEAT_FOSSIL_HUNT_UNLOCK_ALL,
		CHEAT_VEHICLE_CRASH,
		CHEAT_JEEP_GUN,
		CHEAT_RANGER_RELOAD, // has no code and does nothing
		CHEAT_UNLOCK_MISSIONS,
		CHEAT_COUNT
	};

	ACheatActivator();
	ACheatActivator(const ACheatActivator&) = delete;
	ACheatActivator& operator=(const ACheatActivator&) = delete;
	~ACheatActivator() override;

	// Whether the key completed a code. A message tells about the cheat, which starts when the player closes that.
	bool ProcessCheatCodeInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map);
	bool ProcessCheatCodeInput(AGUICommands::eSimJPCommandEnum command);
	void ResetCheatCodeInput(); // forgets the keys

	// A menu with all cheats by name, which the game doesn't show. DoMenuCommand is false if there is no such cheat.
	static void TSTDCALL FillCheatMenu(AGUIMenuItem* menu);
	bool DoMenuCommand(const Toshi::TLString& name);

	void TriggerCheatPopup(Cheats cheat);
	void ActivateCheat(Cheats cheat);
	bool IsCheatActive(Cheats cheat); // only of those that last
	void ResetActiveCheats();

private:
	class CheatCodeRef // the names of the members are ours
	{
	public:
		const char* m_szName;
		AGUICommands::eSimJPCommandEnum m_aeCommands[8];
		int m_iLength;
		int m_iText;
	};
	static const CheatCodeRef m_aAllCheats[CHEAT_COUNT];

	// Whether the code is anywhere in the keys that are kept.
	bool IsMatchCheatCode(const AGUICommands::eSimJPCommandEnum* const commands, int length);
	static bool TSTDCALL OnCheatPopupResponse(ACheatActivator* activator, AMessagePopupState* state,
	                                          AMessagePopupState::ResponseEvent* event);

	bool m_abActive[CHEAT_COUNT];
	std::unique_ptr<AGUICommands::eSimJPCommandEnum[]> m_pCommands; // the last ones, in a ring
	int m_iSize;
	int m_iFirst = 0;
	int m_iCount = 0;
	Cheats m_ePopupCheat = CHEAT_COUNT; // the original leaves it undefined
	Toshi::TListener<ACheatActivator, AMessagePopupState, AMessagePopupState::ResponseEvent> m_oPopupListener;
};

JPOG_ASSERT_SIZE(ACheatActivator, 0x50);

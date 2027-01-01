#pragma once

// A park for the small games with the dinosaurs: the player has a car at (30, 0, 30), and the HUD has the dialogs and
// pictures of these games.

#include "game/AMusicManager.h"
#include "game/ATarget.h"
#include "game/AUnitProxy.h"
#include "game/AUnitSelection.h"
#include "game/AWallManager.h"
#include "game/JeepPark.h"
#include "game/ParkGui.h"
#include "game/WallPark.h"
#include "toshi/render/TRenderInterface.h"

#include <doctest/doctest.h>
#include <memory>
#include <string>

namespace jpog::test
{

std::string GetMiniGameDialogs();

struct MiniGamePark : ParkGui<JeepPark>
{
	explicit MiniGamePark(const std::string& dialogs = ""); // more for the HUD
	~MiniGamePark();

	static Toshi::TManagedPtr<AUnitProxy> Proxy(AUnit& unit) { return GetUnitProxy(unit); }
	bool Send(ARootState& state, int doodad, Toshi::TInputInterface::EventType type, float x = 0.0f, float y = 0.0f);
	bool Paints(const std::string& line);

	TestController device;
	ATarget aim;
	std::unique_ptr<AWallManager> walls; // without any walls
};

// The same with music, from which a game is started and into which it returns.
struct GamePark : MiniGamePark
{
	GamePark()
	{
		g_bMissionRunning = false;
		g_bMissionAction = false;
		LoadTexts({{"5141", "Left %1"}, {"5143", "Photos %1"}, {"5144", "Penalty %1"}, {"5145", "Needed %1"}});
		GetState().TransferControl(new TestDefaultState());
		// The button in front of the HUD's others.
		AParkManager::GetUnitSelection()->SetSelectedUnit(nullptr);
	}
	~GamePark()
	{
		while (&GetState() != m_pState) // before the music goes
			GetState().RemoveSelf();
		g_bMissionRunning = false;
		g_bMissionAction = false;
		g_bMissionSafari = false;
	}

	static int GetSound() { return g_aChannels.empty() ? -1 : g_aChannels.rbegin()->second.sound; }
	AGUICommands::eSimJPCommandEnum GetCommand(int button)
	{
		return HudView{GetState().GetHUDState()}.GetCommand(button);
	}

	AMusicManager music;
};

} // namespace jpog::test

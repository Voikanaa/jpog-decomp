#pragma once

// A park for the small games with the dinosaurs: the player has a car at (30, 0, 30), and the HUD has the dialogs and
// pictures of these games.

#include "game/ATarget.h"
#include "game/AUnitProxy.h"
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
	MiniGamePark();
	~MiniGamePark();

	static Toshi::TManagedPtr<AUnitProxy> Proxy(AUnit& unit) { return GetUnitProxy(unit); }
	bool Send(ARootState& state, int doodad, Toshi::TInputInterface::EventType type, float x = 0.0f, float y = 0.0f);
	bool Paints(const std::string& line);

	TestController device;
	ATarget aim;
	std::unique_ptr<AWallManager> walls; // without any walls
};

} // namespace jpog::test

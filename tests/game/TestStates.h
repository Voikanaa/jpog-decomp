#pragma once

#include "game/AGUICommands.h"

#include <functional>
#include <string>
#include <vector>

class ARootState;
class PGUIDialog;

namespace Toshi
{
class TGUIWidget;
class TInputDevice;
} // namespace Toshi

namespace jpog::test
{

// What the game's states ask of unfinished code (StateLink.h).
struct TestStates
{
	int hintUpdates = 0;
	int hudUpdates = 0;
	int buttonUpdates = 0;
	bool isPointerVisible = false;
	int repeatStops = 0;
	int frontEndControllers = 0;
	int gameControllers = 0;
	Toshi::TInputDevice* controller = nullptr;
	AGUICommands::eSimJPCommandEnum commandDown = AGUICommands::COMMAND_NONE; // whose key is held
	std::vector<Toshi::TGUIWidget*> dialogs;                                  // that are shown
	Toshi::TGUIWidget* screen = nullptr;                                      // where they are, or null
	std::function<PGUIDialog*(const char*)> getDialog;                        // by its name
	std::function<ARootState*()> createMainMenu;
};
inline TestStates g_oStates;

} // namespace jpog::test

#pragma once

#include "game/AGUICommands.h"
#include "toshi/kernel/TLocale.h"

#include <functional>
#include <string>
#include <vector>

class AUnitBuilding;
class ADialogFieldManager;
class AGUIRenderObject;
class AGUISystem;
class AGameDialog;
class ARootState;
class PGUIDialog;

namespace Toshi
{
class AMoviePlayer;
class TClass;
class TGUIWidget;
class TInputDevice;
class TRenderInterface;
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
	AGUISystem* guiSystem = nullptr;
	Toshi::TRenderInterface* renderer = nullptr;
	Toshi::AMoviePlayer* moviePlayer = nullptr;
	int movieRenders = 0;
	bool isMovieVisible = false;
	std::string graphicsOptions; // what happened to them
	int repeatStops = 0;
	int frontEndControllers = 0;
	int gameControllers = 0;
	Toshi::TInputDevice* controller = nullptr;
	AGUICommands::eSimJPCommandEnum commandDown = AGUICommands::COMMAND_NONE; // whose key is held
	std::vector<Toshi::TGUIWidget*> dialogs;                                  // that are shown
	Toshi::TGUIWidget* screen = nullptr;                                      // where they are, or null
	std::function<PGUIDialog*(const char*)> getDialog;                        // by its name
	std::function<ARootState*()> createMainMenu;
	std::function<ARootState*()> createDefault;
	std::function<ARootState*(bool isMissionMode)> createScenario;
	std::function<ARootState*(AUnitBuilding& building)> createSecurityCamera;
	std::function<ARootState*(AUnitBuilding& building)> createTurretControl;
	std::function<AGameDialog*(const Toshi::TClass*)> getGameDialog;
	ADialogFieldManager* fieldManager = nullptr;
	std::vector<AGUIRenderObject*> renderObjects;
	int cheatKeys = 0; // since the last reset
	bool isCheatComplete = false;
	int captureRequests = 0;
	int captureFrees = 0;
	int captureState = 0; // a jpog::ScreenCapture
	std::vector<unsigned int> capture;
	bool isAimingWithCamera = false;
	std::vector<AGameDialog*> gameDialogs; // that are shown
	bool isParkDrawn = false;
	bool hasQuit = false;
	float farClip = 0.0f;
	bool isCheatMode = false;
	int framesDrawn = 0;
	Toshi::TLString loadingMessage;
};
inline TestStates g_oStates;

} // namespace jpog::test

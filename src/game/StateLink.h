#pragma once

#include "game/AGUICommands.h"
#include "game/AInputHandler.h"

class ADialogFieldManager;
class AGUIRenderObject;
class AGUISystem;
class AGameDialog;
class AInputMap;
class ARootState;
class AToolbarHudElement;
class AUnitBuilding;
class PGUIDialog;

namespace Toshi
{
class AMoviePlayer;
class TClass;
class TGUIInterface;
class TGUIWidget;
class TInputDevice;
class TRenderInterface;
} // namespace Toshi

// What the game's states need of unfinished code: the GUI (AGUISystem), the input (AInputHandler) and the root task.
// jpog.exe defines these functions with those classes, the tests in TestStates.cpp.
namespace jpog
{

// Show what changed in the AGUIGameHUD of the current state.
void UpdateHintMessage();
void UpdateHUDComponents();
void UpdateContextButtonLabels();

void SetPointerVisible(bool isVisible);
// A dialog of `main.gui`, showing it and hiding it again (AGUISystem).
PGUIDialog* GetSkuDialog(const char* name);
// A game dialog, which is created the first time and then kept; null if it can't be. Showing it where it belongs.
AGameDialog* GetCachedGameDialog(const Toshi::TClass* dialogClass);
void ActivateDialog(AGameDialog* dialog);
void DeactivateDialog(AGameDialog* dialog);
ADialogFieldManager* GetDialogFieldManager();
Toshi::TGUIInterface* GetGUIInterface();
void AddDialog(Toshi::TGUIWidget* dialog);
void RemoveDialog(Toshi::TGUIWidget* dialog);

AGUISystem* GetGameGUISystem(); // of the root task
// The renderer draws the object from then on; those with a smaller order come first.
void AddRenderObject(AGUIRenderObject* object, int order);
void RemoveRenderObject(AGUIRenderObject* object);
Toshi::TRenderInterface* GetRenderInterface();
// A small picture of the next frame, for the photos: wait until it is ready, use it and free it (ARenderer).
enum class ScreenCapture
{
	Waiting,
	Ready,
	Failed
};
void RequestScreenCapture(int width, int height);
ScreenCapture GetScreenCaptureState();
void* GetScreenCaptureBuffer();
void FreeScreenCaptureBuffer();
// Whether the player aims with the camera instead of the mouse (AGameController).
void UseCameraManagerAsTarget(bool isUsed);
Toshi::AMoviePlayer* GetMoviePlayer(); // of the root task; can be null
void RenderMovie();                    // if there is one
void SetMovieVisible(bool isVisible);  // whether RenderMovie draws it

// The settings of AOptionLogic: from the options, back to them, and what they change in the game (ARootTask).
void DeserialiseGraphicsOptions();
void SerialiseGraphicsOptions();
void ResetGraphicsOptions();

void StopKeyRepeats(); // of all input devices
void UseController(Toshi::TInputDevice* controller);
Toshi::TEmitter<AInputHandler, AInputHandler::ControllerChangeEvent>* GetControllerChangeEmitter();
bool IsCommandDown(AGUICommands::eSimJPCommandEnum command); // one of its keys on any device

// The toolbar at the edge of the screen; can be null.
AToolbarHudElement* CreateToolbar();
void DeleteToolbar(AToolbarHudElement* toolbar);

// The codes of the AGameController's ACheatActivator: whether the key completed one, and forgetting the keys.
bool ProcessCheatCodeInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map);
void ResetCheatCodeInput();

ARootState* CreateMainMenuState(); // AFrontEndMainMenuState
ARootState* CreateDefaultState();  // ADefaultState
// AFrontEndScenarioState: the list of the missions, or with false that of the exercises.
ARootState* CreateScenarioState(bool isMissionMode);
ARootState* CreateSecurityCameraState(AUnitBuilding& building); // ASecurityCameraState: the view of its camera
ARootState* CreateTurretControlState(AUnitBuilding& building);  // ATurretControlState: the player has its gun

void SetCheatMode(bool isCheatMode); // of the ARootTask

// What the root task has while there is an AFrontEndState, and the game around a park, which it has while there is an
// AGameState.
void LoadFrontEndController();
void UnloadFrontEndController();
void LoadGameController();
void UnloadGameController();
bool HasGameController();

} // namespace jpog

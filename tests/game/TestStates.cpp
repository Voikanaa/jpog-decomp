#include "game/TestStates.h"

#include "game/AGUISystem.h"
#include "game/AGameDialog.h"
#include "game/AMiniGameState.h"
#include "game/RenderLink.h"
#include "game/StateLink.h"
#include "game/TestParkState.h"
#include "toshi/gui/TGUIWidget.h"

#include <algorithm>

using jpog::test::g_oStates;

void jpog::UpdateHintMessage()
{
	++g_oStates.hintUpdates;
}

void jpog::UpdateHUDComponents()
{
	++g_oStates.hudUpdates;
}

void jpog::UpdateContextButtonLabels()
{
	++g_oStates.buttonUpdates;
}

void jpog::SetPointerVisible(bool isVisible)
{
	g_oStates.isPointerVisible = isVisible;
}

PGUIDialog* jpog::GetSkuDialog(const char* name)
{
	return g_oStates.getDialog(name);
}

void jpog::AddDialog(Toshi::TGUIWidget* dialog)
{
	g_oStates.dialogs.push_back(dialog);
	if (g_oStates.screen)
		g_oStates.screen->AddWidget(dialog, false);
}

void jpog::RemoveDialog(Toshi::TGUIWidget* dialog)
{
	const auto place = std::find(g_oStates.dialogs.begin(), g_oStates.dialogs.end(), dialog);
	if (place != g_oStates.dialogs.end())
		g_oStates.dialogs.erase(place);
	if (g_oStates.screen)
		g_oStates.screen->RemoveWidget(dialog);
}

AGameDialog* jpog::GetCachedGameDialog(const Toshi::TClass* dialogClass)
{
	return g_oStates.getGameDialog(dialogClass);
}

void jpog::ActivateDialog(AGameDialog* dialog)
{
	g_oStates.gameDialogs.push_back(dialog);
	if (g_oStates.guiSystem)
		g_oStates.guiSystem->ActivateDialog(dialog, dialog->GetLocation());
}

void jpog::DeactivateDialog(AGameDialog* dialog)
{
	std::erase(g_oStates.gameDialogs, dialog);
	if (g_oStates.guiSystem)
		g_oStates.guiSystem->DeactivateDialog(dialog);
}

ADialogFieldManager* jpog::GetDialogFieldManager()
{
	return g_oStates.fieldManager;
}

Toshi::TGUIInterface* jpog::GetGUIInterface()
{
	return test::g_pGuiInterface;
}

void jpog::AddRenderObject(AGUIRenderObject* object, int)
{
	g_oStates.renderObjects.push_back(object);
}

void jpog::RemoveRenderObject(AGUIRenderObject* object)
{
	std::erase(g_oStates.renderObjects, object);
}

AGUISystem* jpog::GetGameGUISystem()
{
	return g_oStates.guiSystem;
}

Toshi::TRenderInterface* jpog::GetRenderInterface()
{
	return g_oStates.renderer;
}

void jpog::RequestScreenCapture(int width, int height)
{
	++g_oStates.captureRequests;
	g_oStates.capture.resize(static_cast<size_t>(width) * static_cast<size_t>(height));
}

jpog::ScreenCapture jpog::GetScreenCaptureState()
{
	return static_cast<ScreenCapture>(g_oStates.captureState);
}

void* jpog::GetScreenCaptureBuffer()
{
	return g_oStates.capture.data();
}

void jpog::FreeScreenCaptureBuffer()
{
	++g_oStates.captureFrees;
}

void jpog::UseCameraManagerAsTarget(bool isUsed)
{
	g_oStates.isAimingWithCamera = isUsed;
}

Toshi::AMoviePlayer* jpog::GetMoviePlayer()
{
	return g_oStates.moviePlayer;
}

void jpog::RenderMovie()
{
	++g_oStates.movieRenders;
}

void jpog::StopKeyRepeats()
{
	++g_oStates.repeatStops;
}

bool jpog::IsCommandDown(AGUICommands::eSimJPCommandEnum command)
{
	return command == g_oStates.commandDown;
}

void jpog::UseController(Toshi::TInputDevice* controller)
{
	g_oStates.controller = controller;
}

Toshi::TEmitter<AInputHandler, AInputHandler::ControllerChangeEvent>* jpog::GetControllerChangeEmitter()
{
	static Toshi::TEmitter<AInputHandler, AInputHandler::ControllerChangeEvent> s_oEmitter(nullptr);
	return &s_oEmitter;
}

AToolbarHudElement* jpog::CreateToolbar()
{
	return nullptr;
}

void jpog::DeleteToolbar(AToolbarHudElement*)
{
}

ARootState* jpog::CreateMainMenuState()
{
	return g_oStates.createMainMenu();
}

bool jpog::ProcessCheatCodeInput(const Toshi::TInputInterface::InputEvent*, AInputMap*)
{
	++g_oStates.cheatKeys;
	return g_oStates.isCheatComplete;
}

void jpog::ResetCheatCodeInput()
{
	g_oStates.cheatKeys = 0;
}

ARootState* jpog::CreateDefaultState()
{
	return g_oStates.createDefault();
}

ARootState* jpog::CreateTurretControlState(AUnitBuilding& building)
{
	return g_oStates.createTurretControl(building);
}

ARootState* jpog::CreateSecurityCameraState(AUnitBuilding& building)
{
	return g_oStates.createSecurityCamera(building);
}

ARootState* jpog::CreateScenarioState(bool isMissionMode)
{
	return g_oStates.createScenario(isMissionMode);
}

AMiniGameState* jpog::CreateMiniGameState(AUnit*, int, bool)
{
	return nullptr;
}

void jpog::LoadFrontEndController()
{
	++g_oStates.frontEndControllers;
}

void jpog::UnloadFrontEndController()
{
	--g_oStates.frontEndControllers;
}

void jpog::LoadGameController()
{
	++g_oStates.gameControllers;
}

void jpog::UnloadGameController()
{
	--g_oStates.gameControllers;
}

bool jpog::HasGameController()
{
	return g_oStates.gameControllers != 0;
}

void jpog::SetMovieVisible(bool isVisible)
{
	test::g_oStates.isMovieVisible = isVisible;
}

void jpog::DeserialiseGraphicsOptions()
{
	test::g_oStates.graphicsOptions += "read ";
}

void jpog::SerialiseGraphicsOptions()
{
	test::g_oStates.graphicsOptions += "written ";
}

void jpog::ResetGraphicsOptions()
{
	test::g_oStates.graphicsOptions += "reset ";
}

bool jpog::IsParkDrawn()
{
	return g_oStates.isParkDrawn;
}

void jpog::QuitGame()
{
	g_oStates.hasQuit = true;
}

void jpog::DrawFrame()
{
	++g_oStates.framesDrawn;
}

void jpog::ShowLoadingMessage(const Toshi::TLString& message)
{
	g_oStates.loadingMessage = message;
}

Toshi::TTask* jpog::GetFirstUpdateTask()
{
	return nullptr;
}

void jpog::SetCheatMode(bool isCheatMode)
{
	g_oStates.isCheatMode = isCheatMode;
}

void jpog::SetFarClip(float distance)
{
	g_oStates.farClip = distance;
}

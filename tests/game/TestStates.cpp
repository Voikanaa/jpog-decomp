#include "game/TestStates.h"

#include "game/StateLink.h"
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

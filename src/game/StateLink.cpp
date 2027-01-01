// What the game's states need of unfinished code (StateLink.h), for jpog.exe. ARootTask.cpp has the controllers, and
// AInputHandler.cpp the devices.

#include "game/StateLink.h"

#include "game/AApplication.h"
#include "game/AFrontEndMainMenuState.h"
#include "game/AFrontEndScenarioState.h"
#include "game/AGUISystem.h"
#include "game/AGameDialog.h"
#include "game/AMoviePlayer.h"
#include "game/ARenderer.h"
#include "game/ARootTask.h"
#include "game/AToolbarHudElement.h"

void jpog::UpdateHintMessage()
{
	AGUISystem::GetGUISystem()->UpdateHintMessage();
}

void jpog::UpdateHUDComponents()
{
	AGUISystem::GetGUISystem()->UpdateHUDComponents();
}

void jpog::UpdateContextButtonLabels()
{
	AGUISystem::GetGUISystem()->UpdateContextButtonLabels();
}

AToolbarHudElement* jpog::CreateToolbar()
{
	auto* toolbar = new AToolbarHudElement();
	toolbar->Init();
	AGUISystem::GetGUISystem()->AddHudElement(toolbar);
	return toolbar;
}

void jpog::DeleteToolbar(AToolbarHudElement* toolbar)
{
	AGUISystem::GetGUISystem()->RemoveHudElement(toolbar);
	delete toolbar;
}

void jpog::SetPointerVisible(bool isVisible)
{
	AGUISystem::GetGUISystem()->GetScreen()->SetPointerVisible(isVisible);
}

PGUIDialog* jpog::GetSkuDialog(const char* name)
{
	return AGUISystem::GetGUISystem()->GetSkuDialog(name);
}

AGameDialog* jpog::GetCachedGameDialog(const Toshi::TClass* dialogClass)
{
	return AGUISystem::GetGUISystem()->GetCachedGameDialog(dialogClass);
}

void jpog::ActivateDialog(AGameDialog* dialog)
{
	AGUISystem::GetGUISystem()->ActivateDialog(dialog, dialog->GetLocation());
}

void jpog::DeactivateDialog(AGameDialog* dialog)
{
	AGUISystem::GetGUISystem()->DeactivateDialog(dialog);
}

ADialogFieldManager* jpog::GetDialogFieldManager()
{
	return AGUISystem::GetGUISystem()->GetDialogFieldManager();
}

Toshi::TGUIInterface* jpog::GetGUIInterface()
{
	return AGUISystem::GetGUISystem()->GetGUIInterface().Get();
}

void jpog::AddDialog(Toshi::TGUIWidget* dialog)
{
	AGUISystem::GetGUISystem()->AddDialog(dialog);
}

void jpog::RemoveDialog(Toshi::TGUIWidget* dialog)
{
	AGUISystem::GetGUISystem()->RemoveDialog(dialog);
}

void jpog::AddRenderObject(AGUIRenderObject* object, int order)
{
	g_oTheApp.GetRootTask()->GetARenderer()->AddRenderObject(object, order);
}

void jpog::RemoveRenderObject(AGUIRenderObject* object)
{
	g_oTheApp.GetRootTask()->GetARenderer()->RemoveRenderObject(object);
}

AGUISystem* jpog::GetGameGUISystem()
{
	return g_oTheApp.GetRootTask()->GetGUISystem();
}

Toshi::TRenderInterface* jpog::GetRenderInterface()
{
	return g_oTheApp.GetRootTask()->GetRenderInterface().Get();
}

ARootState* jpog::CreateMainMenuState()
{
	return new AFrontEndMainMenuState();
}

ARootState* jpog::CreateScenarioState(bool isMissionMode)
{
	AFrontEndScenarioState::SetMissionMode(isMissionMode);
	return new AFrontEndScenarioState();
}

Toshi::AMoviePlayer* jpog::GetMoviePlayer()
{
	return g_oTheApp.GetRootTask()->GetMoviePlayer();
}

void jpog::RenderMovie()
{
	if (Toshi::AMoviePlayer* player = g_oTheApp.GetRootTask()->GetMoviePlayer())
		player->Render();
}

void jpog::SetMovieVisible(bool isVisible)
{
	if (Toshi::AMoviePlayer* player = g_oTheApp.GetRootTask()->GetMoviePlayer())
		player->RenderMovie(isVisible);
}

void jpog::DeserialiseGraphicsOptions()
{
	ARootTask::DeserialiseOptions();
}

void jpog::SerialiseGraphicsOptions()
{
	ARootTask::SerialiseOptions();
}

void jpog::ResetGraphicsOptions()
{
	ARootTask::ResetOptions();
}

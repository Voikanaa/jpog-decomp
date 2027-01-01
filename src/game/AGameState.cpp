#include "game/AGameState.h"

#include "game/AFrontEndState.h"
#include "game/AHeadOfficeObjectivesDialog.h"
#include "game/AModalDialogState.h"
#include "game/AParkManager.h"
#include "game/AStartMenuState.h"
#include "game/AUnitIcons.h"
#include "game/AUnitSelection.h"
#include "game/ParkState.h"
#include "game/StateLink.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TInputInterface;
using Toshi::TObject;

JPOG_DEFINE_ABSTRACT_CLASS(AGameState, ARootState)

int AGameState::sm_iGCRefCount = 0;
AGameController* AGameState::sm_poGameController = nullptr;

namespace
{

void ShowInfo(bool isShown)
{
	AParkManager::GetUnitSelection()->EnableCallouts(isShown);
	AUnitIcons::SetShowInfoMode(isShown);
}

} // namespace

AGameState::AGameState() = default;
AGameState::~AGameState() = default;

AGameController* TSTDCALL AGameState::GetGameController()
{
	return sm_poGameController; // Quirk `game-state-controller`: nothing ever sets it
}

bool AGameState::ProcessInput(const TInputInterface::InputEvent* event, AInputMap* map)
{
	if (ARootState::ProcessInput(event, map))
		return true;
	return IsInput(event->GetDoodad(), AGUICommands::COMMAND_SELECTION_HELP) && ProcessMoreInfo(event->GetEventType());
}

bool AGameState::ProcessMoreInfo(TInputInterface::EventType eventType)
{
	if (eventType == TInputInterface::EVENT_BUTTON_DOWN)
		ShowInfo(true);
	else if (eventType == TInputInterface::EVENT_BUTTON_UP)
		ShowInfo(false);
	return true;
}

bool AGameState::ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget)
{
	if (command == AGUICommands::COMMAND_START)
	{
		TransferControl(new AStartMenuState());
		return true;
	}
	// Not while something else is open.
	const AGUICommands::eSimJPCommandEnum exit = jpog::HudView{GetHUDState()}.GetCommand(AGUIGameHUD::CONTEXT_BUTTON_1);
	if (command == AGUICommands::COMMAND_OBJECTIVES && jpog::IsMissionRunning() &&
	    exit != AGUICommands::COMMAND_CLOSE && exit != AGUICommands::COMMAND_FINISH)
	{
		TransferControl(new AModalDialogState(&AHeadOfficeObjectivesDialog::m_sClass));
		return true;
	}
	return ARootState::ProcessCommand(command, widget);
}

void AGameState::OnInsertion()
{
	ARootState::OnInsertion();
	if (sm_iGCRefCount++ == 0)
		jpog::LoadGameController();
	if (jpog::IsNewPark())
	{
		GetHUDState().SetStatusMessage(Toshi::TLString());
		GetHUDState().SetHUD(AGUIGameHUD::HUD_PARK);
	}
}

void AGameState::OnRemoval()
{
	if (--sm_iGCRefCount == 0)
		jpog::UnloadGameController();
	ARootState::OnRemoval();
}

void AGameState::OnActivate()
{
	ARootState::OnActivate();
}

void AGameState::OnDeactivate()
{
	ShowInfo(false);
	ARootState::OnDeactivate();
}

bool AGameState::ParentAllowed(ARootState& parent)
{
	return !parent.IsA(AFrontEndState::m_sClass);
}

#include "game/AHeadOfficeDialogState.h"

#include "game/AFeatureInfo.h"
#include "game/AHeadOfficeMainDialog.h"
#include "game/AHeadOfficeObjectivesDialog.h"
#include "game/AHeadOfficePerformanceDialog.h"
#include "game/ALoadSaveState.h"
#include "game/AParkManager.h"
#include "game/ARootStateController.h"
#include "game/LeavePark.h"
#include "game/ParkState.h"
#include "game/StateLink.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_NO_STATICS(AHeadOfficeDialogState)
JPOG_DEFINE_CLASS_COMMON(AHeadOfficeDialogState, AModalDialogState)

TObject* TSTDCALL AHeadOfficeDialogState::CreateObject()
{
	return nullptr;
}

TObject* TSTDCALL AHeadOfficeDialogState::CreateObjectInPlace(void*)
{
	return nullptr;
}

namespace
{

constexpr const char* BACKGROUND_BOARDROOM = "Data/Matlibs/bkg_boardrm.tml";
constexpr unsigned int MODE_SAVE = 0xE; // of the ALoadSaveState

bool HasObjectives()
{
	return jpog::GetFeatureInfo().IsFeatureAllowed(
	    Toshi::TSystem::GetCStringPool()->Get("AHeadOfficeObjectivesDialog"));
}

} // namespace

AHeadOfficeDialogState::AHeadOfficeDialogState(const char* dialogClass)
    : AModalDialogState(TClass::Find(dialogClass, &AGameDialog::m_sClass)),
      m_eEventType(AHeadOfficeGameEventDialog::EVENT_NONE) // undefined in the original
{
	m_oDialogs.Push(&AHeadOfficeMainDialog::m_sClass);
	m_oDialogs.Push(&AHeadOfficePerformanceDialog::m_sClass);
	m_oDialogs.Push(&AHeadOfficeObjectivesDialog::m_sClass);
	m_oDialogs.Push(&AHeadOfficeGameEventDialog::m_sClass);
}

AHeadOfficeDialogState::AHeadOfficeDialogState(const char* dialogClass, AHeadOfficeGameEventDialog::EventType type)
    : AHeadOfficeDialogState(dialogClass)
{
	m_eEventType = type;
	SetupContextButtons(type);
	static_cast<AHeadOfficeGameEventDialog*>(m_pDialog)->SetEventType(type);
}

AHeadOfficeDialogState::~AHeadOfficeDialogState() = default;

bool AHeadOfficeDialogState::ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget)
{
	switch (command)
	{
	case AGUICommands::COMMAND_CANCEL:
	case AGUICommands::COMMAND_BACK:
	case AGUICommands::COMMAND_CLOSE:
		// After the game is over the player can only leave.
		if (m_pDialog->IsExactly(AHeadOfficeGameEventDialog::m_sClass) &&
		    m_eEventType == AHeadOfficeGameEventDialog::EVENT_MONEY_GAME_OVER)
		{
			LeavePark();
			return true;
		}
		break;
	case AGUICommands::COMMAND_OK:
	case AGUICommands::COMMAND_CONTINUE:
		RemoveSelf();
		return true;
	case AGUICommands::COMMAND_SAVE:
		jpog::GetRootStateController().TransferControl(ALoadSaveState::CreateState(MODE_SAVE));
		return true;
	case AGUICommands::COMMAND_PERFORMANCE:
		SetDialog(&AHeadOfficePerformanceDialog::m_sClass);
		return true;
	case AGUICommands::COMMAND_OBJECTIVES:
		if (HasObjectives())
			SetDialog(&AHeadOfficeObjectivesDialog::m_sClass);
		return true;
	case AGUICommands::COMMAND_LEAVE:
		LeavePark();
		return true;
	default:
		break;
	}
	return AModalDialogState::ProcessCommand(command, widget);
}

void AHeadOfficeDialogState::OnInsertion()
{
	AModalDialogState::OnInsertion();
	AParkManager::SafePause(true);
	SetDialog(&m_pDialog->GetClass());
	if (m_pDialog->IsExactly(AHeadOfficeGameEventDialog::m_sClass))
	{
		SetupContextButtons(m_eEventType);
		static_cast<AHeadOfficeGameEventDialog*>(m_pDialog)->SetupWinUIButtons();
	}
}

void AHeadOfficeDialogState::OnRemoval()
{
	AParkManager::SafePause(false);
	AModalDialogState::OnRemoval();
}

void AHeadOfficeDialogState::OnActivate()
{
	AModalDialogState::OnActivate();
	if (m_pDialog->IsExactly(AHeadOfficeGameEventDialog::m_sClass))
		static_cast<AHeadOfficeGameEventDialog*>(m_pDialog)->ActivateSoundEvent();
}

void AHeadOfficeDialogState::OnDeactivate()
{
	AModalDialogState::OnDeactivate();
}

void AHeadOfficeDialogState::SetDialog(const TClass* dialogClass)
{
	jpog::DeactivateDialog(m_pDialog);
	m_pDialog = jpog::GetCachedGameDialog(dialogClass);
	AGUIGameHUD& hud = GetHUDState();
	const auto showButtons = [&](AGUICommands::eSimJPCommandEnum first, AGUICommands::eSimJPCommandEnum second,
	                             AGUICommands::eSimJPCommandEnum third)
	{
		hud.SetContextCommands(first, second, third, AGUICommands::COMMAND_NONE);
		hud.SetBackgroundMatLib(BACKGROUND_BOARDROOM);
	};
	const auto getObjectivesButton = []
	{
		return jpog::IsMissionRunning() && HasObjectives() ? AGUICommands::COMMAND_OBJECTIVES
		                                                   : AGUICommands::COMMAND_NONE;
	};
	if (m_pDialog->IsExactly(AHeadOfficeMainDialog::m_sClass))
		showButtons(AGUICommands::COMMAND_CLOSE, getObjectivesButton(), AGUICommands::COMMAND_PERFORMANCE);
	else if (m_pDialog->IsExactly(AHeadOfficePerformanceDialog::m_sClass))
		showButtons(AGUICommands::COMMAND_BACK, getObjectivesButton(), AGUICommands::COMMAND_NONE);
	else if (m_pDialog->IsExactly(AHeadOfficeObjectivesDialog::m_sClass))
		showButtons(AGUICommands::COMMAND_BACK, AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_PERFORMANCE);
	jpog::ActivateDialog(m_pDialog);
}

void AHeadOfficeDialogState::SetupContextButtons(AHeadOfficeGameEventDialog::EventType type)
{
	AGUIGameHUD& hud = GetHUDState();
	switch (type)
	{
	case AHeadOfficeGameEventDialog::EVENT_VISITOR_DIED:
	case AHeadOfficeGameEventDialog::EVENT_MONEY_WARNING:
	case AHeadOfficeGameEventDialog::EVENT_4:
		hud.SetContextCommands(AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_OK,
		                       AGUICommands::COMMAND_NONE);
		break;
	case AHeadOfficeGameEventDialog::EVENT_FIVE_STARS:
		hud.SetContextCommands(AGUICommands::COMMAND_LEAVE, AGUICommands::COMMAND_SAVE, AGUICommands::COMMAND_CONTINUE,
		                       AGUICommands::COMMAND_NONE);
		break;
	case AHeadOfficeGameEventDialog::EVENT_MONEY_GAME_OVER:
		hud.SetContextCommands(AGUICommands::COMMAND_LEAVE, AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_NONE,
		                       AGUICommands::COMMAND_NONE);
		break;
	default:
		break;
	}
}

void AHeadOfficeDialogState::ChangeDialog(int step)
{
	const int count = m_oDialogs.GetNumElements();
	int current = -1;
	for (int i = 0; i < count && current == -1; ++i)
	{
		if (m_oDialogs[i] == &m_pDialog->GetClass())
			current = i;
	}
	SetDialog(m_oDialogs[(current + step + count) % count]);
}

void AHeadOfficeDialogState::LeavePark()
{
	AMessagePopupState* question = jpog::CreateLeaveParkQuestion();
	m_oResponseListener.Connect(&question->GetResponseEmitter(), this, OnLeaveActionResponse, 0);
	TransferControl(question);
}

bool TSTDCALL AHeadOfficeDialogState::OnLeaveActionResponse(AHeadOfficeDialogState*, AMessagePopupState*,
                                                            AMessagePopupState::ResponseEvent* event)
{
	jpog::AnswerLeaveParkQuestion(*event);
	return false;
}

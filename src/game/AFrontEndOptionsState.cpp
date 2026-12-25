#include "game/AFrontEndOptionsState.h"

#include "game/AMessagePopup.h"
#include "game/AMessagePopupState.h"
#include "game/ARootStateController.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_NO_STATICS(AFrontEndOptionsState)
JPOG_DEFINE_CLASS_COMMON(AFrontEndOptionsState, AModalDialogState)

// It needs the class of a dialog.
TObject* TSTDCALL AFrontEndOptionsState::CreateObject()
{
	return nullptr;
}

TObject* TSTDCALL AFrontEndOptionsState::CreateObjectInPlace(void*)
{
	return nullptr;
}

AFrontEndOptionsState::AFrontEndOptionsState(const TClass* dialogClass)
    : AModalDialogState(dialogClass), m_pDialogClass(dialogClass)
{
}

AFrontEndOptionsState::~AFrontEndOptionsState() = default;

void AFrontEndOptionsState::OnInsertion()
{
	AModalDialogState::OnInsertion();
	GetHUDState().SetBackgroundMatLib("Data/Matlibs/bkg_option.tml");
}

void AFrontEndOptionsState::OnRemoval()
{
	AModalDialogState::OnRemoval();
}

void AFrontEndOptionsState::OnActivate()
{
	AModalDialogState::OnActivate();
}

void AFrontEndOptionsState::OnDeactivate()
{
	AModalDialogState::OnDeactivate();
}

void jpog::OpenOptionsDialog(const TClass& dialogClass)
{
	ARootState& state = ARootStateController::GetRootStateController()->GetCurrentGameState();
	if (state.IsA(AFrontEndOptionsState::m_sClass))
		state.TransferControl(new AFrontEndOptionsState(&dialogClass));
	else if (state.IsA(AModalDialogState::m_sClass))
		state.TransferControl(new AModalDialogState(&dialogClass));
}

void jpog::ShowRestartMessage()
{
	const Toshi::TLString message = Toshi::TSystem::GetLocale()->Get("WinVideoOpt_RestartNotify");
	ARootStateController::GetRootStateController()->GetCurrentGameState().TransferControl(new AMessagePopupState(
	    Toshi::TLString(), message, true, &AMessagePopup::m_sClass, AGUICommands::COMMAND_OK,
	    AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_NONE, false, 60.0f));
}

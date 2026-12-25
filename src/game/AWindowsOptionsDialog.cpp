#include "game/AWindowsOptionsDialog.h"

#include "game/ACreditsState.h"
#include "game/AFrontEndOptionsState.h"
#include "game/AOptions.h"
#include "game/ARootStateController.h"
#include "game/AWindowsControlsOptionsDialog.h"
#include "game/AWindowsSoundOptionsDialog.h"
#include "game/AWindowsVideoOptionsDialog.h"
#include "game/StateLink.h"
#include "pguicore/PGUIButton.h"
#include "pguicore/PGUIDialog.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TGUIActionEvent;
using Toshi::TGUIWidget;
using Toshi::TObject;

JPOG_DEFINE_CLASS(AWindowsOptionsDialog, AGameDialog)

AWindowsOptionsDialog::AWindowsOptionsDialog()
    : AGameDialog("AWindowsOptionsDialog", AGUISystem::DIALOG_POPUP, jpog::DEFAULT_DIALOG_HUD)
{
}

AWindowsOptionsDialog::~AWindowsOptionsDialog() = default;

void AWindowsOptionsDialog::Listen(ButtonListener& listener, const char* button, ButtonListener::TypedCallback callback)
{
	auto* widget = static_cast<PGUIButton*>(m_pGUIDialog->FindNamedChild(button));
	listener.Connect(widget->GetActionEmitter(), this, callback, 0);
}

bool AWindowsOptionsDialog::OnActivate()
{
	const bool result = AGameDialog::OnActivate();
	Listen(m_oSoundListener, "Sound", OnSoundButtonAction);
	Listen(m_oVideoListener, "Video", OnVideoButtonAction);
	Listen(m_oControlsListener, "Controls", OnControlsButtonAction);
	Listen(m_oCreditsListener, "Credits", OnCreditsButtonAction);
	return result;
}

bool AWindowsOptionsDialog::OnDeactivate()
{
	m_oSoundListener.Disconnect();
	m_oVideoListener.Disconnect();
	m_oControlsListener.Disconnect();
	m_oCreditsListener.Disconnect();
	AOptions::GetOptions()->SaveOptions();
	jpog::SetMovieVisible(true);
	return AGameDialog::OnDeactivate();
}

void AWindowsOptionsDialog::SetGUIDialog(const char* name)
{
	m_pGUIDialog = jpog::GetSkuDialog(name);
	m_pGUIDialog->SetState(TGUIWidget::STATE_ENABLED, true);
}

bool TSTDCALL AWindowsOptionsDialog::OnSoundButtonAction(AWindowsOptionsDialog*, PGUIButton*, TGUIActionEvent*)
{
	jpog::OpenOptionsDialog(AWindowsSoundOptionsDialog::m_sClass);
	return true;
}

bool TSTDCALL AWindowsOptionsDialog::OnVideoButtonAction(AWindowsOptionsDialog*, PGUIButton*, TGUIActionEvent*)
{
	jpog::OpenOptionsDialog(AWindowsVideoOptionsDialog::m_sClass);
	return true;
}

bool TSTDCALL AWindowsOptionsDialog::OnControlsButtonAction(AWindowsOptionsDialog*, PGUIButton*, TGUIActionEvent*)
{
	jpog::OpenOptionsDialog(AWindowsControlsOptionsDialog::m_sClass);
	return true;
}

bool TSTDCALL AWindowsOptionsDialog::OnCreditsButtonAction(AWindowsOptionsDialog*, PGUIButton*, TGUIActionEvent*)
{
	ARootState& state = ARootStateController::GetRootStateController()->GetCurrentGameState();
	state.TransferControl(new ACreditsState("FrontEndCredits1"));
	return true;
}

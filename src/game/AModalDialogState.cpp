#include "game/AModalDialogState.h"

#include "game/AGameDialog.h"
#include "game/StateLink.h"
#include "pguicore/PGUIDialog.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_NO_STATICS(AModalDialogState)
JPOG_DEFINE_CLASS_COMMON(AModalDialogState, ARootState)

// It needs a dialog.
TObject* TSTDCALL AModalDialogState::CreateObject()
{
	return nullptr;
}

TObject* TSTDCALL AModalDialogState::CreateObjectInPlace(void*)
{
	return nullptr;
}

AModalDialogState::AModalDialogState(const TClass* dialogClass) : m_pDialog(jpog::GetCachedGameDialog(dialogClass))
{
}

AModalDialogState::~AModalDialogState() = default;

bool AModalDialogState::ParentAllowed(ARootState&)
{
	return true;
}

bool AModalDialogState::ProcessInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map)
{
	return m_pDialog->ProcessInput(event, map) || ARootState::ProcessInput(event, map);
}

bool AModalDialogState::ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget)
{
	return m_pDialog->ProcessCommand(command, widget) || ARootState::ProcessCommand(command, widget);
}

bool AModalDialogState::OnUpdate(float)
{
	return true;
}

void AModalDialogState::OnInsertion()
{
	ARootState::OnInsertion();
	AGUIGameHUD& hud = GetHUDState();
	hud.SetContextCommands(AGUICommands::COMMAND_CLOSE, AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_NONE,
	                       AGUICommands::COMMAND_NONE);
	hud.SetHUD(m_pDialog->GetHUDComponents());
	hud.SetBackgroundMatLib(m_pDialog->GetBackgroundPicture().GetCString().GetString(0));
	jpog::ActivateDialog(m_pDialog);
}

void AModalDialogState::OnRemoval()
{
	jpog::DeactivateDialog(m_pDialog);
	ARootState::OnRemoval();
}

void AModalDialogState::OnActivate()
{
	ARootState::OnActivate();
	PlayTransitionSound(2);
	if (!m_pDialog->GetGUIDialog()->IsFocused())
		m_pDialog->GetGUIDialog()->RequestFocus();
}

void AModalDialogState::OnDeactivate()
{
	PlayTransitionSound(2);
	ARootState::OnDeactivate();
}

AGameDialog* jpog::GetDialog(const AModalDialogState& state)
{
	return state.m_pDialog;
}

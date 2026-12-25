#include "game/AFrontEndDialogState.h"

#include "game/StateLink.h"
#include "pguicore/PGUIDialog.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TGUIWidget;
using Toshi::TObject;

JPOG_DEFINE_ABSTRACT_CLASS(AFrontEndDialogState, AFrontEndState)

namespace
{

// The parts of the HUD in the front end.
constexpr auto HUD_FRONT_END = static_cast<AGUIGameHUD::HUDComponents>(0x4008);

} // namespace

AFrontEndDialogState::AFrontEndDialogState(const char* dialog) : m_pDialog(jpog::GetSkuDialog(dialog))
{
}

AFrontEndDialogState::~AFrontEndDialogState()
{
	m_pDialog->InvalidateComponentCache(true);
}

bool AFrontEndDialogState::OnUpdate(float deltaTime)
{
	return ARootState::OnUpdate(deltaTime);
}

void AFrontEndDialogState::OnInsertion()
{
	AFrontEndState::OnInsertion();
	m_pDialog->Layout(-1, -1);
	m_pDialog->Pack();
	jpog::AddDialog(m_pDialog);
	GetHUDState().SetHUD(HUD_FRONT_END);
	GetHUDState().SetContextCommands(AGUICommands::COMMAND_BACK, AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_NONE,
	                                 AGUICommands::COMMAND_NONE);
}

void AFrontEndDialogState::OnRemoval()
{
	if (m_pDialog != nullptr)
		jpog::RemoveDialog(m_pDialog);
	AFrontEndState::OnRemoval();
}

void AFrontEndDialogState::OnActivate()
{
	ARootState::OnActivate();
	m_pDialog->SetState(TGUIWidget::STATE_VISIBLE, TGUIWidget::STATE_VISIBLE);
	m_pDialog->RequestFocus();
}

void AFrontEndDialogState::OnDeactivate()
{
	if (!m_bQuit)
		m_pDialog->SetState(TGUIWidget::STATE_VISIBLE, 0u);
	ARootState::OnDeactivate();
}

bool AFrontEndDialogState::GetQuitFlag()
{
	return m_bQuit;
}

void AFrontEndDialogState::SetQuitFlag(bool isSet)
{
	m_bQuit = isSet;
}

#include "game/AMessagePopup.h"

#include "game/AMessagePopupState.h"
#include "game/ARootStateController.h"
#include "game/ParkState.h"
#include "pguicore/PGUIDialog.h"
#include "pguicore/PGUIPushButton.h"
#include "toshi/gui/TGUITextureSection.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TGUIWidget;
using Toshi::TLString;
using Toshi::TObject;

JPOG_DEFINE_CLASS(AMessagePopup, AGameDialog)

namespace
{

void SelectInCurrentState(AGUICommands::eSimJPCommandEnum command)
{
	ARootState& state = jpog::GetRootStateController().GetCurrentGameState();
	if (state.IsA(AMessagePopupState::m_sClass))
		static_cast<AMessagePopupState&>(state).OnSelection(command);
}

} // namespace

AMessagePopup::AMessagePopup() : AMessagePopup("AMessagePopup")
{
}

AMessagePopup::AMessagePopup(const char* name) : AGameDialog(name, AGUISystem::DIALOG_POPUP, jpog::DEFAULT_DIALOG_HUD)
{
	Initialise();
}

AMessagePopup::~AMessagePopup()
{
	m_pHeading->SetParameter(0, TLString());
	m_pMessage->SetParameter(0, TLString());
}

void AMessagePopup::Initialise()
{
	m_pHeading = m_pGUIDialog->FindNamedChild("Heading");
	m_pMessage = m_pGUIDialog->FindNamedChild("Message");
	m_pButtonBox = m_pGUIDialog->FindNamedChild("ButtonBox");
	for (int i = 0; i < BUTTON_COUNT; ++i)
	{
		Toshi::TCString name;
		name.Format("Button%i", i + 1);
		m_apButtons[i] = m_pGUIDialog->FindNamedChild(name.GetString(0));
		m_aeCommands[i] = AGUICommands::COMMAND_NONE; // the original leaves them undefined
		m_apButtonIcons[i] = nullptr;
		m_aoButtonListeners[i].Connect(static_cast<PGUIButton*>(m_apButtons[i])->GetActionEmitter(), this,
		                               OnButtonEvent, 0);
	}
	m_pGUIDialog->Layout(-1, -1);
}

bool AMessagePopup::ProcessCommand(AGUICommands::eSimJPCommandEnum command, TGUIWidget*)
{
	if (command != AGUICommands::COMMAND_CANCEL && command != AGUICommands::COMMAND_BACK &&
	    command != AGUICommands::COMMAND_CLOSE)
		return false;
	if (m_eCloseCommand != AGUICommands::COMMAND_NONE)
		SelectInCurrentState(m_eCloseCommand);
	return true;
}

bool AMessagePopup::OnActivate()
{
	const bool isActivated = AGameDialog::OnActivate();
	m_pGUIDialog->SetPositionCenter();
	m_pGUIDialog->RequestFocus();
	return isActivated;
}

bool AMessagePopup::OnDeactivate()
{
	ClearSelection();
	return AGameDialog::OnDeactivate();
}

bool AMessagePopup::OnUpdate(float deltaTime)
{
	return AGameDialog::OnUpdate(deltaTime);
}

void AMessagePopup::UpdateFields()
{
}

void AMessagePopup::SetHeading(const TLString& text)
{
	m_pHeading->SetParameter(0, text);
}

void AMessagePopup::SetMessage(const TLString& text)
{
	m_pMessage->SetParameter(0, text);
}

void AMessagePopup::SetButtonCommands(AGUICommands::eSimJPCommandEnum button1, AGUICommands::eSimJPCommandEnum button2,
                                      AGUICommands::eSimJPCommandEnum button3, AGUICommands::eSimJPCommandEnum button4)
{
	const AGUICommands::eSimJPCommandEnum commands[BUTTON_COUNT] = {button1, button2, button3, button4};
	m_eCloseCommand = button1;
	TGUIWidget* firstButton = nullptr;
	for (int i = 0; i < BUTTON_COUNT; ++i)
	{
		TGUIWidget* button = m_apButtons[i];
		m_aeCommands[i] = commands[i];
		const bool isShown = commands[i] != AGUICommands::COMMAND_NONE;
		// Those that are hidden take no space.
		button->SetPlaceMode(isShown ? TGUIWidget::PLACE_MANAGED : TGUIWidget::PLACE_FIXED);
		button->SetState(TGUIWidget::STATE_VISIBLE, isShown);
		if (!isShown)
			continue;
		button->SetParameter(1, m_bShowButtonIcons ? m_apButtonIcons[i] : nullptr);
		button->SetParameter(0, AGUICommands::GetCommandString(commands[i]));
		if (!firstButton)
			firstButton = button;
		if (commands[i] == AGUICommands::COMMAND_NO || commands[i] == AGUICommands::COMMAND_CANCEL)
			m_eCloseCommand = commands[i];
	}
	m_pGUIDialog->SetDefaultFocus(firstButton);
	m_pGUIDialog->Layout(-1, -1);
	m_pGUIDialog->Pack();
}

void AMessagePopup::SetDefaultCommand(AGUICommands::eSimJPCommandEnum command)
{
	for (int i = 0; i < BUTTON_COUNT; ++i)
	{
		if (m_aeCommands[i] == command)
		{
			m_pGUIDialog->SetDefaultFocus(m_apButtons[i]);
			return;
		}
	}
}

AGUICommands::eSimJPCommandEnum AMessagePopup::GetCommand()
{
	return m_eCommand;
}

void AMessagePopup::ClearSelection()
{
	m_eCommand = AGUICommands::COMMAND_NOT_FOUND;
}

bool AMessagePopup::WasCommandSelected()
{
	return m_eCommand != AGUICommands::COMMAND_NOT_FOUND;
}

bool AMessagePopup::IsShowButtonIcons() const
{
	return m_bShowButtonIcons;
}

void AMessagePopup::SetShowButtonIcons(bool isShown)
{
	m_bShowButtonIcons = isShown;
}

bool TSTDCALL AMessagePopup::OnButtonEvent(AMessagePopup* popup, PGUIButton* button, Toshi::TGUIActionEvent*)
{
	for (int i = 0; i < BUTTON_COUNT; ++i)
	{
		if (popup->m_apButtons[i] == button)
		{
			popup->m_eCommand = popup->m_aeCommands[i];
			SelectInCurrentState(popup->m_eCommand);
			break;
		}
	}
	return true;
}

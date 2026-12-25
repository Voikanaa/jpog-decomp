#include "game/AMessagePopupState.h"

#include "game/AFrontEndDialogState.h"
#include "game/AMessagePopup.h"
#include "game/AParkManager.h"
#include "game/ParkState.h"
#include "game/StateLink.h"
#include "game/UnitLink.h"
#include "pguicore/PGUIDialog.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TLString;
using Toshi::TObject;

JPOG_DEFINE_NO_STATICS(AMessagePopupState)
JPOG_DEFINE_CLASS_COMMON(AMessagePopupState, AModalDialogState)

namespace
{

constexpr int WIDTH = 540;

// Missions that teach the game or are about shooting show their messages without darkening the park.
bool IsParkDarkened()
{
	return !jpog::IsMissionRunning() || !(jpog::IsMissionTutorial(-1) || jpog::IsMissionAction(-1));
}

} // namespace

// It needs a message.
TObject* TSTDCALL AMessagePopupState::CreateObject()
{
	return nullptr;
}

TObject* TSTDCALL AMessagePopupState::CreateObjectInPlace(void*)
{
	return nullptr;
}

AMessagePopupState::AMessagePopupState(const TLString& heading, const TLString& message, bool closes,
                                       AGUICommands::eSimJPCommandEnum button1, AGUICommands::eSimJPCommandEnum button2,
                                       AGUICommands::eSimJPCommandEnum button3, AGUICommands::eSimJPCommandEnum button4,
                                       bool isTimed, float seconds)
    : AMessagePopupState(heading, message, closes, &AMessagePopup::m_sClass, button1, button2, button3, button4,
                         isTimed, seconds)
{
}

AMessagePopupState::AMessagePopupState(const TLString& heading, const TLString& message, bool closes,
                                       const TClass* dialogClass, AGUICommands::eSimJPCommandEnum button1,
                                       AGUICommands::eSimJPCommandEnum button2, AGUICommands::eSimJPCommandEnum button3,
                                       AGUICommands::eSimJPCommandEnum button4, bool isTimed, float seconds)
    : AModalDialogState(dialogClass), m_bCloses(closes), m_aeCommands{button2, button4, button1, button3},
      m_pMask(jpog::GetSkuDialog("BackgroundMask")), m_fTime(seconds), m_bIsTimed(isTimed)
{
	auto* popup = static_cast<AMessagePopup*>(m_pDialog);
	popup->SetHeading(heading);
	popup->SetMessage(message);
	popup->SetShowButtonIcons(false);
	popup->SetButtonCommands(button1, button2, button3, button4);
	popup->SetDefaultCommand(AGUICommands::COMMAND_YES); // does nothing if there is no such button
	popup->GetGUIDialog()->SetFixedWidth(WIDTH);
}

AMessagePopupState::AMessagePopupState(const TLString& heading, const TLString& message,
                                       AGUICommands::eSimJPCommandEnum defaultCommand, bool closes,
                                       AGUICommands::eSimJPCommandEnum button1, AGUICommands::eSimJPCommandEnum button2,
                                       AGUICommands::eSimJPCommandEnum button3, AGUICommands::eSimJPCommandEnum button4,
                                       bool isTimed, float seconds)
    : AModalDialogState(&AMessagePopup::m_sClass), m_bCloses(closes), m_aeCommands{button2, button4, button1, button3},
      m_pMask(jpog::GetSkuDialog("BackgroundMask")), m_fTime(seconds), m_bIsTimed(isTimed)
{
	auto* popup = static_cast<AMessagePopup*>(m_pDialog);
	popup->SetHeading(heading);
	popup->SetMessage(message);
	popup->SetShowButtonIcons(false);
	popup->SetButtonCommands(button1, button2, button3, button4);
	if (defaultCommand != AGUICommands::COMMAND_NOT_FOUND)
		popup->SetDefaultCommand(defaultCommand);
	popup->GetGUIDialog()->SetFixedWidth(WIDTH);
}

AMessagePopupState::~AMessagePopupState() = default;

bool AMessagePopupState::ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget)
{
	if (m_pDialog->ProcessCommand(command, widget))
		return true;
	if (command == AGUICommands::COMMAND_CANCEL || command == AGUICommands::COMMAND_BACK ||
	    command == AGUICommands::COMMAND_CLOSE)
		OnSelection(m_aeCommands[0]);
	return AModalDialogState::ProcessCommand(command, widget);
}

bool AMessagePopupState::OnUpdate(float deltaTime)
{
	if (m_bIsTimed)
	{
		m_fTime = m_fTime - deltaTime;
		if (!(m_fTime > 0.0f))
		{
			RemoveSelf();
			return true;
		}
	}
	return AModalDialogState::OnUpdate(deltaTime);
}

void AMessagePopupState::OnInsertion()
{
	AModalDialogState::OnInsertion();
	AGUIGameHUD& hud = GetHUDState();
	hud = GetParent()->GetHUDState();
	if (static_cast<AMessagePopup*>(m_pDialog)->IsShowButtonIcons())
		hud.SetContextCommands(m_aeCommands[0], m_aeCommands[1], m_aeCommands[2], m_aeCommands[3]);
	else
		hud.SetContextCommands(AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_SELECT,
		                       AGUICommands::COMMAND_NONE);
	if (IsParkDarkened())
	{
		if (m_pMask->GetParentWidget())
			m_pMask->GetParentWidget()->RemoveWidget(m_pMask);
		PGUIDialog* dialog = m_pDialog->GetGUIDialog();
		Toshi::TGUIScreen* screen = jpog::GetGUIScreen();
		dialog->OrderToFront();
		screen->AddWidgetBefore(m_pMask, dialog);
		m_pMask->SetPosition(0, 0);
		m_pMask->SetFixedSize(screen->GetWidth(), screen->GetHeight());
		m_pMask->Pack();
	}
	if (!GetParent()->IsA(AFrontEndDialogState::m_sClass))
		AParkManager::SafePause(true);
}

void AMessagePopupState::OnRemoval()
{
	if (!GetParent()->IsA(AFrontEndDialogState::m_sClass))
		AParkManager::SafePause(false);
	if (IsParkDarkened() && m_pMask->GetParentWidget())
		m_pMask->GetParentWidget()->RemoveWidget(m_pMask);
	AModalDialogState::OnRemoval();
}

void AMessagePopupState::OnActivate()
{
	AModalDialogState::OnActivate();
	jpog::GetGUIScreen()->GrabFocus(m_pDialog->GetGUIDialog());
}

void AMessagePopupState::OnDeactivate()
{
	AModalDialogState::OnDeactivate();
}

void AMessagePopupState::OnSelection(AGUICommands::eSimJPCommandEnum command)
{
	const bool closes = m_bCloses;
	ResponseEvent event{command};
	m_oResponseEmitter.Throw(&event);
	if (closes)
		RemoveSelf();
}

void AMessagePopupState::SetHeading(const TLString& text)
{
	static_cast<AMessagePopup*>(m_pDialog)->SetHeading(text);
}

void AMessagePopupState::SetMessage(const TLString& text)
{
	static_cast<AMessagePopup*>(m_pDialog)->SetMessage(text);
}

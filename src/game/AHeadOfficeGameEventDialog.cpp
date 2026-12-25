#include "game/AHeadOfficeGameEventDialog.h"

#include "game/AConstants.h"
#include "game/ADissolveState.h"
#include "game/AFeatureInfo.h"
#include "game/AHeadOfficeDialogState.h"
#include "game/ALoadSaveState.h"
#include "game/ALocale.h"
#include "game/AMusicManager.h"
#include "game/AParkManager.h"
#include "game/AParkTime.h"
#include "game/APlayerInfo.h"
#include "game/ARootStateController.h"
#include "game/ASoundManager.h"
#include "game/AdvisorFace.h"
#include "game/GameKernel.h"
#include "game/LeavePark.h"
#include "game/ParkState.h"
#include "game/ScreenShade.h"
#include "game/StateLink.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>

using Toshi::TClass;
using Toshi::TGUIWidget;
using Toshi::TObject;
using Toshi::TSystem;

JPOG_DEFINE_CLASS(AHeadOfficeGameEventDialog, AFullScreenDialog)

namespace
{

constexpr auto HUD_GAME_EVENT = static_cast<AGUIGameHUD::HUDComponents>(0x4008);
constexpr const char* BACKGROUND_BOARDROOM = "Data/Matlibs/bkg_boardrm.tml";
constexpr const char* FACE_LUDLOW = "facebuttonLudlow";
constexpr const char* FACE_HAMMOND = "facebuttonHammond";
constexpr const char* const BUTTONS[] = {"OkButton", "LeaveButton", "ContinueButton", "SaveButton"};

constexpr int TEXT_FIVE_STARS_HEADING = 0x108C;
constexpr int TEXT_GAME_OVER_HEADING = 0x108E;
constexpr int TEXT_VISITOR_DIED = 0x108F;
constexpr int TEXT_MONEY_WARNING = 0x1090; // with a month and a year
constexpr int TEXT_FIVE_STARS = 0x1091;
constexpr int TEXT_GAME_OVER = 0x1092;
constexpr int TEXT_HEADING = 0x1093;
constexpr int TEXT_4 = 0x1094;

constexpr int MONTHS_OF_QUARTER = 3;
constexpr int MONTHS_OF_YEAR = 12;
constexpr unsigned int MODE_SAVE = 0xE; // of the ALoadSaveState

constexpr auto MUSIC_GAME_OVER = static_cast<AMusic::MUSICID>(12);
constexpr auto MUSIC_FIVE_STARS = static_cast<AMusic::MUSICID>(24);
constexpr float MUSIC_FADE = 0.25f;

void SetObjectivesAvailable(bool isAvailable)
{
	jpog::GetFeatureInfo().SetFeatureAvailable(TSystem::GetCStringPool()->Get("AHeadOfficeObjectivesDialog"),
	                                           isAvailable);
}

void SetUsable(const PGUIDialog& dialog, const char* button, bool isUsable)
{
	dialog.FindNamedChild(button)->SetState(TGUIWidget::STATE_VISIBLE, isUsable);
	dialog.FindNamedChild(button)->SetState(TGUIWidget::STATE_ENABLED, isUsable);
}

} // namespace

AHeadOfficeGameEventDialog::AHeadOfficeGameEventDialog() : AFullScreenDialog("AHeadOfficeGameEventDialog")
{
	SetBackgroundPicture(BACKGROUND_BOARDROOM);
	SetHUDComponents(HUD_GAME_EVENT);
}

AHeadOfficeGameEventDialog::~AHeadOfficeGameEventDialog() = default;

bool AHeadOfficeGameEventDialog::OnActivate()
{
	const bool result = AFullScreenDialog::OnActivate();
	AParkManager::GetParkManager()->Pause(true);
	m_fFadeTime = 1.0f;
	SetObjectivesAvailable(false);
	m_oFeatureLock.Lock();
	return result;
}

bool AHeadOfficeGameEventDialog::OnDeactivate()
{
	if (m_iVoiceChannel != -1)
	{
		ASoundManager::GetInstance()->StopSound(m_iVoiceChannel);
		m_iVoiceChannel = -1;
	}
	m_oOKListener.Disconnect();
	m_oLeaveListener.Disconnect();
	m_oContinueListener.Disconnect();
	m_oSaveListener.Disconnect();
	SetObjectivesAvailable(true);
	AParkManager::GetParkManager()->Pause(false);
	m_oFeatureLock.Unlock();
	return AFullScreenDialog::OnDeactivate();
}

void AHeadOfficeGameEventDialog::SetEventType(const EventType& type)
{
	m_eEventType = type;
	switch (type)
	{
	case EVENT_VISITOR_DIED:
		SetFace(FACE_LUDLOW);
		SetDialogText(TEXT_VISITOR_DIED);
		SetHeadingText(TEXT_HEADING);
		SetBackgroundPicture(BACKGROUND_BOARDROOM);
		AParkManager::GetParkManager()->SetRecievedVisitorWarning();
		break;
	case EVENT_MONEY_WARNING:
	{
		SetFace(FACE_LUDLOW);
		SetHeadingText(TEXT_HEADING);
		SetBackgroundPicture(BACKGROUND_BOARDROOM);
		AParkManager::GetPlayerInfo()->CheatGiveMoney(AConstants::GetIntConstant(AConstantTypes::ParkMoneyWarningGift));
		// Until the end of the next quarter.
		const AParkTime& time = *AParkManager::GetParkTime();
		const int month = static_cast<int>(time.GetCalanderMonth()) + MONTHS_OF_QUARTER;
		const int year = static_cast<int>(time.GetCalanderYear()) + month / MONTHS_OF_YEAR;
		SetDialogText(ALocale::FormatTags(TSystem::GetLocale()->Get(TEXT_MONEY_WARNING),
		                                  PPropertyValue(ALocale::GetMonthNameLong(month % MONTHS_OF_YEAR)),
		                                  PPropertyValue(year)));
		break;
	}
	case EVENT_FIVE_STARS:
		SetFace(FACE_HAMMOND);
		SetDialogText(TEXT_FIVE_STARS);
		SetHeadingText(TEXT_FIVE_STARS_HEADING);
		SetBackgroundPicture("Data/Matlibs/bkg_5star.tml");
		break;
	case EVENT_MONEY_GAME_OVER:
		SetFace(FACE_LUDLOW);
		SetDialogText(TEXT_GAME_OVER);
		SetHeadingText(TEXT_GAME_OVER_HEADING);
		SetBackgroundPicture("Data/Matlibs/bkg_Loser.tml");
		break;
	case EVENT_4:
		SetFace(FACE_HAMMOND);
		SetDialogText(TEXT_4);
		SetHeadingText(TEXT_HEADING);
		SetBackgroundPicture(BACKGROUND_BOARDROOM);
		break;
	default:
		break;
	}
}

void AHeadOfficeGameEventDialog::ActivateSoundEvent()
{
	constexpr int VOICES[] = {0x1E8, 0x1E6, 0x1EB, 0x1E7, 0x1EA}; // of the events
	if (m_eEventType < EVENT_VISITOR_DIED || m_eEventType >= EVENT_NONE)
		return;
	m_iVoiceChannel = ASoundManager::GetInstance()->PlaySound(VOICES[m_eEventType]);
	if (m_eEventType == EVENT_MONEY_GAME_OVER)
		AMusicManager::GetInstance()->PlayTrack(MUSIC_GAME_OVER, 0, MUSIC_FADE, true);
	else if (m_eEventType == EVENT_FIVE_STARS)
		AMusicManager::GetInstance()->PlayTrack(MUSIC_FIVE_STARS, 0, MUSIC_FADE, true);
}

void AHeadOfficeGameEventDialog::SetupWinUIButtons()
{
	const PGUIDialog& dialog = *m_pGUIDialog;
	for (const char* button : BUTTONS)
		SetUsable(dialog, button, false);
	switch (m_eEventType)
	{
	case EVENT_VISITOR_DIED:
	case EVENT_MONEY_WARNING:
	case EVENT_4:
		SetUsable(dialog, "OkButton", true);
		break;
	case EVENT_FIVE_STARS:
		SetUsable(dialog, "LeaveButton", true);
		SetUsable(dialog, "ContinueButton", true);
		SetUsable(dialog, "SaveButton", true);
		break;
	case EVENT_MONEY_GAME_OVER:
		SetUsable(dialog, "LeaveButton", true);
		break;
	default:
		break;
	}
	jpog::ListenToPushButton(m_oOKListener, dialog, "OkButton", this, OnOKAction);
	jpog::ListenToPushButton(m_oLeaveListener, dialog, "LeaveButton", this, OnLeaveAction);
	jpog::ListenToPushButton(m_oContinueListener, dialog, "ContinueButton", this, OnContinueAction);
	jpog::ListenToPushButton(m_oSaveListener, dialog, "SaveButton", this, OnSaveAction);
	m_pGUIDialog->Pack();
	m_pGUIDialog->Layout(-1, -1);
}

void AHeadOfficeGameEventDialog::SetShouldFadeIn(bool shouldFadeIn)
{
	m_bIsFadingIn = shouldFadeIn;
	m_fFadeTime = 1.0f;
}

void TSTDCALL AHeadOfficeGameEventDialog::FadeInEvent(EventType type)
{
	if (jpog::IsMissionRunning() && jpog::IsMissionAction(-1))
		return;
	auto* state = new AHeadOfficeDialogState("AHeadOfficeGameEventDialog", type);
	static_cast<AHeadOfficeGameEventDialog*>(jpog::GetCachedGameDialog(&m_sClass))->SetShouldFadeIn(true);
	jpog::GetRootStateController().GetCurrentGameState().TransferControl(new ADissolveState(state, 1.0f, 0.75f, 0.0f));
}

void AHeadOfficeGameEventDialog::SetFace(const Toshi::TCString& picture)
{
	jpog::SetAdvisorFace(*m_pGUIDialog, picture.GetString(0));
}

void AHeadOfficeGameEventDialog::SetHeadingText(const int& textID)
{
	m_pGUIDialog->FindNamedChild("Heading")->SetParameter(0, TSystem::GetLocale()->Get(textID));
}

void AHeadOfficeGameEventDialog::SetDialogText(const int& textID)
{
	m_pGUIDialog->FindNamedChild("ReportSummary")->SetParameter(0, TSystem::GetLocale()->Get(textID));
}

void AHeadOfficeGameEventDialog::SetDialogText(const Toshi::TLString& text)
{
	m_pGUIDialog->FindNamedChild("ReportSummary")->SetParameter(0, text);
}

bool TSTDCALL AHeadOfficeGameEventDialog::OnOKAction(AHeadOfficeGameEventDialog*, PGUIPushButton*,
                                                     Toshi::TGUIActionEvent*)
{
	jpog::GetRootStateController().GetCurrentGameState().RemoveSelf();
	return true;
}

bool TSTDCALL AHeadOfficeGameEventDialog::OnLeaveAction(AHeadOfficeGameEventDialog* dialog, PGUIPushButton*,
                                                        Toshi::TGUIActionEvent*)
{
	AMessagePopupState* question = jpog::CreateLeaveParkQuestion();
	dialog->m_oResponseListener.Connect(&question->GetResponseEmitter(), dialog, OnLeaveActionResponse, 0);
	jpog::GetRootStateController().GetCurrentGameState().TransferControl(question);
	return true;
}

bool TSTDCALL AHeadOfficeGameEventDialog::OnContinueAction(AHeadOfficeGameEventDialog*, PGUIPushButton*,
                                                           Toshi::TGUIActionEvent*)
{
	jpog::GetRootStateController().GetCurrentGameState().RemoveSelf();
	return true;
}

bool TSTDCALL AHeadOfficeGameEventDialog::OnSaveAction(AHeadOfficeGameEventDialog*, PGUIPushButton*,
                                                       Toshi::TGUIActionEvent*)
{
	jpog::GetRootStateController().TransferControl(ALoadSaveState::CreateState(MODE_SAVE));
	return true;
}

bool TSTDCALL AHeadOfficeGameEventDialog::OnLeaveActionResponse(AHeadOfficeGameEventDialog*, AMessagePopupState*,
                                                                AMessagePopupState::ResponseEvent* event)
{
	jpog::AnswerLeaveParkQuestion(*event);
	return false;
}

bool TSTDCALL AHeadOfficeGameEventDialog::OnGUIPaintHandler(AHeadOfficeGameEventDialog* dialog,
                                                            Toshi::TGUIScreen* screen,
                                                            Toshi::TGUIScreenPaintEvent* event)
{
	if (event->m_ePhase == Toshi::TGUIScreenPaintEvent::PHASE_BEGIN || !dialog->m_bIsFadingIn)
		return true;
	if (dialog->m_fFadeTime < 0.0f)
		dialog->m_bIsFadingIn = false;
	else
	{
		dialog->m_fFadeTime -= jpog::GetGameKernel()->GetScheduler()->GetCurrentTimeDelta();
		jpog::ShadeScreen(*screen, std::max(dialog->m_fFadeTime, 0.0f)); // the original's last picture is dark again
	}
	return true;
}

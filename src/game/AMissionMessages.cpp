#include "game/AGUIGameHUD.h"
#include "game/AGUIMenu.h"
#include "game/AGUISystem.h"
#include "game/ALocale.h"
#include "game/AMission.h"
#include "game/AMissionController.h"
#include "game/AModalDialogState.h"
#include "game/AOptions.h"
#include "game/AParkEventSystem.h"
#include "game/AParkManager.h"
#include "game/APhotoAnalyserDialog.h"
#include "game/ARootStateController.h"
#include "game/ASoundManager.h"
#include "game/AToolbarHudElement.h"
#include "game/ATutorialPopup.h"
#include "game/AUnitInfoState.h"
#include "game/ParkState.h"
#include "pguicore/PGUIMenuBar.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/strings/TWString.h"

using Toshi::TCString;
using Toshi::TLString;
using Toshi::TPCString;
using Toshi::TSystem;
using Toshi::TWString;

// The functions of missions that show something: messages, objectives, hints and flashing menus.

namespace
{

constexpr int VALUE_COUNT = 3; // of the most that a text can have
constexpr int MISSION_COUNT = 10;
constexpr float POPUP_TIME = 60.0f;
constexpr auto BUTTON_NONE = static_cast<AGUICommands::eSimJPCommandEnum>(0);
constexpr auto BUTTON_OK = static_cast<AGUICommands::eSimJPCommandEnum>(3);
constexpr auto BUTTON_RESTART = static_cast<AGUICommands::eSimJPCommandEnum>(0x14);
constexpr auto BUTTON_QUIT = static_cast<AGUICommands::eSimJPCommandEnum>(0x15);
constexpr unsigned int HUD_NOT_WITH_POPUPS = 0xC00;
constexpr auto HUD_MISSION_END = static_cast<AGUIGameHUD::HUDComponents>(8);

// Of the action missions.
constexpr int s_aiIntroVoices[MISSION_COUNT] = {0x178, 0x2BD, 0x118, 0x11E, 0x175, 0x17B, 0x256, 0x2C0, 0x11B, 0x172};
constexpr int s_aiVictoryVoices[MISSION_COUNT] = {0x17A, 0x2BF, 0x11A, 0x120, 0x177, 0x17D, 0x258, 0x2C2, 0x11D, 0x174};
constexpr int s_aiFailureVoices[MISSION_COUNT] = {0x179, 0x2BE, 0x119, 0x11F, 0x176, 0x17C, 0x257, 0x2C1, 0x11C, 0x173};

ARootState& GetCurrentState()
{
	return jpog::GetRootStateController().GetCurrentGameState();
}

TLString GetText(const AParam& name)
{
	return TSystem::GetLocale()->Get(name.GetString().GetString(0));
}

void PlayMissionVoice(const int (&voices)[MISSION_COUNT])
{
	const int mission = AMissionController::GetInstance()->GetMissionIndex() - MISSION_COUNT;
	if (mission >= 0 && mission < MISSION_COUNT)
		ASoundManager::GetInstance()->PlaySound(voices[mission]);
}

} // namespace

AGUIGameHUD& jpog::MissionHelpers::GetCurrentHUD()
{
	return GetCurrentState().GetHUDState();
}

bool jpog::MissionHelpers::CanOpenDialog(AMission& mission, bool& wasClosed)
{
	wasClosed = false;
	ARootState& state = GetCurrentState();
	if (state.IsA(AModalDialogState::m_sClass) || state.IsA(AUnitInfoState::m_sClass))
		return false;
	if (mission.m_uiFlags & AMission::FLAG_DIALOG_OPEN)
		return false;
	if (mission.m_uiFlags & AMission::FLAG_DIALOG_CLOSED)
	{
		mission.m_uiFlags &= ~static_cast<unsigned int>(AMission::FLAG_DIALOG_CLOSED);
		wasClosed = true;
		return false;
	}
	return true;
}

void jpog::MissionHelpers::OpenPopup(AMission& mission, AMessagePopupState* popup)
{
	mission.m_oHelpListener.Connect(&popup->GetResponseEmitter(), &mission, AMission::OnHelpInfo, 0);
	GetCurrentState().TransferControl(popup);
	mission.m_uiFlags |= AMission::FLAG_DIALOG_OPEN;
}

namespace
{

void HideHUDBehindPopup(ARootState& popup)
{
	AGUIGameHUD& hud = popup.GetHUDState();
	hud.SetHUD(static_cast<AGUIGameHUD::HUDComponents>(hud.GetHUD() & ~HUD_NOT_WITH_POPUPS));
}

} // namespace

bool AMission::DisplayDialog(const TLString& heading, TLString text)
{
	bool wasClosed;
	if (!jpog::MissionHelpers::CanOpenDialog(*this, wasClosed))
		return wasClosed;
	auto* popup = new AMessagePopupState(heading, text, false, BUTTON_OK, BUTTON_NONE, BUTTON_NONE, BUTTON_NONE, false,
	                                     POPUP_TIME);
	jpog::MissionHelpers::OpenPopup(*this, popup);
	HideHUDBehindPopup(*popup);
	return false;
}

bool AMission::DisplayFaceDialog(const TLString& heading, TLString text, const TCString& face, eMissionDialog dialog)
{
	if (AMissionController::GetInstance()->IsPaused())
		return false;
	bool wasClosed;
	if (!jpog::MissionHelpers::CanOpenDialog(*this, wasClosed))
		return wasClosed;
	AGUICommands::eSimJPCommandEnum button1 = BUTTON_OK;
	AGUICommands::eSimJPCommandEnum button2 = BUTTON_NONE;
	if (dialog == MISSION_DIALOG_INTRO)
	{
		PlayIntroVO();
	}
	else if (dialog == MISSION_DIALOG_VICTORY)
	{
		ASoundManager::GetInstance()->StopAllSounds();
		PlayVictoryVO();
	}
	else if (dialog == MISSION_DIALOG_FAILURE)
	{
		ASoundManager::GetInstance()->StopAllSounds();
		PlayFailureVO();
		button1 = BUTTON_RESTART;
		button2 = BUTTON_QUIT;
	}
	auto* popup = new AMessagePopupState(heading, text, false, &ATutorialPopup::m_sClass, button1, button2, BUTTON_NONE,
	                                     BUTTON_NONE, false, POPUP_TIME);
	auto& tutorial = *static_cast<ATutorialPopup*>(jpog::GetDialog(*popup));
	tutorial.SetHelperIcons(TPCString(), TPCString(), TPCString());
	if (dialog == MISSION_DIALOG_VICTORY)
		tutorial.SetVictoryPanelEnabled(true, true);
	else if (dialog == MISSION_DIALOG_FAILURE)
		tutorial.SetVictoryPanelEnabled(true, false);
	if (!face.IsEmpty())
		tutorial.SetFace(face);
	jpog::MissionHelpers::OpenPopup(*this, popup);
	HideHUDBehindPopup(*popup);
	return false;
}

void AMission::PlayIntroVO()
{
	PlayMissionVoice(s_aiIntroVoices);
}

void AMission::PlayVictoryVO()
{
	PlayMissionVoice(s_aiVictoryVoices);
}

void AMission::PlayFailureVO()
{
	PlayMissionVoice(s_aiFailureVoices);
}

// The heading and the text, then the face if there is one.
AParam AMission::SetMessageLocale(const AParams& arguments, AParams&)
{
	TCString face;
	if (arguments.NumParams() > 2)
		face = arguments.GetParam(2).GetString();
	return DisplayFaceDialog(GetText(arguments.GetParam(0)), GetText(arguments.GetParam(1)), face,
	                         MISSION_DIALOG_MESSAGE);
}

// The heading, the text and up to three variables for it.
AParam AMission::SetMessageLocaleFormat(const AParams& arguments, AParams& variables)
{
	if (AMissionController::GetInstance()->IsPaused())
		return false;
	bool wasClosed;
	if (!jpog::MissionHelpers::CanOpenDialog(*this, wasClosed))
		return wasClosed;
	TLString text;
	FormatMessageA(1, arguments, variables, text);
	jpog::MissionHelpers::OpenPopup(*this,
	                                new AMessagePopupState(GetText(arguments.GetParam(0)), text, false, BUTTON_OK,
	                                                       BUTTON_NONE, BUTTON_NONE, BUTTON_NONE, false, POPUP_TIME));
	return false;
}

// Whether to show it, and the text.
AParam AMission::SetMessageModelessLocale(const AParams& arguments, AParams&)
{
	if (arguments.GetParam(0).GetBool())
		jpog::MissionHelpers::GetCurrentHUD().SetHintMessage(ALocale::FormatTags(GetText(arguments.GetParam(1))), 0.0f);
	else
		jpog::MissionHelpers::GetCurrentHUD().SetHintMessage(TLString(), 0.0f);
	return true;
}

AParam AMission::SetMessageModelessLocaleFormat(const AParams& arguments, AParams& variables)
{
	TLString text;
	FormatMessageA(0, arguments, variables, text);
	jpog::MissionHelpers::GetCurrentHUD().SetHintMessage(text, 0.0f);
	return true;
}

// The text is argument `first`; the variables for it follow.
void AMission::FormatMessageA(int first, const AParams& arguments, const AParams& variables, TLString& text) const
{
	Toshi::TLocale& locale = *TSystem::GetLocale();
	const char* name = arguments.GetParam(first).GetString().GetString(0);
	TWString values[VALUE_COUNT];
	int count = 0;
	while (count < VALUE_COUNT && first + 1 + count < arguments.NumParams())
	{
		ParamToString(variables.GetParam(arguments.GetParam(first + 1 + count).GetInt32()), values[count]);
		++count;
	}
	if (count == 3)
		text = locale.Format(name, values[0].GetString(0), values[1].GetString(0), values[2].GetString(0));
	else if (count == 2)
		text = locale.Format(name, values[0].GetString(0), values[1].GetString(0));
	else if (count == 1)
		text = locale.Format(name, values[0].GetString(0));
	else
		text = locale.Get(name);
	text = ALocale::FormatTags(text);
}

// The event and up to three values.
AParam AMission::SendMail(const AParams& arguments, AParams&)
{
	AParkEventSystem& events = *AParkManager::GetParkEventSystem();
	const int event = events.EventNameToId(TSystem::GetCStringPool()->Get(arguments.GetParam(0).GetString()));
	PPropertyValue values[VALUE_COUNT];
	const int count = arguments.NumParams() - 1;
	for (int i = 0; i < count && i < VALUE_COUNT; ++i)
		ParamToPropertyValue(arguments.GetParam(i + 1), values[i]);
	if (count < 1)
		events.AddEvent(event, false, 0, 0.0f);
	else if (count == 1)
		events.AddEvent(event, values[0], false, 0, 0.0f);
	else if (count == 2)
		events.AddEvent(event, values[0], values[1], false, 0, 0.0f);
	else
		events.AddEvent(event, values[0], values[1], values[2], false, 0, 0.0f);
	return true;
}

// The face, if there is an argument.
AParam AMission::ShowMissionIntro(const AParams& arguments, AParams&)
{
	AMissionController& controller = *AMissionController::GetInstance();
	TCString face;
	if (arguments.NumParams() > 0)
		face = arguments.GetParam(0).GetString();
	return DisplayFaceDialog(controller.GetCurMissionName(), controller.GetCurMissionIntroMsg(), face,
	                         MISSION_DIALOG_INTRO);
}

// The face and another text; both can be left out.
AParam AMission::ShowMissionVictory(const AParams& arguments, AParams&)
{
	m_oMissionTimer.SetVisible(false);
	jpog::GetRootStateController().GetCurrentHUDState().SetHUD(HUD_MISSION_END);
	TCString face;
	if (arguments.NumParams() > 0)
		face = arguments.GetParam(0).GetString();
	const TLString text = arguments.NumParams() > 1 ? GetText(arguments.GetParam(1))
	                                                : AMissionController::GetInstance()->GetCurMissionVictoryMsg();
	return DisplayFaceDialog(TLString(), text, face, MISSION_DIALOG_VICTORY);
}

AParam AMission::ShowMissionFailure(const AParams& arguments, AParams&)
{
	m_oMissionTimer.SetVisible(false);
	jpog::GetRootStateController().GetCurrentHUDState().SetHUD(HUD_MISSION_END);
	TCString face;
	if (arguments.NumParams() > 0)
		face = arguments.GetParam(0).GetString();
	const TLString text = arguments.NumParams() > 1 ? GetText(arguments.GetParam(1))
	                                                : AMissionController::GetInstance()->GetCurMissionFailureMsg();
	return DisplayFaceDialog(TLString(), text, face, MISSION_DIALOG_FAILURE);
}

AParam AMission::ShowPhotoAnalyserDialog(const AParams&, AParams&)
{
	bool wasClosed;
	if (!jpog::MissionHelpers::CanOpenDialog(*this, wasClosed))
		return wasClosed;
	auto* state = new AModalDialogState(&APhotoAnalyserDialog::m_sClass);
	GetCurrentState().TransferControl(state);
	// Quirk `mission-dialog-twice`: the original doesn't disconnect it, which damages the list of the dialog's
	// listeners.
	m_oDialogListener.Disconnect();
	m_oDialogListener.Connect(&jpog::GetDialog(*state)->GetActivationEmitter(), this, OnCloseGameDialog, 0);
	state->GetHUDState().SetContextCommands(BUTTON_NONE, BUTTON_NONE, BUTTON_NONE, BUTTON_NONE);
	m_uiFlags |= FLAG_DIALOG_OPEN;
	return false;
}

AParam AMission::ShowTutorialMessage(const AParams& arguments, AParams& variables)
{
	const ARootState& state = GetCurrentState();
	if (state.IsA(AModalDialogState::m_sClass) || state.IsA(AUnitInfoState::m_sClass))
		return false;
	return ShowTutorialMessageNow(arguments, variables);
}

// The objective and the number of its description, from 1, then a face and a picture.
AParam AMission::ShowTutorialMessageNow(const AParams& arguments, AParams&)
{
	const int objective = arguments.GetParam(0).GetInt32();
	const int description = arguments.GetParam(1).GetInt32();
	if (AMissionController::GetInstance()->IsPaused() || (m_uiFlags & FLAG_DIALOG_OPEN))
		return false;
	if (m_uiFlags & FLAG_DIALOG_CLOSED)
	{
		m_uiFlags &= ~static_cast<unsigned int>(FLAG_DIALOG_CLOSED);
		return true;
	}
	AMissionController& controller = *AMissionController::GetInstance();
	auto* popup = new AMessagePopupState(
	    controller.GetObjectiveName(objective - 1), controller.GetObjectiveDescription(objective - 1, description - 1),
	    false, &ATutorialPopup::m_sClass, BUTTON_OK, BUTTON_NONE, BUTTON_NONE, BUTTON_NONE, false, POPUP_TIME);
	auto& tutorial = *static_cast<ATutorialPopup*>(jpog::GetDialog(*popup));
	if (arguments.NumParams() > 2 && !arguments.GetParam(2).GetString().IsEmpty())
		tutorial.SetFace(arguments.GetParam(2).GetString());
	TPCString icon;
	if (arguments.NumParams() > 3)
		icon = TSystem::GetCStringPool()->Get(arguments.GetParam(3).GetString());
	tutorial.SetHelperIcons(icon, TPCString(), TPCString());
	jpog::MissionHelpers::OpenPopup(*this, popup);
	HideHUDBehindPopup(*popup);
	return false;
}

// The objective and, if it isn't the first, the number of its description.
AParam AMission::ShowObjectiveMessage(const AParams& arguments, AParams&)
{
	AMissionController& controller = *AMissionController::GetInstance();
	const int objective = arguments.GetParam(0).GetInt32();
	const int description = arguments.NumParams() > 1 ? arguments.GetParam(1).GetInt32() : 1;
	return DisplayDialog(controller.GetObjectiveName(objective - 1),
	                     controller.GetObjectiveDescription(objective - 1, description - 1));
}

// The objective and whether to show it.
AParam AMission::ShowObjectiveTip(const AParams& arguments, AParams&)
{
	AGUISystem& gui = *AGUISystem::GetGUISystem();
	if (arguments.GetParam(1).GetBool())
		gui.LockHintMessage(AMissionController::GetInstance()->GetObjectiveTip(arguments.GetParam(0).GetInt32() - 1));
	else
		gui.UnlockHintMessage();
	return true;
}

// The text, whether to show it, and up to three variables for it. Not while the player shoots or takes photos.
AParam AMission::ShowLocaleMessageHint(const AParams& arguments, AParams& variables)
{
	ARootState& state = GetCurrentState();
	bool isBusy = false;
	if (state.IsA(AMiniGameState::m_sClass))
	{
		auto& game = static_cast<AMiniGameState&>(state);
		isBusy = game.IsTakingPhoto() || game.IsShooting() || (m_uiFlags & FLAG_DIALOG_OPEN);
	}
	if (isBusy || !arguments.GetParam(1).GetBool())
	{
		jpog::MissionHelpers::GetCurrentHUD().SetHintMessage(TLString(), 0.0f);
		return true;
	}
	PPropertyValue values[VALUE_COUNT];
	int count = 0;
	for (; count < VALUE_COUNT && count + 2 < arguments.NumParams(); ++count)
		ParamToPropertyValue(variables.GetParam(arguments.GetParam(count + 2).GetInt32()), values[count]);
	jpog::MissionHelpers::GetCurrentHUD().SetHintMessage(
	    ALocale::FormatTags(GetText(arguments.GetParam(0)), count, values), 0.0f);
	return true;
}

AParam AMission::ShowMiniGameLocaleMessageHint(const AParams& arguments, AParams& variables)
{
	if (GetCurrentState().IsA(AMiniGameState::m_sClass))
		ShowLocaleMessageHint(arguments, variables);
	return true;
}

// The heading and two texts, which follow each other.
AParam AMission::ShowMessageConcat(const AParams& arguments, AParams&)
{
	TWString text;
	text.Format(TWString("%s %s").GetString(0), GetText(arguments.GetParam(1)).GetLocalisedString().GetString(0),
	            GetText(arguments.GetParam(2)).GetLocalisedString().GetString(0));
	return DisplayDialog(GetText(arguments.GetParam(0)), TSystem::GetLocale()->GetTemporary(text));
}

AParam AMission::ShowGameDialog(const AParams& arguments, AParams&)
{
	if (const Toshi::TClass* dialog = Toshi::TClass::Find(arguments.GetParam(0).GetString().GetString(0), nullptr))
		GetCurrentState().TransferControl(new AModalDialogState(dialog));
	return true;
}

AParam AMission::SaveOptions(const AParams&, AParams&)
{
	AOptions& options = *AOptions::GetOptions();
	AMissionController::GetInstance()->SerialiseOptions(options);
	options.SaveOptions();
	return true;
}

// Objectives count from 1 in the scripts.
AParam AMission::SetObjectiveStatus(const AParams& arguments, AParams&)
{
	AMissionController::GetInstance()->SetObjectiveStatus(arguments.GetParam(0).GetInt32() - 1,
	                                                      arguments.GetParam(1).GetBool());
	return true;
}

AParam AMission::GetObjectiveStatus(const AParams& arguments, AParams&)
{
	return AMissionController::GetInstance()->IsObjectiveComplete(arguments.GetParam(0).GetInt32() - 1);
}

AParam AMission::NumCompleteObjectives(const AParams&, AParams&)
{
	const AMissionController& controller = *AMissionController::GetInstance();
	int count = 0;
	for (int i = 0; i < controller.GetObjectiveCount(); ++i)
	{
		if (controller.IsObjectiveComplete(i))
			++count;
	}
	return count;
}

// Up to three values for the text at the start.
AParam AMission::SetMissionParameters(const AParams& arguments, AParams&)
{
	PPropertyValue values[VALUE_COUNT];
	const int count = arguments.NumParams();
	for (int i = 0; i < count && i < VALUE_COUNT; ++i)
		ParamToPropertyValue(arguments.GetParam(i), values[i]);
	AMissionController::GetInstance()->SetMissionParameters(count, values);
	return true;
}

// The objective and up to three values for its texts.
AParam AMission::SetObjectiveParameters(const AParams& arguments, AParams&)
{
	PPropertyValue values[VALUE_COUNT];
	const int count = arguments.NumParams() - 1;
	for (int i = 0; i < count && i < VALUE_COUNT; ++i)
		ParamToPropertyValue(arguments.GetParam(i + 1), values[i]);
	AMissionController::GetInstance()->SetObjectiveParameters(arguments.GetParam(0).GetInt32() - 1, count, values);
	return true;
}

AParam AMission::SetObjectiveParametersFromVars(const AParams& arguments, AParams& variables)
{
	PPropertyValue values[VALUE_COUNT];
	const int count = arguments.NumParams() - 1;
	for (int i = 0; i < count && i < VALUE_COUNT; ++i)
		ParamToPropertyValue(variables.GetParam(arguments.GetParam(i + 1).GetInt32()), values[i]);
	AMissionController::GetInstance()->SetObjectiveParameters(arguments.GetParam(0).GetInt32() - 1, count, values);
	return true;
}

// The bit of the hint and its text.
AParam AMission::SysInternalHintFn(const AParams& arguments, AParams&)
{
	HintInfo hint;
	hint.m_iFlag = arguments.GetParam(0).GetInt32();
	hint.m_oText = GetText(arguments.GetParam(1));
	m_oHints.Push(hint);
	m_oCurrentHint = Toshi::TArray<HintInfo>::Iterator(m_oHints.GetNumElements() - 1, &m_oHints);
	return AParam();
}

// The bit, the objective and which text of it.
AParam AMission::SysInternalHintObjFn(const AParams& arguments, AParams&)
{
	HintInfo hint;
	hint.m_iFlag = arguments.GetParam(0).GetInt32();
	hint.m_iObjective = arguments.GetParam(1).GetInt32() - 1;
	hint.m_eText = static_cast<HintInfo::Text>(arguments.GetParam(2).GetInt32());
	m_oHints.Push(hint);
	m_oCurrentHint = Toshi::TArray<HintInfo>::Iterator(m_oHints.GetNumElements() - 1, &m_oHints);
	return AParam();
}

AParam AMission::SetHintFlag(const AParams& arguments, AParams&)
{
	m_uiEnabledHints |= static_cast<unsigned int>(arguments.GetParam(0).GetInt32());
	return AParam();
}

AParam AMission::ClearHintFlag(const AParams& arguments, AParams&)
{
	m_uiEnabledHints &= ~static_cast<unsigned int>(arguments.GetParam(0).GetInt32());
	if (m_bIsHintVisible && !m_oCurrentHint.IsOver() &&
	    (m_uiEnabledHints & static_cast<unsigned int>(m_oCurrentHint->m_iFlag)) == 0)
	{
		AParams none;
		ShowNextHint(AParams(), none);
	}
	return AParam();
}

// The next one that is enabled, from the start again after the last.
AParam AMission::ShowNextHint(const AParams&, AParams&)
{
	const int count = m_oHints.GetNumElements();
	if (!AMissionController::GetInstance()->IsPaused() &&
	    count > 0) // the original reads the first hint even without any
	{
		const int current = m_oCurrentHint.IsOver() ? count - 1 : m_oCurrentHint.GetIndex();
		for (int i = 1; i <= count; ++i)
		{
			const int index = (current + i) % count;
			if ((m_uiEnabledHints & static_cast<unsigned int>(m_oHints[index].m_iFlag)) == 0)
				continue;
			ShowHint(m_oHints[index]);
			m_oCurrentHint = Toshi::TArray<HintInfo>::Iterator(index, &m_oHints);
			return true;
		}
	}
	jpog::GetRootStateController().GetCurrentHUDState().SetHintMessage(TLString(), 0.0f);
	m_bIsHintVisible = false;
	return true;
}

AParam AMission::HideHint(const AParams&, AParams&)
{
	AGUISystem::GetGUISystem()->UnlockHintMessage();
	jpog::GetRootStateController().GetCurrentHUDState().SetHintMessage(TLString(), 0.0f);
	m_bIsHintVisible = false;
	return AParam();
}

void AMission::ShowHint(const HintInfo& hint)
{
	AMissionController& controller = *AMissionController::GetInstance();
	TLString text;
	if (hint.m_iObjective < 0)
		text = ALocale::FormatTags(hint.m_oText);
	else if (hint.m_eText == HintInfo::TEXT_NAME)
		text = controller.GetObjectiveName(hint.m_iObjective);
	else if (hint.m_eText == HintInfo::TEXT_TIP)
		text = controller.GetObjectiveTip(hint.m_iObjective);
	else if (hint.m_eText == HintInfo::TEXT_DESCRIPTION)
		text = controller.GetObjectiveDescription(hint.m_iObjective, 0);
	m_bIsHintVisible = true;
	jpog::MissionHelpers::GetCurrentHUD().SetHintMessage(text, 0.0f);
}

namespace
{

// With all menus that the item is in. The commands of the park's toolbar are in the menus that they open.
void SetMenuFlash(AGUIMenuItem* const (&items)[8], const AParam& command, bool isFlashing)
{
	AGUIMenu* menu = AGUISystem::GetGUISystem()->GetMenu();
	if (!menu)
		return;
	AGUIMenuItem* item = menu->FindItemByCommand(TSystem::GetCStringPool()->Get(command.GetString()), true);
	while (item)
	{
		item->SetState(Toshi::TGUIWidget::STATE_SELECTED, isFlashing);
		AGUIMenuItem* next = static_cast<AGUIMenuItem*>(item->GetParent());
		for (int i = 0; i < 4; ++i)
		{
			if (item == items[i])
				next = items[i + 4];
		}
		item = next;
	}
}

void UpdateToolbar()
{
	jpog::GetRootStateController().GetToolbarHudElement()->GetMenuBar()->UpdateMenu();
}

} // namespace

AParam AMission::StartMenuFlash(const AParams& arguments, AParams&)
{
	SetMenuFlash(m_apMenuItems, arguments.GetParam(0), true);
	UpdateToolbar();
	return true;
}

AParam AMission::StopMenuFlash(const AParams& arguments, AParams&)
{
	SetMenuFlash(m_apMenuItems, arguments.GetParam(0), false);
	UpdateToolbar();
	return true;
}

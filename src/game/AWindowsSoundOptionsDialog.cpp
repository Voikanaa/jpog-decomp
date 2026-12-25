#include "game/AWindowsSoundOptionsDialog.h"

#include "game/AFrontEndOptionsState.h"
#include "game/AMusicManager.h"
#include "game/AOptions.h"
#include "game/ASoundManager.h"
#include "game/StateLink.h"
#include "pguicore/PGUIDialog.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TGUIValueChangeEvent;
using Toshi::TGUIWidget;
using Toshi::TObject;

JPOG_DEFINE_CLASS(AWindowsSoundOptionsDialog, AGameDialog)

namespace
{

constexpr auto HUD_OPTIONS = static_cast<AGUIGameHUD::HUDComponents>(0x4008);
constexpr int TEXT_HARDWARE = 0x4C90;
constexpr int TEXT_SOFTWARE = 0x4C91;
constexpr int EXAMPLE_VOICE = 0x1E4; // of Sound.ini

} // namespace

AWindowsSoundOptionsDialog::AWindowsSoundOptionsDialog()
    : AGameDialog("AWindowsSoundOptionsDialog", AGUISystem::DIALOG_POPUP, HUD_OPTIONS)
{
	const auto findSlider = [this](const char* name)
	{ return static_cast<PGUISliderBar*>(m_pGUIDialog->FindNamedChild(name)); };
	m_pMusicVolume = findSlider("MusicVolume");
	m_pSFXVolume = findSlider("SFXVolume");
	m_pVoiceVolume = findSlider("VoiceVolume");
	m_pAmbientVolume = findSlider("AmbientVolume");
	m_pMusicLabel = m_pGUIDialog->FindNamedChild("MusicVolumeLabel");
	m_pSFXLabel = m_pGUIDialog->FindNamedChild("SFXVolumeLabel");
	m_pVoiceLabel = m_pGUIDialog->FindNamedChild("VoiceVolumeLabel");
	m_pAmbientLabel = m_pGUIDialog->FindNamedChild("AmbientVolumeLabel");

	m_pHardwareList = static_cast<PGUIListBox*>(m_pGUIDialog->FindNamedChild("HardwareList"));
	constexpr unsigned int STATE = TGUIWidget::STATE_ENABLED | TGUIWidget::STATE_VISIBLE;
	Toshi::TLocale& locale = *Toshi::TSystem::GetLocale();
	m_pHardwareItem = new PGUIItemData(PPropertyValue(locale.Get(TEXT_HARDWARE)), STATE);
	m_pHardwareList->AddItem(m_pHardwareItem);
	m_pSoftwareItem = new PGUIItemData(PPropertyValue(locale.Get(TEXT_SOFTWARE)), STATE);
	m_pHardwareList->AddItem(m_pSoftwareItem);
}

// The list doesn't delete its items when it goes; the original leaves them.
AWindowsSoundOptionsDialog::~AWindowsSoundOptionsDialog()
{
	m_pHardwareList->RemoveAllItems();
}

bool AWindowsSoundOptionsDialog::OnActivate()
{
	const bool result = AGameDialog::OnActivate();
	// The player should hear the changes, but a park is paused.
	if (jpog::HasGameController() && ASoundManager::IsPaused())
		ASoundManager::UnPause(true);

	m_oMusicListener.Connect(m_pMusicVolume->GetValueEmitter(), this, OnMusicVolumeValueChange, 0);
	m_oSFXListener.Connect(m_pSFXVolume->GetValueEmitter(), this, OnSFXVolumeValueChange, 0);
	m_oVoiceListener.Connect(m_pVoiceVolume->GetValueEmitter(), this, OnVoiceVolumeValueChange, 0);
	m_oAmbientListener.Connect(m_pAmbientVolume->GetValueEmitter(), this, OnAmbientVolumeValueChange, 0);
	m_oFocusListener.Connect(m_pGUIDialog->GetScreen()->GetFocusChangeEmitter(), this, OnFocusChange, 0);
	m_oHardwareListener.Connect(m_pHardwareList->GetItemChangeEmitter(), this, OnHardwareChange, 0);

	m_pMusicVolume->SetCurrentValue(AMusicManager::GetInstance()->GetMasterVolume());
	m_pSFXVolume->SetCurrentValue(ASoundManager::GetSFXVolume());
	m_pVoiceVolume->SetCurrentValue(ASoundManager::GetVoiceVolume());
	m_pAmbientVolume->SetCurrentValue(ASoundManager::GetAmbientVolume());

	m_bMessageShown = true; // not for this
	m_pHardwareList->SelectItem(ASoundManager::IsHardwareMode() ? m_pHardwareItem : m_pSoftwareItem);
	m_bMessageShown = false;
	return result;
}

bool AWindowsSoundOptionsDialog::OnDeactivate()
{
	if (jpog::HasGameController() && !ASoundManager::IsPaused())
		ASoundManager::Pause(true);
	m_oMusicListener.Disconnect();
	m_oSFXListener.Disconnect();
	m_oVoiceListener.Disconnect();
	m_oAmbientListener.Disconnect();
	m_oHardwareListener.Disconnect();
	ASoundManager::GetInstance()->StopSound(m_iVoiceChannel);
	m_oFocusListener.Disconnect();
	return AGameDialog::OnDeactivate();
}

bool AWindowsSoundOptionsDialog::OnUpdate(float deltaTime)
{
	return AGameDialog::OnUpdate(deltaTime);
}

void AWindowsSoundOptionsDialog::UpdateFields()
{
	AGameDialog::UpdateFields();
}

bool TSTDCALL AWindowsSoundOptionsDialog::OnMusicVolumeValueChange(AWindowsSoundOptionsDialog*, PGUISliderBar*,
                                                                   TGUIValueChangeEvent* event)
{
	AMusicManager* music = AMusicManager::GetInstance();
	music->SetMasterVolume(event->GetFloat());
	music->SerialiseOptions(*AOptions::GetOptions());
	return true;
}

bool TSTDCALL AWindowsSoundOptionsDialog::OnSFXVolumeValueChange(AWindowsSoundOptionsDialog*, PGUISliderBar*,
                                                                 TGUIValueChangeEvent* event)
{
	ASoundManager::SetSFXVolume(event->GetFloat());
	ASoundManager::GetInstance()->SerialiseOptions(*AOptions::GetOptions());
	return true;
}

bool TSTDCALL AWindowsSoundOptionsDialog::OnVoiceVolumeValueChange(AWindowsSoundOptionsDialog* dialog, PGUISliderBar*,
                                                                   TGUIValueChangeEvent* event)
{
	ASoundManager* sounds = ASoundManager::GetInstance();
	ASoundManager::SetVoiceVolume(event->GetFloat());
	sounds->SerialiseOptions(*AOptions::GetOptions());
	dialog->m_iVoiceChannel = sounds->PlaySound(EXAMPLE_VOICE);
	return true;
}

// The original also has an example for this one (sound 0x2DA), but starts it when a widget gets the focus that it
// never looks up, so it can't be heard.
bool TSTDCALL AWindowsSoundOptionsDialog::OnAmbientVolumeValueChange(AWindowsSoundOptionsDialog*, PGUISliderBar*,
                                                                     TGUIValueChangeEvent* event)
{
	ASoundManager::SetAmbientVolume(event->GetFloat());
	ASoundManager::GetInstance()->SerialiseOptions(*AOptions::GetOptions());
	return true;
}

bool TSTDCALL AWindowsSoundOptionsDialog::OnFocusChange(AWindowsSoundOptionsDialog* dialog, Toshi::TGUIScreen*,
                                                        Toshi::TGUIFocusChangeEvent* event)
{
	if (event->m_pTo != nullptr) // the original doesn't ask, but has all labels
	{
		if (event->m_pTo == dialog->m_pSFXLabel)
			dialog->m_pSFXVolume->RequestFocus();
		else if (event->m_pTo == dialog->m_pMusicLabel)
			dialog->m_pMusicVolume->RequestFocus();
		else if (event->m_pTo == dialog->m_pVoiceLabel)
			dialog->m_pVoiceVolume->RequestFocus();
		else if (event->m_pTo == dialog->m_pAmbientLabel)
			dialog->m_pAmbientVolume->RequestFocus();
	}
	ASoundManager::GetInstance()->StopSound(dialog->m_iVoiceChannel);
	return true;
}

bool TSTDCALL AWindowsSoundOptionsDialog::OnHardwareChange(AWindowsSoundOptionsDialog* dialog, PGUIListBox*,
                                                           Toshi::PGUIItemChangeEvent*)
{
	ASoundManager::SetHardwareMode(dialog->m_pHardwareList->GetSelectedItem() == dialog->m_pHardwareItem);
	ASoundManager::GetInstance()->SerialiseOptions(*AOptions::GetOptions());
	if (!dialog->m_bMessageShown)
	{
		jpog::ShowRestartMessage();
		dialog->m_bMessageShown = true;
	}
	return true;
}

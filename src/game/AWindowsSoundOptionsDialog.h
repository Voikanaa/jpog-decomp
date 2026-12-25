#pragma once

#include "game/AGameDialog.h"
#include "pguicore/PGUIListBox.h"
#include "pguicore/PGUISliderBar.h"
#include "toshi/gui/TGUIScreen.h"

// The volumes, and whether the sound card mixes the sounds (SimJP.exe).
class AWindowsSoundOptionsDialog : public AGameDialog
{
public:
	AWindowsSoundOptionsDialog();
	~AWindowsSoundOptionsDialog() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool OnActivate() override;
	bool OnDeactivate() override;
	bool OnUpdate(float deltaTime) override;

protected:
	void UpdateFields() override;

	static bool TSTDCALL OnMusicVolumeValueChange(AWindowsSoundOptionsDialog* dialog, PGUISliderBar* slider,
	                                              Toshi::TGUIValueChangeEvent* event);
	static bool TSTDCALL OnSFXVolumeValueChange(AWindowsSoundOptionsDialog* dialog, PGUISliderBar* slider,
	                                            Toshi::TGUIValueChangeEvent* event);
	static bool TSTDCALL OnVoiceVolumeValueChange(AWindowsSoundOptionsDialog* dialog, PGUISliderBar* slider,
	                                              Toshi::TGUIValueChangeEvent* event); // says something
	static bool TSTDCALL OnAmbientVolumeValueChange(AWindowsSoundOptionsDialog* dialog, PGUISliderBar* slider,
	                                                Toshi::TGUIValueChangeEvent* event);
	// A label gives the focus to its slider.
	static bool TSTDCALL OnFocusChange(AWindowsSoundOptionsDialog* dialog, Toshi::TGUIScreen* screen,
	                                   Toshi::TGUIFocusChangeEvent* event);
	static bool TSTDCALL OnHardwareChange(AWindowsSoundOptionsDialog* dialog, PGUIListBox* list,
	                                      Toshi::PGUIItemChangeEvent* event);

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	using SliderListener = Toshi::TListener<AWindowsSoundOptionsDialog, PGUISliderBar, Toshi::TGUIValueChangeEvent>;

	PGUISliderBar* m_pMusicVolume;
	PGUISliderBar* m_pSFXVolume;
	PGUISliderBar* m_pVoiceVolume;
	PGUISliderBar* m_pAmbientVolume;
	Toshi::TGUIWidget* m_pMusicLabel;
	Toshi::TGUIWidget* m_pSFXLabel;
	Toshi::TGUIWidget* m_pVoiceLabel;
	Toshi::TGUIWidget* m_pAmbientLabel;
	PGUIListBox* m_pHardwareList;
	PGUIItemData* m_pHardwareItem; // the list owns both
	PGUIItemData* m_pSoftwareItem;
	SliderListener m_oMusicListener;
	SliderListener m_oSFXListener;
	SliderListener m_oVoiceListener;
	SliderListener m_oAmbientListener;
	Toshi::TListener<AWindowsSoundOptionsDialog, Toshi::TGUIScreen, Toshi::TGUIFocusChangeEvent> m_oFocusListener;
	Toshi::TListener<AWindowsSoundOptionsDialog, PGUIListBox, Toshi::PGUIItemChangeEvent> m_oHardwareListener;
	int m_iVoiceChannel = -1;     // of the example
	bool m_bMessageShown = false; // that the change needs a restart
};

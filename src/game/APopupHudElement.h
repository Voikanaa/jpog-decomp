#pragma once

#include "game/AHudElement.h"
#include "game/ASound.h"

namespace Toshi
{
class TPCString;
} // namespace Toshi

// A message at the top right that goes away after some time (SimJP.exe).
class APopupHudElement : public AWidgetHudElement
{
public:
	APopupHudElement(); // of the dialog "DefaultPopupHUD", without a sound
	APopupHudElement(const char* dialog, ASound::SFXID sound);
	~APopupHudElement() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool Init() override;
	void SetHudVisibility(AGUIGameHUD::HUDComponents components) override;

	virtual void Trigger() = 0; // our name
	virtual void ForceStopTrigger();

protected:
	void Imp_Update(float deltaTime) override;
	virtual void OnTrigger(float seconds); // shows it
	virtual void OnEndTrigger();

	// Of the widgets that "DefaultPopupHUD" has: a picture and a text of the locale.
	bool SetDefaultPopupFace(const Toshi::TPCString& textureSection);
	bool SetDefaultPopupLabel(int text);

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	const char* m_szDialog;
	ASound::SFXID m_eSound;
	float m_fTimeLeft = 0.0f;
};

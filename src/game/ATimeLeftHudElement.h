#pragma once

#include "game/AHudElement.h"

// The time that is left in a mission or a small game (SimJP.exe).
class ATimeLeftHudElement : public AWidgetHudElement
{
public:
	enum Format : int // our names
	{
		FORMAT_SECONDS,           // 12.34
		FORMAT_MINUTES,           // 1:02
		FORMAT_MINUTES_HUNDREDTHS // 1:02.34
	};

	ATimeLeftHudElement() = default;
	~ATimeLeftHudElement() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool Init() override;
	void SetHudVisibility(AGUIGameHUD::HUDComponents components) override;

	void SetTime(float seconds); // below 0 it shows another text
	void SetFormat(Format format) { m_eFormat = format; }

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Format m_eFormat = FORMAT_SECONDS;
	Toshi::TGUIWidget* m_pTime = nullptr;
	int m_i24 = 0; // unused
};

JPOG_ASSERT_SIZE(ATimeLeftHudElement, 0x28);

#pragma once

#include "game/AHudElement.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/TEvent.h"

namespace Toshi
{
class TGUIWidgetPaintEvent;
} // namespace Toshi

// The weather forecast (SimJP.exe). Quirk `forecast-hidden`: unfinished in the original: it hides the forecast and
// never shows it.
class AWeatherHudElement : public AWidgetHudElement
{
public:
	AWeatherHudElement();
	AWeatherHudElement(const AWeatherHudElement& other);
	~AWeatherHudElement() override;

	bool Init() override;
	void SetHudVisibility(AGUIGameHUD::HUDComponents components) override;

protected:
	static bool TSTDCALL OnPaint(AWeatherHudElement* element, Toshi::TGUIWidget* widget,
	                             Toshi::TGUIWidgetPaintEvent* event);

	JPOG_DECLARE_GAME_CLASS()

	void* m_apUnused1C[6] = {}; // never set
	Toshi::TGUIWidget* m_pForecast = nullptr;
	Toshi::TListener<AWeatherHudElement, Toshi::TGUIWidget, Toshi::TGUIWidgetPaintEvent> m_oPaintListener;
};

JPOG_ASSERT_SIZE(AWeatherHudElement, 0x4C);

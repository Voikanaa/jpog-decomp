#include "game/AWeatherHudElement.h"

#include "game/WidgetText.h"
#include "toshi/render/DefineClass.h"

using namespace Toshi;

namespace
{

constexpr unsigned int COMPONENT_WEATHER = 0x200;

} // namespace

JPOG_DEFINE_CLASS(AWeatherHudElement, AWidgetHudElement)

AWeatherHudElement::AWeatherHudElement() = default;

AWeatherHudElement::AWeatherHudElement(const AWeatherHudElement& other) = default;

AWeatherHudElement::~AWeatherHudElement() = default;

bool AWeatherHudElement::Init()
{
	AWidgetHudElement::Init();
	LoadWidget(TCString("WeatherHUD"));
	m_pForecast = GetWidget()->FindNamedChild("Forecast");
	m_pForecast->SetState(TGUIWidget::STATE_VISIBLE, false);
	m_oPaintListener.Connect(GetWidget()->GetPaintEmitter(), this, OnPaint, 0);
	return true;
}

// Shows the widget directly, whether the element is visible or not.
void AWeatherHudElement::SetHudVisibility(AGUIGameHUD::HUDComponents components)
{
	GetWidget()->SetState(TGUIWidget::STATE_VISIBLE, (components & COMPONENT_WEATHER) != 0);
}

// The original gets the park's age in months here, but does nothing with it.
bool TSTDCALL AWeatherHudElement::OnPaint(AWeatherHudElement*, TGUIWidget*, TGUIWidgetPaintEvent*)
{
	return true;
}

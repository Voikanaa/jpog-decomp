#include "game/AWeatherForecastPopup.h"

#include "game/ALocale.h"
#include "game/AParkManager.h"
#include "game/ARootStateController.h"
#include "game/ParkState.h"
#include "game/StateLink.h"
#include "game/UnitLink.h"
#include "pguicore/PGUIDialog.h"
#include "toshi/gui/TGUIWidget.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TGUIWidget;
using Toshi::TLString;
using Toshi::TObject;
using Toshi::TWString;

JPOG_DEFINE_CLASS(AWeatherForecastPopup, AGameDialog)

namespace
{

constexpr auto HUD_WITH_FORECAST = static_cast<AGUIGameHUD::HUDComponents>(8);

constexpr int TEXT_JANUARY = 0x1C13;
constexpr int TEXT_WEATHER = 0x2054; // the first of five
constexpr int TEXT_HEADING = 0x205B; // what follows the month
constexpr int MONTH_COUNT = 12;
constexpr int WEATHER_COUNT = 5;

constexpr const char* ICONS[WEATHER_COUNT] = {"WeatherSunny", "WeatherRainLight", "WeatherRainHeavy", "WeatherTornado",
                                              "WeatherHeatwave"};

} // namespace

AWeatherForecastPopup::AWeatherForecastPopup()
    : AGameDialog("AWeatherForecastPopup", AGUISystem::DIALOG_POPUP, jpog::DEFAULT_DIALOG_HUD)
{
	for (std::size_t i = 0; i < m_aForecasts.size(); ++i)
	{
		const auto find = [&](const char* name)
		{
			Toshi::TCString fullName;
			fullName.Format("%s%i", name, static_cast<int>(i) + 1);
			return m_pGUIDialog->FindNamedChild(fullName.GetString(0));
		};
		m_aForecasts[i] = {find("ForecastHeading"), find("ForecastText"), find("ForecastIcon")};
	}
}

AWeatherForecastPopup::~AWeatherForecastPopup()
{
	for (const Forecast& forecast : m_aForecasts)
	{
		if (forecast.pHeading != nullptr)
			forecast.pHeading->SetParameter(0, TLString());
		if (forecast.pText != nullptr)
			forecast.pText->SetParameter(0, TLString());
		if (forecast.pIcon != nullptr)
			forecast.pIcon->SetParameter(0, static_cast<Toshi::TGUITextureSection*>(nullptr));
	}
}

bool AWeatherForecastPopup::OnActivate()
{
	jpog::GetRootStateController().GetCurrentHUDState().SetHUD(HUD_WITH_FORECAST);
	UpdateAllLabels();
	return AGameDialog::OnActivate();
}

// Quirk `forecast-texts`: only clears the texts of the first one.
bool AWeatherForecastPopup::OnDeactivate()
{
	for (const char* name : {"ForecastText1", "ForecastHeading1"})
	{
		if (TGUIWidget* widget = m_pGUIDialog->FindNamedChild(name))
			widget->SetParameter(0, TLString());
	}
	return AGameDialog::OnDeactivate();
}

bool AWeatherForecastPopup::OnUpdate(float deltaTime)
{
	if (m_eWeather != AParkManager::GetWeatherManager()->GetCurrentWeather())
		UpdateAllLabels();
	return AGameDialog::OnUpdate(deltaTime);
}

void AWeatherForecastPopup::UpdateFields()
{
	AGameDialog::UpdateFields();
}

void AWeatherForecastPopup::UpdateAllLabels()
{
	AWeatherManager& weathers = *AParkManager::GetWeatherManager();
	m_eWeather = weathers.GetCurrentWeather();
	const auto show = [](const Forecast& forecast, int weather, float temperature, int month)
	{
		if (weather == WEATHER_COUNT) // none
			return;
		Toshi::TLocale& locale = *Toshi::TSystem::GetLocale();
		const bool isKnown = weather >= 0 && weather < WEATHER_COUNT;
		TWString text;
		ALocale::FormatTemperature(temperature, text);
		text += TWString(" ");
		if (isKnown)
			text += ALocale::FormatTags(TEXT_WEATHER + weather).GetLocalisedString();
		TWString heading;
		if (month >= 0 && month < MONTH_COUNT)
			heading += ALocale::FormatTags(TEXT_JANUARY + month).GetLocalisedString();
		heading += TWString(": ");
		heading += ALocale::FormatTags(TEXT_HEADING).GetLocalisedString();

		if (forecast.pHeading != nullptr)
			forecast.pHeading->SetParameter(0, heading);
		if (forecast.pText != nullptr)
			forecast.pText->SetParameter(0, locale.GetVolatile(text));
		Toshi::TGUITextureSection* icon =
		    isKnown ? jpog::FindTextureSection(Toshi::TSystem::GetCStringPool()->Get(ICONS[weather])) : nullptr;
		if (icon != nullptr && forecast.pIcon != nullptr)
			forecast.pIcon->SetParameter(0, icon);
	};
	show(m_aForecasts[0], m_eWeather, weathers.GetCurrentTemperature(), weathers.GetCurWeatherMonth());
	show(m_aForecasts[1], weathers.GetNextWeather(), weathers.GetNextTemperature(), weathers.GetNextWeatherMonth());
	show(m_aForecasts[2], weathers.GetNextNextWeather(), weathers.GetNextNextTemperature(),
	     weathers.GetNextNextWeatherMonth());
}

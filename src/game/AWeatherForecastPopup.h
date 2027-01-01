#pragma once

#include "game/AGameDialog.h"
#include "game/AWeatherManager.h"

#include <array>

namespace Toshi
{
class TGUIWidget;
} // namespace Toshi

// The weather now and the next two kinds of it (SimJP.exe), which the map shows.
class AWeatherForecastPopup : public AGameDialog
{
public:
	AWeatherForecastPopup();
	~AWeatherForecastPopup() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool OnActivate() override;
	bool OnDeactivate() override;
	bool OnUpdate(float deltaTime) override;

protected:
	void UpdateFields() override;
	void UpdateAllLabels();

private:
	struct Forecast // our name; the widgets can be null
	{
		Toshi::TGUIWidget* pHeading;
		Toshi::TGUIWidget* pText;
		Toshi::TGUIWidget* pIcon;
	};

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	AWeatherManager::WEATHERTYPE m_eWeather = AWeatherManager::WEATHER_NORMAL;
	std::array<Forecast, 3> m_aForecasts = {};
};

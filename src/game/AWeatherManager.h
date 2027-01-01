#pragma once

#include "common/abi.h"
#include "toshi/kernel/TEvent.h"

namespace Toshi
{
class TQuaternion;
class TVector3;
} // namespace Toshi

// The park's weather (SimJP.exe). Not written yet: only what finished code uses.
class AWeatherManager
{
public:
	enum WEATHERTYPE : int // our names
	{
		WEATHER_NORMAL,
		WEATHER_LIGHT_RAIN,
		WEATHER_HEAVY_RAIN,
		WEATHER_TORNADO,
		WEATHER_HEAT
	};

	enum WEATHERSEASON : int // our names
	{
		SEASON_DRY,
		SEASON_WET
	};

	enum WEATHERCHEAT : int // our names
	{
		CHEAT_SUNNY = 1,
		CHEAT_RAIN = 2,
		CHEAT_HEAT = 4,
		CHEAT_NO_TORNADO = 8
	};

	class AWeatherChangedEvent
	{
	public:
		WEATHERTYPE m_eWeather;
		float m_fTemperature;
	};

	WEATHERTYPE GetCurrentWeather();
	float GetCurrentTemperature();
	int GetCurWeatherMonth(); // from 0, as the other two
	// The next two kinds of weather
	WEATHERTYPE GetNextWeather();
	float GetNextTemperature();
	int GetNextWeatherMonth();
	WEATHERTYPE GetNextNextWeather();
	float GetNextNextTemperature();
	int GetNextNextWeatherMonth();
	float GetWindMagAtPos(float x, float z);
	Toshi::TEmitter<AWeatherManager, AWeatherChangedEvent>& GetWeatherChangeEmitter();
	const Toshi::TQuaternion& GetWindObjectFacing(); // for models that turn with the wind

	void GetLightAmbientStructures(WEATHERTYPE weather, Toshi::TVector3& colour);

	void SetWeather(WEATHERTYPE weather);
	void SetCheat(WEATHERCHEAT cheat);
	void SetWeatherProbability(WEATHERTYPE weather, WEATHERSEASON season, signed char percent);
	void LockCurrentWeatherType(bool isLocked);
	void SetAestheticsPaused(bool isPaused);
	void CreateLightningAtPos(float x, float z);
	void CreateThunderFlash();

	static void TSTDCALL SetScatteringNearFarOffset(float offset);
	static float GetScatteringNearFarOffset() { return sm_fScatteringNearFarOffset; }

private:
	static float sm_fScatteringNearFarOffset;
};

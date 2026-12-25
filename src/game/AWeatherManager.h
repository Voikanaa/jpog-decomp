#pragma once

#include "common/abi.h"

// The park's weather (SimJP.exe). Not written yet: only what finished code uses.
class AWeatherManager
{
public:
	enum WEATHERTYPE : int // our names
	{
		WEATHER_NORMAL,
		WEATHER_LIGHT_RAIN,
		WEATHER_HEAVY_RAIN,
		WEATHER_3,
		WEATHER_HEAT
	};

	WEATHERTYPE GetCurrentWeather();

	static void TSTDCALL SetScatteringNearFarOffset(float offset);
	static float GetScatteringNearFarOffset() { return sm_fScatteringNearFarOffset; }

private:
	static float sm_fScatteringNearFarOffset;
};

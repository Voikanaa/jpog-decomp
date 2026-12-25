#pragma once

#include "common/abi.h"

namespace Toshi
{
class TQuaternion;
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
		WEATHER_3,
		WEATHER_HEAT
	};

	WEATHERTYPE GetCurrentWeather();
	const Toshi::TQuaternion& GetWindObjectFacing(); // for models that turn with the wind

	static void TSTDCALL SetScatteringNearFarOffset(float offset);
	static float GetScatteringNearFarOffset() { return sm_fScatteringNearFarOffset; }

private:
	static float sm_fScatteringNearFarOffset;
};

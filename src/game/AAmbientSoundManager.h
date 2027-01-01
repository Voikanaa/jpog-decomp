#pragma once

// The sounds of the park's surroundings (SimJP.exe). Not written yet: only what finished code uses.
class AAmbientSoundManager
{
public:
	enum ESOUNDWEATHER : int; // as AWeatherManager::WEATHERTYPE

	void SetNewWeather(ESOUNDWEATHER weather, float fadeLength);
};

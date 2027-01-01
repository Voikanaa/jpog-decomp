#pragma once

#include "common/abi.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/TObject.h"

#include <vector>

class PProperties;

// The sounds of the park's surroundings (SimJP.exe). The park has a grid of places. What is there, such as the ocean or
// trees, and the weather tell which sounds of Data/AmbSound.ini can play there. Wind and rain can be heard everywhere.
// When the weather changes, the old sounds fade out before the new ones fade in.
class AAmbientSoundManager : public Toshi::TObject
{
	JPOG_DECLARE_GAME_CLASS()

public:
	enum ESOUNDWEATHER : int // as AWeatherManager::WEATHERTYPE
	{
		SOUNDWEATHER_NORMAL, // our names
		SOUNDWEATHER_LIGHT_RAIN,
		SOUNDWEATHER_HEAVY_RAIN,
		SOUNDWEATHER_TORNADO,
		SOUNDWEATHER_HEAT,
		NUM_SOUNDWEATHERS,
		SOUNDWEATHER_NONE = NUM_SOUNDWEATHERS
	};

	AAmbientSoundManager();
	AAmbientSoundManager(const AAmbientSoundManager&) = delete;
	AAmbientSoundManager& operator=(const AAmbientSoundManager&) = delete;
	~AAmbientSoundManager() override;

	bool Create();
	bool Destroy();
	void Update(float deltaTime);

	void SetNewWeather(ESOUNDWEATHER weather, float fadeLength);
	void PauseAll();
	void UnPauseAll();

private:
	enum Terrain : int // our names
	{
		TERRAIN_OCEAN,
		TERRAIN_SWAMP_TREE,
		TERRAIN_SWAMP_BARREN,
		TERRAIN_LAND_TREE,
		TERRAIN_LAND_BARREN,
		TERRAIN_HIGH_LAND,
		NUM_TERRAINS,
		TERRAIN_NONE = NUM_TERRAINS
	};
	enum Fade : int // our names
	{
		FADE_IN,
		FADE_OUT,
		FADE_NONE
	};

	// The sounds for a terrain: one of them plays.
	class ASoundSetting
	{
	public:
		struct Sound // our name
		{
			int sound;
			float chance; // the last one gets the rest
		};
		std::vector<Sound> m_aSounds;
	};
	struct AWeatherSounds
	{
		ASoundSetting m_aTerrains[NUM_TERRAINS];
	};

	bool LoadWeatherSubGroup(AWeatherSounds& sounds, PProperties* properties);
	bool LoadTerrainSubGroup(ASoundSetting& sounds, PProperties* properties);
	void CreateSoundIDGrid(int width, int height);

	void InitNewWeather(ESOUNDWEATHER weather);
	void SetAllVolume(float volume);
	void TurnOffAllSounds();
	// Without the ocean, which sounds the same in every weather.
	void SetAllBlendingVolume(float volume);
	void TurnOffAllBlendingSounds();

	// The sounds that can be heard everywhere.
	void Init2DSounds(ESOUNDWEATHER weather);
	void TurnOff2DSounds(ESOUNDWEATHER weather);
	void Update2DSound(ESOUNDWEATHER weather, float volume);
	void UpdateNormalSound(float volume);
	void UpdateLightRainSound(float volume);
	void UpdateHeavyRainSound(float volume);
	void UpdateTornadoSound(float volume); // these two have none
	void UpdateHeatwaveSound(float volume);

	AWeatherSounds m_aWeathers[NUM_SOUNDWEATHERS];
	int m_iGridWidth;
	int m_iGridHeight;
	std::vector<int> m_aChannels; // of each place, or -1
	std::vector<int> m_aTerrains;
	bool m_bIsPaused;
	ESOUNDWEATHER m_eWeather;
	ESOUNDWEATHER m_eOldWeather; // that fades out
	float m_fFadeTime;           // left
	float m_fFadeLength;
	Fade m_eFade;

	float m_fHighSoundHeight; // in metres
	float m_fOceanMinWater;   // the share of a place that has to be like that
	float m_fSwampMinWater;
	float m_fSwampTreeMinTree;
	float m_fLandTreeMinTree;
	float m_fHighMinHigh;

	// Channels, or -1
	int m_iLightRainWind;
	int m_iHeavyRainWind;
	int m_iNormalWind;
	int m_iLightRain;
	int m_iHeavyRain;
	int m_iHeavyRainDrops;
	int m_iNormalAir;
};

#include "game/AAmbientSoundManager.h"

#include "game/AParkManager.h"
#include "game/ASoundManager.h"
#include "game/AWeatherManager.h"
#include "game/ParkState.h"
#include "ppropertyparser/PProperties.h"
#include "ppropertyparser/PPropertyReader.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/kernel/strings/TCStringPool.h"
#include "toshi/render/DefineClass.h"
#include "toshi/terrain/THeightField.h"

using namespace Toshi;

JPOG_DEFINE_CLASS(AAmbientSoundManager, TObject)

namespace
{

// Our names
constexpr int SOUND_LIGHT_RAIN_WIND = 0x2E1;
constexpr int SOUND_RAIN = 0x2E2;
constexpr int SOUND_NORMAL_WIND = 0x2F4;
constexpr int SOUND_NORMAL_AIR = 0x2F5;
constexpr int SOUND_HEAVY_RAIN_DROPS = 0x2F6;
constexpr int SOUND_HEAVY_RAIN_WIND = 0x2F7;

ASoundManager& GetSounds()
{
	return *ASoundManager::GetInstance();
}

TPCString Pooled(const char* text)
{
	return TSystem::GetCStringPool()->Get(text);
}

PProperties* FindGroup(const PProperties& properties, const char* name)
{
	const PPropertyValue* value = properties.GetProperty(Pooled(name));
	return value != nullptr ? value->GetProperties() : nullptr;
}

int ReadInteger(const PProperties& properties, const char* name, int standard)
{
	const PPropertyValue* value = properties.GetProperty(Pooled(name));
	return value != nullptr ? value->GetInteger() : standard;
}

float ReadFloat(const PProperties& properties, const char* name, float standard)
{
	const PPropertyValue* value = properties.GetProperty(Pooled(name));
	return value != nullptr ? value->GetFloat() : standard;
}

// A sound without a place. It is silent until its first update.
int StartSound(int sound)
{
	const int channel = GetSounds().PlaySound(sound, ASoundManager::FLAG_START_PAUSED, 0.0f);
	GetSounds().SetPaused(channel, false);
	return channel;
}

void StopSound(int& channel)
{
	GetSounds().StopSound(channel);
	channel = -1;
}

float GetWind()
{
	constexpr float POSITION = 500.0f;
	return AParkManager::GetWeatherManager()->GetWindMagAtPos(POSITION, POSITION);
}

} // namespace

AAmbientSoundManager::AAmbientSoundManager()
    : m_iGridWidth(0), m_iGridHeight(0), m_bIsPaused(false), m_eWeather(SOUNDWEATHER_NONE),
      m_eOldWeather(SOUNDWEATHER_NONE), m_fFadeTime(0.0f), m_fFadeLength(0.0f), m_eFade(FADE_NONE),
      m_fHighSoundHeight(0.0f), m_fOceanMinWater(0.0f), m_fSwampMinWater(0.0f), m_fSwampTreeMinTree(0.0f),
      m_fLandTreeMinTree(0.0f), m_fHighMinHigh(0.0f), m_iLightRainWind(-1), m_iHeavyRainWind(-1), m_iNormalWind(-1),
      m_iLightRain(-1), m_iHeavyRain(-1), m_iHeavyRainDrops(-1), m_iNormalAir(-1)
{
}

AAmbientSoundManager::~AAmbientSoundManager() = default;

bool AAmbientSoundManager::Create()
{
	constexpr const char* WEATHERS[NUM_SOUNDWEATHERS] = {"Normal", "LightRain", "HeavyRain", "Tornado", "Heatwave"};
	constexpr int DEFAULT_GRID = 3;

	PPropertyReader reader;
	PProperties file;
	if (!reader.Load("Data/AmbSound.ini", file))
		return false;
	const PProperties* properties = FindGroup(file, "AmbientSounds");
	if (properties == nullptr)
		return false;
	for (int weather = 0; weather < NUM_SOUNDWEATHERS; ++weather)
		if (PProperties* group = FindGroup(*properties, WEATHERS[weather]))
			LoadWeatherSubGroup(m_aWeathers[weather], group);

	// Larger grids lose two places in each direction.
	const int width = ReadInteger(*properties, "GridWidth", DEFAULT_GRID);
	const int height = ReadInteger(*properties, "GridHeight", DEFAULT_GRID);
	CreateSoundIDGrid(width > DEFAULT_GRID ? width - 2 : width, height > DEFAULT_GRID ? height - 2 : height);

	m_fOceanMinWater = ReadFloat(*properties, "OceanMinPercentWater", 0.7f);
	m_fSwampMinWater = ReadFloat(*properties, "SwampMinPercentWater", 0.4f);
	m_fSwampTreeMinTree = ReadFloat(*properties, "SwampTreeMinPercentTree", 0.4f);
	m_fLandTreeMinTree = ReadFloat(*properties, "LandTreeMinPercentTree", 0.4f);
	m_fHighMinHigh = ReadFloat(*properties, "HighMinPercentHigh", 0.3f);
	m_fHighSoundHeight = ReadFloat(*properties, "HighSoundHeight", 20.0f);
	return true;
}

bool AAmbientSoundManager::Destroy()
{
	TurnOffAllSounds();
	return true;
}

bool AAmbientSoundManager::LoadWeatherSubGroup(AWeatherSounds& sounds, PProperties* properties)
{
	constexpr const char* TERRAINS[NUM_TERRAINS] = {"Ocean",    "SwampTree",  "SwampBarren",
	                                                "LandTree", "LandBarren", "HighLand"};
	for (int terrain = 0; terrain < NUM_TERRAINS; ++terrain)
		if (PProperties* group = FindGroup(*properties, TERRAINS[terrain]))
			LoadTerrainSubGroup(sounds.m_aTerrains[terrain], group);
	return true;
}

bool AAmbientSoundManager::LoadTerrainSubGroup(ASoundSetting& sounds, PProperties* properties)
{
	const int count = ReadInteger(*properties, "NumSounds", 0);
	for (int i = 0; i < count; ++i)
	{
		ASoundSetting::Sound sound = {-1, 0.0f};
		TCString number;
		number.Format("%d", i);
		const PPropertyValue* value =
		    properties->GetProperty(PPropertyName(Pooled("Sound"), Pooled(number.GetString(0))));
		const PProperties* group = value != nullptr ? value->GetProperties() : nullptr;
		if (group != nullptr)
		{
			sound.chance = static_cast<float>(ReadInteger(*group, "Chance", 0)) / 100.0f;
			TMath::Clip(sound.chance, 0.0f, 1.0f);
			if (const PPropertyValue* name = group->GetProperty(Pooled("Name")))
				sound.sound = ASoundManager::FindSampleByEnumName(name->GetTPCString());
		}
		sounds.m_aSounds.push_back(sound);
	}
	return true;
}

void AAmbientSoundManager::CreateSoundIDGrid(int width, int height)
{
	m_iGridWidth = width;
	m_iGridHeight = height;
	m_aChannels.assign(static_cast<std::size_t>(width) * height, -1);
	m_aTerrains.assign(static_cast<std::size_t>(width) * height, TERRAIN_NONE);
}

void AAmbientSoundManager::Update(float deltaTime)
{
	if (m_eFade == FADE_NONE)
	{
		Update2DSound(m_eWeather, 1.0f);
		return;
	}
	m_fFadeTime -= deltaTime;
	if (m_fFadeTime > 0.0f)
	{
		const bool isOut = m_eFade == FADE_OUT;
		const float volume = isOut ? m_fFadeTime / m_fFadeLength : 1.0f - m_fFadeTime / m_fFadeLength;
		SetAllBlendingVolume(volume);
		Update2DSound(isOut ? m_eOldWeather : m_eWeather, volume);
		return;
	}
	if (m_eFade == FADE_IN)
	{
		m_eFade = FADE_NONE;
		SetAllVolume(1.0f);
		return;
	}
	TurnOffAllBlendingSounds();
	TurnOff2DSounds(m_eOldWeather);
	m_eFade = FADE_IN;
	m_fFadeTime = m_fFadeLength;
	InitNewWeather(m_eWeather);
	Init2DSounds(m_eWeather);
}

void AAmbientSoundManager::SetNewWeather(ESOUNDWEATHER weather, float fadeLength)
{
	if (weather == m_eWeather)
		return;
	m_eOldWeather = m_eWeather;
	m_fFadeTime = m_fFadeLength = fadeLength * 0.5f;
	m_eWeather = weather;
	m_eFade = FADE_OUT;
}

void AAmbientSoundManager::PauseAll()
{
	if (m_bIsPaused)
		return;
	m_bIsPaused = true;
	for (const int channel : m_aChannels)
		GetSounds().SetPaused(channel, true);
	for (const int channel : {m_iLightRainWind, m_iHeavyRainWind, m_iNormalWind, m_iLightRain, m_iHeavyRain,
	                          m_iHeavyRainDrops, m_iNormalAir})
		GetSounds().SetPaused(channel, true);
}

void AAmbientSoundManager::UnPauseAll()
{
	if (!m_bIsPaused)
		return;
	m_bIsPaused = false;
	for (const int channel : m_aChannels)
		GetSounds().SetPaused(channel, false);
	for (const int channel : {m_iLightRainWind, m_iHeavyRainWind, m_iNormalWind, m_iLightRain, m_iHeavyRain,
	                          m_iHeavyRainDrops, m_iNormalAir})
		GetSounds().SetPaused(channel, false);
}

// Starts the sounds of the grid, silently. The ocean goes on as it is.
void AAmbientSoundManager::InitNewWeather(ESOUNDWEATHER weather)
{
	constexpr int SECTION_SHIFT = 4;
	ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	const THeightField& field = *terrain.GetHeightField();
	const unsigned int sizeX = field.GetFieldSizeX();
	const unsigned int sizeZ = field.GetFieldSizeZ();
	const auto width =
	    static_cast<unsigned int>(TMath::CeilToInt(static_cast<float>(sizeX) / static_cast<float>(m_iGridWidth)));
	const auto depth =
	    static_cast<unsigned int>(TMath::CeilToInt(static_cast<float>(sizeZ) / static_cast<float>(m_iGridHeight)));

	int row = 0;
	for (unsigned int top = 0; top < sizeZ; top += depth, ++row)
	{
		int column = 0;
		for (unsigned int left = 0; left < sizeX; left += width, ++column)
		{
			int numWater = 0;
			int numTrees = 0;
			int numHigh = 0;
			int numOthers = 0;
			const unsigned int firstX = left >> SECTION_SHIFT;
			const unsigned int firstZ = top >> SECTION_SHIFT;
			for (unsigned int z = firstZ; z < firstZ + (depth >> SECTION_SHIFT); ++z)
			{
				for (unsigned int x = firstX; x < firstX + (width >> SECTION_SHIFT); ++x)
				{
					// The height is that of another place, as GetSection wants metres.
					if (field.GetSection(x, z)->m_fBaseHeight > m_fHighSoundHeight)
					{
						++numHigh;
						continue;
					}
					// Only the first of the section's four cells counts.
					const unsigned int content =
					    terrain.GetSectionFlags(x, z) >> ASimJPTerrain::s_uiBLUIShift & ASimJPTerrain::s_uiUIMask;
					if (content == ASimJPTerrain::s_uiWater)
						++numWater;
					else if (content == ASimJPTerrain::s_uiPaleoTree || content == ASimJPTerrain::s_uiModernTree)
						++numTrees;
					else
						++numOthers;
				}
			}
			const std::size_t place = static_cast<std::size_t>(row) * m_iGridWidth + column;
			const int total = numWater + numTrees + numHigh + numOthers;
			if (total == 0)
			{
				m_aChannels[place] = -1;
				continue;
			}
			const float scale = 1.0f / static_cast<float>(total);
			const float water = static_cast<float>(numWater) * scale;
			const float trees = static_cast<float>(numTrees) * scale;
			Terrain kind = TERRAIN_LAND_BARREN;
			if (static_cast<float>(numHigh) * scale > m_fHighMinHigh)
				kind = TERRAIN_HIGH_LAND;
			else if (water > m_fOceanMinWater)
				kind = TERRAIN_OCEAN;
			else if (water > m_fSwampMinWater)
				kind = trees > m_fSwampTreeMinTree ? TERRAIN_SWAMP_TREE : TERRAIN_SWAMP_BARREN;
			else if (trees > m_fLandTreeMinTree)
				kind = TERRAIN_LAND_TREE;

			const std::vector<ASoundSetting::Sound>& sounds = m_aWeathers[weather].m_aTerrains[kind].m_aSounds;
			int sound = -1;
			if (!sounds.empty())
			{
				float chance = jpog::GetGameRandom().GetFloat();
				std::size_t i = 0;
				for (; i + 1 < sounds.size() && sounds[i].chance < chance; ++i)
					chance -= sounds[i].chance;
				sound = sounds[i].sound;
			}
			if (m_aTerrains[place] == TERRAIN_OCEAN)
				continue;
			m_aTerrains[place] = kind;
			const TVector3 position(static_cast<float>(left + width / 2), 0.0f, static_cast<float>(top + depth / 2));
			int& channel = m_aChannels[place];
			channel = GetSounds().PlaySound3D(sound, position, ASoundManager::FLAG_START_PAUSED, 0.0f);
			for (std::size_t i = 0; i < sounds.size() && channel == -1; ++i) // takes any that works
				channel = GetSounds().PlaySound3D(sounds[i].sound, position, ASoundManager::FLAG_START_PAUSED, 0.0f);
			if (kind == TERRAIN_OCEAN)
				GetSounds().SetVolume(channel, 1.0f);
			if (!m_bIsPaused)
				GetSounds().SetPaused(channel, false);
		}
	}
}

void AAmbientSoundManager::SetAllVolume(float volume)
{
	for (const int channel : m_aChannels)
		GetSounds().SetVolume(channel, volume);
}

void AAmbientSoundManager::SetAllBlendingVolume(float volume)
{
	for (std::size_t i = 0; i < m_aChannels.size(); ++i)
		if (m_aTerrains[i] != TERRAIN_OCEAN)
			GetSounds().SetVolume(m_aChannels[i], volume);
}

void AAmbientSoundManager::TurnOffAllSounds()
{
	for (int& channel : m_aChannels)
		StopSound(channel);
}

void AAmbientSoundManager::TurnOffAllBlendingSounds()
{
	for (std::size_t i = 0; i < m_aChannels.size(); ++i)
		if (m_aTerrains[i] != TERRAIN_OCEAN)
			StopSound(m_aChannels[i]);
}

void AAmbientSoundManager::Init2DSounds(ESOUNDWEATHER weather)
{
	switch (weather)
	{
	case SOUNDWEATHER_NORMAL:
		m_iNormalWind = StartSound(SOUND_NORMAL_WIND);
		m_iNormalAir = StartSound(SOUND_NORMAL_AIR);
		break;
	case SOUNDWEATHER_LIGHT_RAIN:
		m_iLightRainWind = StartSound(SOUND_LIGHT_RAIN_WIND);
		m_iLightRain = StartSound(SOUND_RAIN);
		break;
	case SOUNDWEATHER_HEAVY_RAIN:
		m_iHeavyRainWind = StartSound(SOUND_HEAVY_RAIN_WIND);
		m_iHeavyRain = StartSound(SOUND_RAIN);
		m_iHeavyRainDrops = StartSound(SOUND_HEAVY_RAIN_DROPS);
		break;
	default:
		break;
	}
}

void AAmbientSoundManager::TurnOff2DSounds(ESOUNDWEATHER weather)
{
	switch (weather)
	{
	case SOUNDWEATHER_NORMAL:
		StopSound(m_iNormalWind);
		StopSound(m_iNormalAir);
		break;
	case SOUNDWEATHER_LIGHT_RAIN:
		StopSound(m_iLightRainWind);
		StopSound(m_iLightRain);
		break;
	case SOUNDWEATHER_HEAVY_RAIN:
		StopSound(m_iHeavyRainWind);
		StopSound(m_iHeavyRain);
		StopSound(m_iHeavyRainDrops);
		break;
	default:
		break;
	}
}

void AAmbientSoundManager::Update2DSound(ESOUNDWEATHER weather, float volume)
{
	if (m_bIsPaused)
		return;
	switch (weather)
	{
	case SOUNDWEATHER_NORMAL:
		UpdateNormalSound(volume);
		break;
	case SOUNDWEATHER_LIGHT_RAIN:
		UpdateLightRainSound(volume);
		break;
	case SOUNDWEATHER_HEAVY_RAIN:
		UpdateHeavyRainSound(volume);
		break;
	case SOUNDWEATHER_TORNADO:
		UpdateTornadoSound(volume);
		break;
	case SOUNDWEATHER_HEAT:
		UpdateHeatwaveSound(volume);
		break;
	default:
		break;
	}
}

// Skips full volume, so these sounds stay a bit quieter after they have faded in.
void AAmbientSoundManager::UpdateNormalSound(float volume)
{
	if (volume == 1.0f)
		return;
	GetSounds().SetVolume(m_iNormalWind, volume);
	GetSounds().SetVolume(m_iNormalAir, volume);
}

void AAmbientSoundManager::UpdateLightRainSound(float volume)
{
	const float wind = GetWind();
	GetSounds().SetPitch(m_iLightRainWind, 0.4f * wind + 0.6f);
	GetSounds().SetVolume(m_iLightRainWind, (0.55f * wind + 0.45f) * volume);
	GetSounds().SetVolume(m_iLightRain, volume * (wind * 0.7f + 0.2f));
}

void AAmbientSoundManager::UpdateHeavyRainSound(float volume)
{
	const float wind = GetWind();
	GetSounds().SetPitch(m_iHeavyRainWind, 0.9f + 0.9f * wind);
	GetSounds().SetVolume(m_iHeavyRainWind, (0.65f * wind + 0.8f) * volume);
	GetSounds().SetVolume(m_iHeavyRain, volume * (0.8f * wind + 0.2f));
	GetSounds().SetVolume(m_iHeavyRainDrops, volume * (0.8f * wind + 0.2f));
}

void AAmbientSoundManager::UpdateTornadoSound(float)
{
}

void AAmbientSoundManager::UpdateHeatwaveSound(float)
{
}

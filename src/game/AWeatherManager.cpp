#include "game/AWeatherManager.h"

#include "game/AAmbientSoundManager.h"
#include "game/ALensFlareGroupParticles.h"
#include "game/AMusicManager.h"
#include "game/AOptions.h"
#include "game/AParkManager.h"
#include "game/AParkTime.h"
#include "game/ASaveData.h"
#include "game/ASky.h"
#include "game/ASteer.h"
#include "game/AUnit.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitManager.h"
#include "game/AUnitProxy.h"
#include "game/GameKernel.h"
#include "game/Ground.h"
#include "game/ParkState.h"
#include "game/RainEffect.h"
#include "game/UnitLink.h"
#include "game/WeatherLight.h"
#include "ppropertyparser/PProperties.h"
#include "ppropertyparser/PPropertyReader.h"
#include "ppropertyparser/PPropertyValue.h"
#include "simjpterrain/APerlinNoise.h"
#include "simjpterrain/ASimJPRiverGeneration.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/kernel/strings/TCStringPool.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TMaterial.h"
#include "toshi/render/TRenderContext.h"
#include "toshi/render/TSun.h"
#include "toshi/render/TSysMesh.h"
#include "toshi/render/TTextureResource.h"

using namespace Toshi;
using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_CLASS_WITH_VERSION(AWeatherManager, TTask, 0x10003)

float AWeatherManager::sm_cafWeatherLengths[NUM_WEATHERTYPES][NUM_SEASONS] = {
    {300.0f, 300.0f}, {150.0f, 300.0f}, {150.0f, 150.0f}, {60.0f, 60.0f}, {330.0f, 330.0f}};
unsigned char AWeatherManager::sm_aiWeatherProbabilities[NUM_WEATHERTYPES][NUM_SEASONS] = {
    {85, 50}, {4, 30}, {1, 15}, {0, 5}, {10, 0}};
float AWeatherManager::sm_cafMinWindSpeedsKPH[NUM_WEATHERTYPES] = {0.0f, 0.0f, 24.0f, 62.0f, 0.0f};
float AWeatherManager::sm_cafMaxWindSpeedsKPH[NUM_WEATHERTYPES] = {9.0f, 24.0f, 62.0f, 96.0f, 8.0f};
float AWeatherManager::sm_fLightRainMaxDrops = 20.0f;
float AWeatherManager::sm_fHeavyRainMaxDrops = 45.0f;
int AWeatherManager::sm_iNumMeshNodes = 90;
float AWeatherManager::sm_fScatteringNearFarOffset = 0.0f;

namespace
{

constexpr float SKY_RADIUS = 340.123444f;
constexpr float DEFAULT_LENGTH = 100.0f;    // of a kind of weather that has none
constexpr float STORM_WARNING_TIME = 60.0f; // before the tornado
constexpr float MPH_PER_KPH = 0.6214f;
constexpr int RIVER_POINTS = 19; // of the lightning
constexpr int BRANCH_POINTS = 15;

constexpr int TEXT_WEATHERTYPES = 0x2054; // one for each WEATHERTYPE
constexpr int TEXT_SEASONS = 0x2059;      // one for each WEATHERSEASON

constexpr int MUSIC_CALM_1 = 0x0B; // after a storm
constexpr int MUSIC_CALM_2 = 0x13;
constexpr unsigned int MUSIC_FLAGS = 0x80;
constexpr float MUSIC_FADE = 0.25f;

const char* const WEATHER_NAMES[AWeatherManager::NUM_WEATHERTYPES] = {"normal", "lightrain", "heavyrain", "tornado",
                                                                      "heatwave"};

bool IsStorm(AWeatherManager::WEATHERTYPE weather)
{
	return weather == AWeatherManager::WEATHER_HEAVY_RAIN || weather == AWeatherManager::WEATHER_TORNADO;
}

// `variation` is from -1 to 1.
float GetTemperature(AWeatherManager::WEATHERTYPE weather, float variation)
{
	switch (weather)
	{
	case AWeatherManager::WEATHER_NORMAL:
		return 3.0f * variation + 31.0f;
	case AWeatherManager::WEATHER_LIGHT_RAIN:
		return 4.0f * variation + 28.0f;
	case AWeatherManager::WEATHER_HEAT:
		return 2.0f * variation + 37.0f;
	default:
		return 4.0f * variation + 26.0f;
	}
}

// Models that turn with the wind point along z.
TQuaternion GetWindFacing(float angle)
{
	TQuaternion facing = TQuaternion::IDENTITY;
	facing.RotateAroundAxis(TVector3::VEC_POSX, TMath::HALF_PI);
	facing.RotateAroundAxis(TVector3::VEC_POSZ, angle);
	return facing;
}

// The property of a group, or the value without one.
float GetFloat(const PProperties& properties, const char* name, float missing)
{
	const PPropertyValue* property = properties.GetProperty(TSystem::GetCStringPool()->Get(name));
	return property == nullptr ? missing : property->GetFloat();
}

unsigned char GetPercent(const PProperties& properties, const char* name, unsigned char missing)
{
	const PPropertyValue* property = properties.GetProperty(TSystem::GetCStringPool()->Get(name));
	return property == nullptr ? missing : static_cast<unsigned char>(property->GetInteger());
}

bool ReadVector(const PProperties& properties, const char* name, TVector3& vector)
{
	const PPropertyValue* property = properties.GetProperty(TSystem::GetCStringPool()->Get(name));
	const PPropertyValueArray* array = property == nullptr ? nullptr : property->GetArray();
	if (array == nullptr || array->GetValues().GetNumElements() != 3)
		return false;
	const TArray<PPropertyValue>& values = array->GetValues();
	vector = TVector3(values[0].GetFloat(), values[1].GetFloat(), values[2].GetFloat());
	return true;
}

} // namespace

AWeatherManager::AWeatherManager()
    : m_oWeatherChangeEmitter(this), m_oWindObjectFacing(GetWindFacing(TMath::HALF_PI)),
      m_pLightningPoints(std::make_unique<ASimJPRiverGeneration>(RIVER_POINTS)),
      m_pBranchPoints(std::make_unique<ASimJPRiverGeneration>(BRANCH_POINTS))
{
	jpog::GetTerrainLight(m_vEndAmbient, m_vEndLight);
	m_vStartAmbient = m_vEndAmbient;
	m_vStartLight = m_vEndLight;
}

AWeatherManager::~AWeatherManager()
{
	delete m_pSky;
	if (m_pLightningMesh != nullptr)
		m_pLightningMesh->DestroyResource();
	if (m_pBranchMesh != nullptr)
		m_pBranchMesh->DestroyResource();
	if (m_pLightningTexture != nullptr)
		m_pLightningTexture->DestroyResource();
	if (m_pLightningMaterial != nullptr)
		m_pLightningMaterial->DestroyResource();
	SetBackGroundColour(TVector3::VEC_ZERO);
}

bool AWeatherManager::Create()
{
	SetAesDetail();
	m_pLightningMesh = CreateTriMeshStrip();
	m_pBranchMesh = CreateTriMeshStrip();
	m_pRain = std::make_unique<jpog::RainEffect>();
	LoadWeatherVals();
	if (!m_aValues[WEATHER_NORMAL].empty())
		m_oDefaultValues = m_aValues[WEATHER_NORMAL].front();
	jpog::SetGrassColourScale(m_fEndGrassModulate);
	jpog::SetTerrainWaterHeight(m_fEndWaterHeight);
	m_pSky = new ASky;
	m_pSky->Create(SKY_RADIUS - 15.0f, 100.0f, 32, 10);

	m_eCurWeather = WEATHER_NORMAL;
	m_eOldWeather = WEATHER_NORMAL;
	OverrideNextWeather(WEATHER_NORMAL);
	m_fDuration = 1.0f;
	m_fEndOfWeather = 1.0f;
	InitWeather();
	m_pOldValues = m_pCurValues;
	m_fEndOfWeather = sm_cafWeatherLengths[m_eCurWeather][GetCurSeason()];
	m_fEndOfFade = 11.0f;
	m_fLengthOfNextWeather = sm_cafWeatherLengths[m_eNextWeather][GetSeason(m_fEndOfWeather)];
	m_eNextNextWeather = GetNewWeatherType(GetSeason(m_fEndOfWeather + m_fLengthOfNextWeather));

	// Nothing fades yet.
	m_vStartAmbient = m_pCurValues->ambient;
	m_vEndAmbient = m_pCurValues->ambient;
	m_vStartLight = m_pCurValues->sun;
	m_vEndLight = m_pCurValues->sun;
	SetBackGroundColour(m_pCurValues->deepOceanColour);
	m_eOldFadeType = WEATHERFADE_NONE;
	m_pSky->FadeToNewColour(0.0f, m_pCurValues->skyFrontBottom, m_pCurValues->skyFrontTop, m_pCurValues->skyBackBottom,
	                        m_pCurValues->skyBackTop, m_eCurWeather);
	SetLightColour(m_vEndAmbient, m_vEndLight);
	jpog::SetScattering(m_pCurValues->scattering);
	jpog::SetWaterRoughness(m_pCurValues->waterRoughness);
	m_iCurFadeIn = m_eCurWeather;
	UpdateFadeLighting();
	m_fCurWindStrength = m_fNewWindStrength;
	m_fCurWindAngle = m_fNewWindAngle;
	m_vCurWindDir = TVector3::VEC_POSZ;
	m_vCurWindDir.RotateY(m_fNewWindAngle);
	m_oWindObjectFacing = GetWindFacing(-m_fCurWindAngle + TMath::HALF_PI);
	UpdateFadeWind(0.01f);

	TRenderContext& context = jpog::GetParkRenderContext();
	context.EnableFog(true);
	context.SetFogColour(m_pCurValues->fogColour);
	context.SetFogDistance(m_pCurValues->fogNear * jpog::GetFarClip(), m_pCurValues->fogFar * jpog::GetFarClip());
	if (jpog::AreModelsLitByScattering())
		jpog::SetModelLights(m_oDefaultValues.ambient, m_oDefaultValues.sun);
	return TTask::Create();
}

bool AWeatherManager::OnUpdate(float deltaTime)
{
	const float time = m_fDuration + deltaTime;
	if (time <= m_fEndOfWeather)
	{
		m_fDuration = time;
	}
	else
	{
		m_bIssuedStormWarning = false;
		m_eOldWeather = m_eCurWeather;
		if (!m_bWeatherLocked)
		{
			m_fDuration = time;
			m_eCurWeather = m_eNextWeather;
			m_eNextWeather = m_eNextNextWeather;
			m_fLengthOfNextWeather = sm_cafWeatherLengths[m_eNextWeather][GetSeason(m_fEndOfWeather)];
		}
		m_eCurFadeType = WEATHERFADE_IN;
		m_eOldFadeType = WEATHERFADE_OUT;
		m_fDuration = 0.0f;
		const float length = sm_cafWeatherLengths[m_eCurWeather][GetCurSeason()];
		m_fEndOfWeather = length > 0.0f ? length : DEFAULT_LENGTH;

		const auto chooseWeather = [this]
		{ return GetNewWeatherType(GetSeason(m_fEndOfWeather + m_fLengthOfNextWeather)); };
		if (m_iCheats & CHEAT_SUNNY)
		{
			m_eNextNextWeather = WEATHER_NORMAL;
		}
		else if (m_iCheats & CHEAT_RAIN)
		{
			m_eNextNextWeather = jpog::GetGameRandom().GetInt(2) & 1 ? WEATHER_LIGHT_RAIN : WEATHER_HEAVY_RAIN;
		}
		else if (m_iCheats & CHEAT_HEAT)
		{
			m_eNextNextWeather = WEATHER_HEAT;
		}
		else if (m_iCheats != 0) // CHEAT_NO_TORNADO
		{
			m_eNextNextWeather = chooseWeather();
			if (m_eNextNextWeather == WEATHER_TORNADO)
				m_eNextNextWeather = jpog::GetGameRandom().GetInt(4) == 2 ? WEATHER_HEAVY_RAIN : WEATHER_HEAT;
		}
		else if (m_bWeatherLocked)
		{
			m_eNextWeather = m_eCurWeather;
			m_eNextNextWeather = m_eCurWeather;
		}
		else
		{
			m_eNextNextWeather = chooseWeather();
		}
		InitWeather();
	}

	const auto updateWeather = [this, deltaTime](WEATHERTYPE weather, WEATHERFADE fade)
	{
		switch (weather)
		{
		case WEATHER_NORMAL:
			UpdateNormal(deltaTime, fade);
			break;
		case WEATHER_LIGHT_RAIN:
			UpdateLightRain(deltaTime, fade);
			break;
		case WEATHER_HEAVY_RAIN:
			UpdateHeavyRain(deltaTime, fade);
			break;
		case WEATHER_TORNADO:
			UpdateTornado(deltaTime, fade);
			break;
		case WEATHER_HEAT:
			UpdateHeatWave(deltaTime, fade);
			break;
		}
	};
	m_pSky->Update(deltaTime);
	UpdateFadeWind(deltaTime);
	if (m_eCurFadeType != WEATHERFADE_NONE && m_eOldFadeType != WEATHERFADE_NONE)
	{
		UpdateFadeWaterManager();
		UpdateFadeLighting();
		UpdateFadeWater();
		UpdateFadeGrass();
		if (m_fDuration >= m_fEndOfFade)
		{
			DeinitWeather(m_eOldWeather);
			m_eCurFadeType = WEATHERFADE_NONE;
			m_eOldFadeType = WEATHERFADE_NONE;
			m_eOldWeather = m_eCurWeather;
		}
		else
		{
			updateWeather(m_eOldWeather, m_eOldFadeType);
		}
	}
	const float timeLeft = m_fEndOfWeather - m_fDuration;
	if (m_eNextWeather == WEATHER_TORNADO && timeLeft <= STORM_WARNING_TIME && !m_bIssuedStormWarning)
	{
		jpog::QueueMovie(jpog::GAME_MOVIE_STORM, 2.0f, timeLeft);
		m_bIssuedStormWarning = true;
	}
	updateWeather(m_eCurWeather, m_eCurFadeType);
	return TTask::OnUpdate(deltaTime);
}

void AWeatherManager::OnDestroy()
{
	if (m_pSky == nullptr)
		return;
	m_pSky->Destroy();
	delete m_pSky;
	m_pSky = nullptr;
}

void AWeatherManager::OnActivate()
{
}

void AWeatherManager::OnDeactivate()
{
}

// Begins the current weather, which comes after the old one.
void AWeatherManager::InitWeather()
{
	TRandom& random = jpog::GetGameRandom();
	jpog::SetDropletFrequency(0.0f);
	m_pOldValues = m_pCurValues;
	const std::vector<jpog::WeatherValues>& values = m_aValues[m_eCurWeather];
	m_pCurValues = values.empty() ? &m_oDefaultValues
	                              : &values[static_cast<std::size_t>(random.GetInt(static_cast<int>(values.size())))];

	// The sun gets its new colour at once if the old one had no share.
	m_bFadeSunColour = false;
	if (m_pCurValues->sunColourShare > 0.0f)
	{
		TSun& sun = jpog::GetParkRenderContext().GetSun();
		if (sun.GetBiasInterp() > 0.0f)
			m_bFadeSunColour = true;
		else
			sun.SetBiasColour(m_pCurValues->sunColour, sun.GetBiasInterp());
	}
	m_vStartAmbient = m_vEndAmbient;
	m_vStartLight = m_vEndLight;
	m_vEndAmbient = m_pCurValues->ambient;
	m_vEndLight = m_pCurValues->sun;
	m_iCurFadeOut = m_eOldWeather;
	m_iCurFadeIn = m_eCurWeather;

	m_fOldWindAngle = m_fCurWindAngle;
	m_fNewWindAngle = random.GetFloat() * TMath::PI;
	m_vNewWindDir = TVector3::VEC_POSZ;
	m_vNewWindDir.RotateY(m_fNewWindAngle);
	m_fOldWindStrength = m_fCurWindStrength;
	const float minWind = sm_cafMinWindSpeedsKPH[m_eCurWeather];
	m_fNewWindStrength = random.GetFloat() * (sm_cafMaxWindSpeedsKPH[m_eCurWeather] - minWind) + minWind;

	m_fStartWaterHeight = m_fEndWaterHeight;
	m_fStartGrassModulate = m_fEndGrassModulate;
	m_fStartWaterSpecular = m_fEndWaterSpecular;
	m_fEndWaterSpecular = m_pCurValues->waterSpecular;
	m_fStartWaterRoughness = m_fEndWaterRoughness;
	m_fEndWaterRoughness = m_pCurValues->waterRoughness;

	if (m_eOldWeather != m_eCurWeather && m_eOldWeather == WEATHER_TORNADO && m_pTornado)
		if (AUnit* tornado = m_pTornado->GetUnit())
			tornado->HurtUnit(100.0f, static_cast<AUnit::UnitHurtType>(0), nullptr);
	AParkManager::GetAmbientSoundManager()->SetNewWeather(
	    static_cast<AAmbientSoundManager::ESOUNDWEATHER>(m_eCurWeather), m_fEndOfFade);
	m_fEndOfFade = IsStorm(m_eCurWeather) || IsStorm(m_eOldWeather) ? 11.0f : 5.0f;
	m_pSky->FadeToNewColour(m_fEndOfFade, m_pCurValues->skyFrontBottom, m_pCurValues->skyFrontTop,
	                        m_pCurValues->skyBackBottom, m_pCurValues->skyBackTop, m_eCurWeather);
	AUnitDinosaur::SetWeatherBias(m_eCurWeather);
	ResetModiferVars();
	const float variation = random.GetFloat() * 2.0f - 1.0f;
	AParkManager::GetGroupFlares()->Dim(m_fEndOfFade);

	// The storm's music ends. Only after a tornado does the next weather matter.
	const bool isOver = m_eOldWeather == WEATHER_HEAVY_RAIN
	                        ? !IsStorm(m_eCurWeather)
	                        : m_eOldWeather == WEATHER_TORNADO && m_eCurWeather != WEATHER_TORNADO;
	if (isOver)
	{
		const bool isRainNext = m_eOldWeather == WEATHER_TORNADO && m_eNextWeather == WEATHER_HEAVY_RAIN;
		const int music = !isRainNext && random.GetInt(2) & 1 ? MUSIC_CALM_2 : MUSIC_CALM_1;
		AMusicManager::GetInstance()->PlayTrack(static_cast<AMusic::MUSICID>(music), MUSIC_FLAGS, MUSIC_FADE, true);
	}

	switch (m_eCurWeather)
	{
	case WEATHER_NORMAL:
		InitNormal();
		break;
	case WEATHER_LIGHT_RAIN:
		InitLightRain();
		break;
	case WEATHER_HEAVY_RAIN:
		InitHeavyRain();
		break;
	case WEATHER_TORNADO:
		InitTornado();
		break;
	case WEATHER_HEAT:
		InitHeatwave();
		break;
	}
	m_fCurTemp = GetTemperature(m_eCurWeather, variation);
	m_fNextNextTemp = GetTemperature(m_eNextNextWeather, variation);
	AWeatherChangedEvent event{m_eCurWeather, m_fCurTemp};
	m_oWeatherChangeEmitter.Throw(&event);
}

void AWeatherManager::DeinitWeather(WEATHERTYPE weather)
{
	switch (weather)
	{
	case WEATHER_NORMAL:
		DeinitNormal();
		break;
	case WEATHER_LIGHT_RAIN:
		DeinitLightRain();
		break;
	case WEATHER_HEAVY_RAIN:
		DeinitHeavyRain();
		break;
	case WEATHER_TORNADO:
		DeinitTornado();
		break;
	case WEATHER_HEAT:
		DeinitHeatwave();
		break;
	}
}

void AWeatherManager::ResetModiferVars()
{
	m_fDinoThirst = 1.0f;
	m_fDinoFatigue = 1.0f;
	m_fDinoRage = 1.0f;
	m_fCleanerSpeed = 1.0f;
	m_fHelicopterSpeed = 1.0f;
	m_iVisitorSat = 0;
	m_fVisitorThirst = 1.0f;
	m_fVisitorFatigue = 1.0f;
}

void AWeatherManager::IncrementVisitorStats(int, bool)
{
}

AWeatherManager::WEATHERSEASON AWeatherManager::GetCurSeason()
{
	return GetSeason(0.0f);
}

AWeatherManager::WEATHERSEASON AWeatherManager::GetSeason(float timeFromNow)
{
	int month = 0;
	unsigned int year = 0;
	AParkTime* time = AParkManager::GetParkTime();
	time->ConvertTimeToDate(time->GetTotalParkTime() + timeFromNow, month, year);
	return month >= 5 && month <= 10 ? SEASON_WET : SEASON_DRY;
}

int AWeatherManager::GetMonth(float timeFromStart)
{
	int month = 0;
	unsigned int year = 0;
	AParkTime* time = AParkManager::GetParkTime();
	time->ConvertTimeToDate(time->GetTotalParkTime() + timeFromStart - m_fDuration, month, year);
	return month;
}

AWeatherManager::WEATHERTYPE AWeatherManager::GetNewWeatherType(WEATHERSEASON season)
{
	int percent = jpog::GetGameRandom().GetInt(0, 100);
	for (int weather = 0; weather < NUM_WEATHERTYPES; ++weather)
	{
		if (percent < sm_aiWeatherProbabilities[weather][season])
			return static_cast<WEATHERTYPE>(weather);
		percent -= sm_aiWeatherProbabilities[weather][season];
	}
	return WEATHER_NORMAL;
}

void AWeatherManager::LoadWeatherVals()
{
	PPropertyReader reader;
	PProperties properties;
	if (!reader.Load(TCString("Data/Weather.ini"), properties))
		return;
	for (int weather = 0; weather < NUM_WEATHERTYPES; ++weather)
	{
		const PPropertyValue* value = properties.GetProperty(TSystem::GetCStringPool()->Get(WEATHER_NAMES[weather]));
		if (value == nullptr || value->GetProperties() == nullptr) // the original needs them all
			return;
		const PProperties& group = *value->GetProperties();
		float (&lengths)[NUM_SEASONS] = sm_cafWeatherLengths[weather];
		lengths[SEASON_DRY] = GetFloat(group, "drylength", lengths[SEASON_DRY]);
		lengths[SEASON_WET] = GetFloat(group, "wetlength", lengths[SEASON_WET]);
		unsigned char (&percents)[NUM_SEASONS] = sm_aiWeatherProbabilities[weather];
		percents[SEASON_DRY] = GetPercent(group, "dryprobability", percents[SEASON_DRY]);
		percents[SEASON_WET] = GetPercent(group, "wetprobability", percents[SEASON_WET]);
		sm_cafMinWindSpeedsKPH[weather] = GetFloat(group, "minwindspeedKPH", sm_cafMinWindSpeedsKPH[weather]);
		sm_cafMaxWindSpeedsKPH[weather] = GetFloat(group, "maxwindspeedKPH", sm_cafMaxWindSpeedsKPH[weather]);

		for (auto property = group.Begin(); property != group.End(); ++property)
		{
			if (property->GetName().GetName().GetCString().CompareNoCase("setting", -1) != 0)
				continue;
			const PProperties* setting = property->GetValue()->GetProperties();
			jpog::WeatherValues values;
			if (setting == nullptr || !jpog::ReadWeatherValues(*setting, values))
				return;
			m_aValues[weather].push_back(values);
		}
	}
	m_afLightScales[0] = GetFloat(properties, "pc_structurescale", m_afLightScales[0]);
	m_afLightScales[1] = GetFloat(properties, "pc_dinoscale", m_afLightScales[1]);
	m_afLightScales[2] = GetFloat(properties, "pc_treescale", m_afLightScales[2]);
}

void AWeatherManager::LoadAmbientAndDiffuse()
{
	PPropertyReader reader;
	PProperties properties;
	TVector3 ambient;
	TVector3 sun;
	TVector3 scales;
	if (!reader.Load(TCString("Light.ini"), properties) || !ReadVector(properties, "Ambient", ambient) ||
	    !ReadVector(properties, "Diffuse", sun) || !ReadVector(properties, "Scales", scales))
		return;
	m_afLightScales[0] = scales.x;
	m_afLightScales[1] = scales.y;
	m_afLightScales[2] = scales.z;
	sun.Clip(0.0f, 1.0f);
	ambient.Clip(0.0f, 1.0f);
	SetLightColour(ambient, sun);
}

void AWeatherManager::Test()
{
	m_pSky->ReadValsFromFile();
}

void AWeatherManager::ReInit()
{
	if (m_iCurFadeIn < 0)
		m_iCurFadeIn = m_eCurWeather;
	UpdateFadeLighting();
}

void TSTDCALL AWeatherManager::SetAesDetail()
{
	int detail = 0;
	AOptions::GetOptions()->GetOption("Effects", detail);
	sm_fLightRainMaxDrops = detail == 0 ? 8.0f : detail == 1 ? 14.0f : 20.0f;
	sm_fHeavyRainMaxDrops = detail == 0 ? 18.0f : detail == 1 ? 31.0f : 45.0f;
	sm_iNumMeshNodes = detail == 0 ? 36 : detail == 1 ? 63 : 90;
}

void TSTDCALL AWeatherManager::SetScatteringNearFarOffset(float offset)
{
	sm_fScatteringNearFarOffset = offset;
}

void AWeatherManager::SetWeather(WEATHERTYPE weather)
{
	m_eNextWeather = weather;
	m_fEndOfWeather = m_fDuration;
	OnUpdate(0.1f);
}

void AWeatherManager::OverrideNextWeather(WEATHERTYPE weather)
{
	m_eNextWeather = weather;
}

void AWeatherManager::SetWeatherProbability(WEATHERTYPE weather, WEATHERSEASON season, signed char percent)
{
	sm_aiWeatherProbabilities[weather][season] = static_cast<unsigned char>(percent);
}

void AWeatherManager::LockCurrentWeatherType(bool isLocked)
{
	m_bWeatherLocked = isLocked;
}

void AWeatherManager::SetAestheticsPaused(bool isPaused)
{
	m_bAestheticsPaused = isPaused;
}

// Of the first three only the last one counts.
void AWeatherManager::SetCheat(WEATHERCHEAT cheat)
{
	constexpr int KINDS = CHEAT_SUNNY | CHEAT_RAIN | CHEAT_HEAT;
	switch (cheat)
	{
	case CHEAT_SUNNY:
		m_iCheats = (m_iCheats & ~KINDS) | CHEAT_SUNNY;
		m_eNextNextWeather = WEATHER_NORMAL;
		SetWeather(WEATHER_NORMAL);
		break;
	case CHEAT_RAIN:
		m_iCheats = (m_iCheats & ~KINDS) | CHEAT_RAIN;
		if (m_eNextNextWeather != WEATHER_LIGHT_RAIN && m_eNextNextWeather != WEATHER_HEAVY_RAIN)
			m_eNextNextWeather = jpog::GetGameRandom().GetInt(2) & 1 ? WEATHER_LIGHT_RAIN : WEATHER_HEAVY_RAIN;
		SetWeather(WEATHER_LIGHT_RAIN);
		break;
	case CHEAT_HEAT:
		m_iCheats = (m_iCheats & ~KINDS) | CHEAT_HEAT;
		m_eNextNextWeather = WEATHER_HEAT;
		SetWeather(WEATHER_HEAT);
		break;
	case CHEAT_NO_TORNADO:
		m_iCheats |= CHEAT_NO_TORNADO;
		if (m_eCurWeather == WEATHER_TORNADO)
			SetWeather(WEATHER_NORMAL);
		break;
	}
}

AWeatherManager::WEATHERTYPE AWeatherManager::GetCurrentWeather()
{
	return m_eCurWeather;
}

AWeatherManager::WEATHERTYPE AWeatherManager::GetPreviousWeather()
{
	return m_eOldWeather;
}

AWeatherManager::WEATHERTYPE AWeatherManager::GetNextWeather()
{
	return m_eNextWeather;
}

AWeatherManager::WEATHERTYPE AWeatherManager::GetNextNextWeather()
{
	return m_eNextNextWeather;
}

float AWeatherManager::GetCurrentTemperature()
{
	return m_fCurTemp;
}

float AWeatherManager::GetNextTemperature()
{
	return m_fNextTemp;
}

float AWeatherManager::GetNextNextTemperature()
{
	return m_fNextNextTemp;
}

int AWeatherManager::GetCurWeatherMonth()
{
	return GetMonth(m_fDuration);
}

int AWeatherManager::GetNextWeatherMonth()
{
	return GetMonth(m_fEndOfWeather);
}

int AWeatherManager::GetNextNextWeatherMonth()
{
	return GetMonth(m_fEndOfWeather + m_fLengthOfNextWeather);
}

bool AWeatherManager::IsRaining()
{
	return m_eCurWeather == WEATHER_LIGHT_RAIN || m_eCurWeather == WEATHER_HEAVY_RAIN;
}

float AWeatherManager::GetRainMag()
{
	return m_pRain->GetAmount();
}

float AWeatherManager::GetWeatherInterp()
{
	return m_fEndOfFade > m_fDuration ? m_fDuration / m_fEndOfFade : 1.0f;
}

TLString TSTDCALL AWeatherManager::GetWeatherTypeLabel(WEATHERTYPE weather)
{
	return TSystem::GetLocale()->Get(TEXT_WEATHERTYPES + weather);
}

TLString TSTDCALL AWeatherManager::GetWeatherSeasonLabel(WEATHERSEASON season)
{
	return TSystem::GetLocale()->Get(TEXT_SEASONS + season);
}

TEmitter<AWeatherManager, AWeatherManager::AWeatherChangedEvent>& AWeatherManager::GetWeatherChangeEmitter()
{
	return m_oWeatherChangeEmitter;
}

const ASky& AWeatherManager::GetSky()
{
	return *m_pSky;
}

TVector3 AWeatherManager::GetTornadoPos()
{
	AUnit* tornado = !m_pTornado ? nullptr : m_pTornado->GetUnit();
	return tornado == nullptr ? TVector3::VEC_ZERO : tornado->GetSteer().GetPosition();
}

float AWeatherManager::GetWindMagAtPos(float x, float z)
{
	return jpog::GetNoiseTexture().GetCurSectionTextureValue(2.0f * x + m_vWindPosition.x,
	                                                         2.0f * z + m_vWindPosition.z);
}

float AWeatherManager::GetWindStrengthAtPosKPH(float x, float z)
{
	return GetWindMagAtPos(x, z) * m_fCurWindStrength;
}

float AWeatherManager::GetWindStrengthInKPH()
{
	return m_fCurWindStrength;
}

float AWeatherManager::GetWindStrengthInMPH()
{
	return m_fCurWindStrength * MPH_PER_KPH;
}

float AWeatherManager::GetWindStrengthAsMag()
{
	return m_fCurWindStrength > m_fWindSpeed ? 1.0f : m_fCurWindStrength / m_fWindSpeed;
}

const TVector3& AWeatherManager::GetWindDir()
{
	return m_vCurWindDir;
}

const TQuaternion& AWeatherManager::GetWindObjectFacing()
{
	return m_oWindObjectFacing;
}

float AWeatherManager::GetDinoThirstModifier()
{
	return m_fDinoThirst;
}

float AWeatherManager::GetDinoFatigueModifier()
{
	return m_fDinoFatigue;
}

float AWeatherManager::GetDinoRageTimeModifier()
{
	return m_fDinoRage;
}

float AWeatherManager::GetCleanerSpeedModifier()
{
	return m_fCleanerSpeed;
}

float AWeatherManager::GetHelicopterSpeedModifier()
{
	return m_fHelicopterSpeed;
}

int AWeatherManager::GetVisitorSatOffset()
{
	return m_iVisitorSat;
}

float AWeatherManager::GetVisitorThirstModifier()
{
	return m_fVisitorThirst;
}

float AWeatherManager::GetVisitorFatigueModifier()
{
	return m_fVisitorFatigue;
}

bool AWeatherManager::Serialise(ASaveData& data)
{
	AUnitManager::GetUnitManager()->SerialiseUnitProxy(data, m_pTornado);
	data.PutValue("Duration", m_fDuration);
	data.PutValue("LengthOfNextWeather", m_fLengthOfNextWeather);
	data.PutValue("EndOfFade", m_fEndOfFade);
	data.PutValue("EndOfWeather", m_fEndOfWeather);
	data.PutValue("CurTemp", m_fCurTemp);
	data.PutValue("NextTemp", m_fNextTemp);
	data.PutValue("NextNextTemp", m_fNextNextTemp);
	data.PutValue("CurWeatherType", static_cast<int>(m_eCurWeather));
	data.PutValue("OldWeatherType", static_cast<int>(m_eOldWeather));
	data.PutValue("NextWeatherType", static_cast<int>(m_eNextWeather));
	data.PutValue("NextNextWeatherType", static_cast<int>(m_eNextNextWeather));
	data.PutValue("CurFadeIn", m_iCurFadeIn);
	data.PutValue("CurFadeOut", m_iCurFadeOut);
	data.PutValue("CurFadeType", static_cast<int>(m_eCurFadeType));
	data.PutValue("OldFadeType", static_cast<int>(m_eOldFadeType));
	data.PutValue("StartAmb", m_vStartAmbient);
	data.PutValue("EndAmb", m_vEndAmbient);
	data.PutValue("StartLight", m_vStartLight);
	data.PutValue("EndLight", m_vEndLight);
	data.PutValue("StartWaterHeight", m_fStartWaterHeight);
	data.PutValue("EndWaterHeight", m_fEndWaterHeight);
	data.PutValue("StartWaterSpec", m_fStartWaterSpecular);
	data.PutValue("EndWaterSpec", m_fEndWaterSpecular);
	data.PutValue("StartWaterRough", m_fStartWaterRoughness);
	data.PutValue("EndWaterRough", m_fEndWaterRoughness);
	data.PutValue("StartGrassMod", m_fStartGrassModulate);
	data.PutValue("EndGrassMod", m_fEndGrassModulate);
	data.PutValue("CurWindDir", m_vCurWindDir);
	data.PutValue("NewWindDir", m_vNewWindDir);
	data.PutValue("OldWindDirAngle", m_fOldWindAngle);
	data.PutValue("NewWindDirAngle", m_fNewWindAngle);
	data.PutValue("CurWindDirAngle", m_fCurWindAngle);
	data.PutValue("CurWindStrength", m_fCurWindStrength);
	data.PutValue("OldWindStrength", m_fOldWindStrength);
	data.PutValue("NewWindStrength", m_fNewWindStrength);
	data.PutValue("WindSpeed", m_fWindSpeed);
	data.PutValue("NewWindPos", m_vWindPosition);
	data.PutValue("DinoThirst", m_fDinoThirst);
	data.PutValue("DinoFatigue", m_fDinoFatigue);
	data.PutValue("DinoRage", m_fDinoRage);
	data.PutValue("CleanerSpeed", m_fCleanerSpeed);
	data.PutValue("HelicopterSpeed", m_fHelicopterSpeed);
	data.PutValue("VisitorSat", m_iVisitorSat);
	data.PutValue("VisitorThirst", m_fVisitorThirst);
	data.PutValue("VisitorFatigue", m_fVisitorFatigue);
	data.PutValue("TimeToNextThunder", m_fTimeToNextThunder);
	data.PutValue("LightningTimeLeft", m_fLightningTimeLeft);
	data.PutValue("ThunderTimeLeft", m_fThunderTimeLeft);
	data.PutValue("LightningLength", m_fLightningLength);
	data.PutValue("ThunderLength", m_fThunderLength);
	data.PutValue("TimeToDecTreeDensity", m_fTimeToDecTreeDensity);
	data.PutValue("IssuedStormWarning", m_bIssuedStormWarning);
	data.PutValue("WindObjectFacing", m_oWindObjectFacing);
	data.PutValue("WeatherLocked", m_bWeatherLocked);
	return true;
}

bool AWeatherManager::Deserialise(ASaveData& data)
{
	const auto isVersion = [&data](int minor)
	{ return data.GetClassVersionMajor(m_sClass) > 0 && data.GetClassVersionMinor(m_sClass) >= minor; };
	const auto getWeather = [&data](const char* name)
	{
		int weather = 0;
		data.GetValue(name, weather);
		return static_cast<WEATHERTYPE>(weather);
	};
	const auto getFade = [&data](const char* name)
	{
		int fade = 0;
		data.GetValue(name, fade);
		return static_cast<WEATHERFADE>(fade);
	};

	DeinitWeather(m_eCurWeather);
	m_iCheats = 0;
	if (isVersion(2))
		AUnitManager::GetUnitManager()->DeserialiseUnitProxy(data, m_pTornado);
	data.GetValue("Duration", m_fDuration);
	if (isVersion(3))
		data.GetValue("LengthOfNextWeather", m_fLengthOfNextWeather);
	data.GetValue("EndOfFade", m_fEndOfFade);
	data.GetValue("EndOfWeather", m_fEndOfWeather);
	data.GetValue("CurTemp", m_fCurTemp);
	if (isVersion(3))
	{
		data.GetValue("NextTemp", m_fNextTemp);
		data.GetValue("NextNextTemp", m_fNextNextTemp);
	}
	m_eCurWeather = getWeather("CurWeatherType");
	m_eOldWeather = getWeather("OldWeatherType");
	m_eNextWeather = getWeather("NextWeatherType");
	if (isVersion(3))
		m_eNextNextWeather = getWeather("NextNextWeatherType");
	data.GetValue("CurFadeIn", m_iCurFadeIn);
	data.GetValue("CurFadeOut", m_iCurFadeOut);
	m_eCurFadeType = getFade("CurFadeType");
	m_eOldFadeType = getFade("OldFadeType");

	// This changes the values above too: the original only keeps the temperatures.
	const float temperatures[3] = {m_fCurTemp, m_fNextTemp, m_fNextNextTemp};
	InitWeather();
	m_fCurTemp = temperatures[0];
	m_fNextTemp = temperatures[1];
	m_fNextNextTemp = temperatures[2];

	data.GetValue("StartAmb", m_vStartAmbient);
	data.GetValue("EndAmb", m_vEndAmbient);
	data.GetValue("StartLight", m_vStartLight);
	data.GetValue("EndLight", m_vEndLight);
	data.GetValue("StartWaterHeight", m_fStartWaterHeight);
	data.GetValue("EndWaterHeight", m_fEndWaterHeight);
	data.GetValue("StartWaterSpec", m_fStartWaterSpecular);
	data.GetValue("EndWaterSpec", m_fEndWaterSpecular);
	data.GetValue("StartWaterRough", m_fStartWaterRoughness);
	data.GetValue("EndWaterRough", m_fEndWaterRoughness);
	data.GetValue("StartGrassMod", m_fStartGrassModulate);
	data.GetValue("EndGrassMod", m_fEndGrassModulate);
	data.GetValue("CurWindDir", m_vCurWindDir);
	data.GetValue("NewWindDir", m_vNewWindDir);
	data.GetValue("OldWindDirAngle", m_fOldWindAngle);
	data.GetValue("NewWindDirAngle", m_fNewWindAngle);
	data.GetValue("CurWindDirAngle", m_fCurWindAngle);
	data.GetValue("CurWindStrength", m_fCurWindStrength);
	data.GetValue("OldWindStrength", m_fOldWindStrength);
	data.GetValue("NewWindStrength", m_fNewWindStrength);
	data.GetValue("WindSpeed", m_fWindSpeed);
	data.GetValue("NewWindPos", m_vWindPosition);
	data.GetValue("DinoThirst", m_fDinoThirst);
	data.GetValue("DinoFatigue", m_fDinoFatigue);
	data.GetValue("DinoRage", m_fDinoRage);
	data.GetValue("CleanerSpeed", m_fCleanerSpeed);
	data.GetValue("HelicopterSpeed", m_fHelicopterSpeed);
	data.GetValue("VisitorSat", m_iVisitorSat);
	data.GetValue("VisitorThirst", m_fVisitorThirst);
	data.GetValue("VisitorFatigue", m_fVisitorFatigue);
	data.GetValue("TimeToNextThunder", m_fTimeToNextThunder);
	data.GetValue("LightningTimeLeft", m_fLightningTimeLeft);
	data.GetValue("ThunderTimeLeft", m_fThunderTimeLeft);
	data.GetValue("LightningLength", m_fLightningLength);
	data.GetValue("ThunderLength", m_fThunderLength);
	if (isVersion(3))
		data.GetValue("TimeToDecTreeDensity", m_fTimeToDecTreeDensity);
	data.GetValue("IssuedStormWarning", m_bIssuedStormWarning);
	data.GetValue("WindObjectFacing", m_oWindObjectFacing);
	m_bWeatherLocked = false; // some old files don't have it
	if (static_cast<int>(data.GetFileType()) != 0 || data.IsLabelValid("WeatherLocked"))
		data.GetValue("WeatherLocked", m_bWeatherLocked);

	if (m_fDuration > m_fEndOfFade)
	{
		UpdateFadeLighting();
		UpdateFadeWater();
		UpdateFadeGrass();
		SetLightColour(m_vEndAmbient, m_vEndLight);
		jpog::SetScattering(m_pCurValues->scattering);
	}
	return true;
}

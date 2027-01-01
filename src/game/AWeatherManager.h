#pragma once

#include "game/DeclareClass.h"
#include "game/WeatherValues.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/kernel/containers/TManagedPtr.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/kernel/math/TVector3.h"

#include <memory>
#include <vector>

namespace Toshi
{
class TLString;
class TPlane;
class TSysMaterial;
class TSysMesh;
class TTerrainSection;
class TTextureResource;
} // namespace Toshi

class ASaveData;
class ASimJPRiverGeneration;
class ASky;
class AUnitProxy;

namespace jpog
{
class RainEffect;
} // namespace jpog

// The park's weather (SimJP.exe): one kind after the other for some minutes, with a fade in between. Every kind has one
// or more settings in `Data/Weather.ini`, and it changes the light, the sky, the water, the grass, the trees, the music
// and how units feel.
class AWeatherManager : public Toshi::TTask
{
	JPOG_DECLARE_GAME_CLASS()

public:
	enum WEATHERTYPE : int // our names
	{
		WEATHER_NORMAL,
		WEATHER_LIGHT_RAIN,
		WEATHER_HEAVY_RAIN,
		WEATHER_TORNADO,
		WEATHER_HEAT
	};
	static constexpr int NUM_WEATHERTYPES = 5;
	static constexpr int NUM_LIGHT_SCALES = 3;

	enum WEATHERSEASON : int // our names
	{
		SEASON_DRY,
		SEASON_WET
	};
	static constexpr int NUM_SEASONS = 2;

	enum WEATHERFADE : int // our names
	{
		WEATHERFADE_IN,
		WEATHERFADE_OUT,
		WEATHERFADE_NONE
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

	AWeatherManager();
	~AWeatherManager() override;

	bool Create() override;
	void OnDestroy() override;
	void OnActivate() override;
	void OnDeactivate() override;

	bool Serialise(ASaveData& data);
	bool Deserialise(ASaveData& data);

	void LoadWeatherVals();       // `Data/Weather.ini`
	void LoadAmbientAndDiffuse(); // the light of `Light.ini`, for developers
	void Test();

	WEATHERTYPE GetCurrentWeather();
	WEATHERTYPE GetPreviousWeather();
	float GetCurrentTemperature();
	int GetCurWeatherMonth(); // from 0, as the other two
	// The next two kinds of weather
	WEATHERTYPE GetNextWeather();
	float GetNextTemperature(); // always that of a saved game or 23.5: nothing sets it
	int GetNextWeatherMonth();
	WEATHERTYPE GetNextNextWeather();
	float GetNextNextTemperature();
	int GetNextNextWeatherMonth();
	bool IsRaining();
	float GetRainMag();       // from 0 to 1
	float GetWeatherInterp(); // how far it has faded in
	static Toshi::TLString TSTDCALL GetWeatherTypeLabel(WEATHERTYPE weather);
	static Toshi::TLString TSTDCALL GetWeatherSeasonLabel(WEATHERSEASON season);
	Toshi::TEmitter<AWeatherManager, AWeatherChangedEvent>& GetWeatherChangeEmitter();
	const ASky& GetSky();
	Toshi::TVector3 GetTornadoPos(); // zero without one

	// The wind is stronger at some places, which move with it.
	float GetWindMagAtPos(float x, float z); // from 0 to 1
	float GetWindStrengthAtPosKPH(float x, float z);
	float GetWindStrengthInKPH();
	float GetWindStrengthInMPH();
	float GetWindStrengthAsMag(); // 1 is 50 km/h or more
	const Toshi::TVector3& GetWindDir();
	const Toshi::TQuaternion& GetWindObjectFacing(); // for models that turn with the wind

	// How the weather changes the needs and the speed of units: 1 is no change, except for the offset.
	float GetDinoThirstModifier();
	float GetDinoFatigueModifier();
	float GetDinoRageTimeModifier();
	float GetCleanerSpeedModifier();
	float GetHelicopterSpeedModifier();
	int GetVisitorSatOffset();
	float GetVisitorThirstModifier();
	float GetVisitorFatigueModifier();

	void GetLightAmbient(WEATHERTYPE weather, Toshi::TVector3& colour);
	void GetLightAmbientStructures(WEATHERTYPE weather, Toshi::TVector3& colour);
	void GetLightAmbientDinosaurs(WEATHERTYPE weather, Toshi::TVector3& colour);
	void GetLightDirection(WEATHERTYPE weather, Toshi::TVector3& direction);

	void SetWeather(WEATHERTYPE weather); // at once
	void OverrideNextWeather(WEATHERTYPE weather);
	void SetCheat(WEATHERCHEAT cheat);
	void SetWeatherProbability(WEATHERTYPE weather, WEATHERSEASON season, signed char percent);
	void LockCurrentWeatherType(bool isLocked);
	void SetAestheticsPaused(bool isPaused); // the rain and lightning stand still
	void ReInit();

	void CreateLightningAtPos(float x, float z);
	void CreateThunderFlash();
	void UpdateLightning(float deltaTime);
	void UpdateThunderFlash(float deltaTime);

	void Render(Toshi::TPlane& planes, Toshi::TTerrainSection* sections);
	void RenderSky();
	void RenderLightning(Toshi::TPlane& planes);
	void RenderLightning(Toshi::TPlane& planes, float x, float z);
	Toshi::TSysMesh* CreateTriMeshStrip(); // for lightning; null if it can't be created

	static void TSTDCALL SetAesDetail(); // from the option "Effects"
	static void TSTDCALL SetScatteringNearFarOffset(float offset);

protected:
	bool OnUpdate(float deltaTime) override;

private:
	WEATHERSEASON GetCurSeason();
	WEATHERSEASON GetSeason(float timeFromNow);
	int GetMonth(float timeFromStart); // since the current weather began
	WEATHERTYPE GetNewWeatherType(WEATHERSEASON season);

	void InitWeather();
	void InitNormal();
	void InitLightRain();
	void InitHeavyRain();
	void InitTornado();
	void InitHeatwave();
	void DeinitWeather(WEATHERTYPE weather);
	void DeinitNormal();
	void DeinitLightRain();
	void DeinitHeavyRain();
	void DeinitTornado();
	void DeinitHeatwave();
	void UpdateNormal(float deltaTime, WEATHERFADE fade);
	void UpdateLightRain(float deltaTime, WEATHERFADE fade);
	void UpdateHeavyRain(float deltaTime, WEATHERFADE fade);
	void UpdateTornado(float deltaTime, WEATHERFADE fade);
	void UpdateHeatWave(float deltaTime, WEATHERFADE fade);

	void UpdateFadeLighting();
	void UpdateFadeWind(float deltaTime);
	void UpdateFadeWater();
	void UpdateFadeWaterManager();
	void UpdateFadeGrass();
	void UpdateTreeDensity(float deltaTime, int numChanges, int numUpdates, bool isLess);
	void ResetModiferVars();
	void IncrementVisitorStats(int amount, bool); // does nothing

	void SetLightInterp(float share);
	void SetLightColour(const Toshi::TVector3& ambient, const Toshi::TVector3& sun);
	void SetBackGroundColour(const Toshi::TVector3& colour);

	void CreateStripFromPoints(float top, float bottom, Toshi::TSysMesh* mesh, ASimJPRiverGeneration* points);

	static float sm_cafWeatherLengths[NUM_WEATHERTYPES][NUM_SEASONS];
	static unsigned char sm_aiWeatherProbabilities[NUM_WEATHERTYPES][NUM_SEASONS]; // in percent
	static float sm_cafMinWindSpeedsKPH[NUM_WEATHERTYPES];
	static float sm_cafMaxWindSpeedsKPH[NUM_WEATHERTYPES];
	static float sm_fLightRainMaxDrops;
	static float sm_fHeavyRainMaxDrops;
	static int sm_iNumMeshNodes;
	static float sm_fScatteringNearFarOffset;
	static const float sm_fWaterNormalHeight;
	static const float sm_fWaterDroughtHeight;
	static const float sm_fGrassNormalModulate;
	static const float sm_fGrassDroughtModulate;

	Toshi::TEmitter<AWeatherManager, AWeatherChangedEvent> m_oWeatherChangeEmitter;
	float m_fDuration = 1000000.0f; // since the current weather began
	float m_fLengthOfNextWeather = 0.0f;
	float m_fEndOfFade = 14.0f;
	float m_fEndOfWeather = 10.0f;
	float m_fCurTemp = 23.5f;
	float m_fNextTemp = 23.5f;
	float m_fNextNextTemp = 23.5f;
	WEATHERTYPE m_eCurWeather = WEATHER_NORMAL;
	WEATHERTYPE m_eOldWeather = WEATHER_HEAT;
	WEATHERTYPE m_eNextWeather = WEATHER_NORMAL;
	WEATHERTYPE m_eNextNextWeather = WEATHER_NORMAL;
	int m_iCurFadeIn = 0; // kinds of weather; negative when the light has faded
	int m_iCurFadeOut = 0;
	WEATHERFADE m_eCurFadeType = WEATHERFADE_IN;
	WEATHERFADE m_eOldFadeType = WEATHERFADE_NONE;

	std::vector<jpog::WeatherValues> m_aValues[NUM_WEATHERTYPES];
	jpog::WeatherValues m_oDefaultValues; // for a kind without any: the first normal ones
	const jpog::WeatherValues* m_pCurValues = &m_oDefaultValues;
	const jpog::WeatherValues* m_pOldValues = &m_oDefaultValues;
	float m_afLightScales[NUM_LIGHT_SCALES] = {0.75f, 1.0f, 1.0f}; // for buildings, dinosaurs and trees

	Toshi::TVector3 m_vStartAmbient;
	Toshi::TVector3 m_vEndAmbient;
	Toshi::TVector3 m_vStartLight;
	Toshi::TVector3 m_vEndLight;
	bool m_bFadeSunColour = true;
	float m_fStartWaterHeight = 0.0f;
	float m_fEndWaterHeight = 0.0f;
	float m_fStartWaterSpecular = 0.0f;
	float m_fEndWaterSpecular = 0.0f;
	float m_fStartWaterRoughness = 0.0f;
	float m_fEndWaterRoughness = 0.0f;
	float m_fStartGrassModulate = 1.0f;
	float m_fEndGrassModulate = 1.0f;

	Toshi::TVector3 m_vCurWindDir = Toshi::TVector3::VEC_POSZ;
	Toshi::TVector3 m_vNewWindDir = Toshi::TVector3::VEC_POSZ;
	float m_fOldWindAngle = 0.0f;
	float m_fNewWindAngle = 0.0f;
	float m_fCurWindAngle = 0.0f;
	float m_fCurWindStrength = 0.0f; // in km/h, as the other two
	float m_fOldWindStrength = 0.0f;
	float m_fNewWindStrength = 0.0f;
	float m_fWindSpeed = 50.0f; // a full wind in km/h
	Toshi::TVector3 m_vWindPosition = Toshi::TVector3::VEC_ZERO;
	float m_fWaterWindTime = 0.0f; // since the water's wind changed
	Toshi::TQuaternion m_oWindObjectFacing;

	float m_fDinoThirst = 1.0f;
	float m_fDinoFatigue = 1.0f;
	float m_fDinoRage = 1.0f;
	float m_fCleanerSpeed = 1.0f;
	float m_fHelicopterSpeed = 1.0f;
	int m_iVisitorSat = 0;
	float m_fVisitorThirst = 1.0f;
	float m_fVisitorFatigue = 1.0f;

	Toshi::TManagedPtr<AUnitProxy> m_pTornado;
	float m_fLightningX = 500.0f;
	float m_fLightningZ = 500.0f;
	float m_fTimeToNextThunder = -100000.0f; // negative: m_fThunderTimeLeft goes down to it
	float m_fLightningTimeLeft = -1.0f;
	float m_fThunderTimeLeft = -1.0f;
	float m_fLightningLength = 0.35f;
	float m_fThunderLength = 0.45f;
	float m_fTimeToDecTreeDensity = 0.0f;
	int m_iTreeDensityUpdates = 0;
	bool m_bIssuedStormWarning = false;
	bool m_bWeatherLocked = false;
	int m_iCheats = 0; // WEATHERCHEAT
	bool m_bAestheticsPaused = false;

	std::unique_ptr<ASimJPRiverGeneration> m_pLightningPoints;
	std::unique_ptr<ASimJPRiverGeneration> m_pBranchPoints;
	Toshi::TSysMesh* m_pLightningMesh = nullptr;
	Toshi::TSysMesh* m_pBranchMesh = nullptr;
	Toshi::TSysMaterial* m_pLightningMaterial = nullptr;
	Toshi::TTextureResource* m_pLightningTexture = nullptr;
	float m_fBranchTop = 3.0f;
	float m_fBranchBottom = 13.0f;
	std::unique_ptr<jpog::RainEffect> m_pRain;
	ASky* m_pSky = nullptr;
};

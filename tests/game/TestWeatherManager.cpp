// The weather for jpog_tests, which only is what the tests set. WeatherTests.cpp has the real one.
#include "game/ASky.h"
#include "game/AWeatherManager.h"
#include "game/RainEffect.h"
#include "game/TestParkManagers.h"
#include "simjpterrain/ASimJPRiverGeneration.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TEmitter;
using Toshi::TObject;
using Toshi::TTask;

JPOG_DEFINE_CLASS_WITH_VERSION(AWeatherManager, TTask, 0x10003)

float AWeatherManager::sm_fScatteringNearFarOffset = 0.0f;

AWeatherManager::AWeatherManager() : m_oWeatherChangeEmitter(this)
{
}

AWeatherManager::~AWeatherManager() = default;

bool AWeatherManager::Create()
{
	return TTask::Create();
}

bool AWeatherManager::OnUpdate(float deltaTime)
{
	return TTask::OnUpdate(deltaTime);
}

void AWeatherManager::OnDestroy()
{
}

void AWeatherManager::OnActivate()
{
}

void AWeatherManager::OnDeactivate()
{
}

AWeatherManager::WEATHERTYPE AWeatherManager::GetCurrentWeather()
{
	return jpog::test::g_eWeather;
}

void AWeatherManager::GetLightAmbientStructures(WEATHERTYPE, Toshi::TVector3& colour)
{
	colour = Toshi::TVector3(0.25f, 0.5f, 0.75f);
}

Toshi::TLString AWeatherManager::GetWeatherTypeLabel(WEATHERTYPE)
{
	return {};
}

float AWeatherManager::GetCurrentTemperature()
{
	return 20.0f;
}

int AWeatherManager::GetCurWeatherMonth()
{
	return 0;
}

AWeatherManager::WEATHERTYPE AWeatherManager::GetNextWeather()
{
	return WEATHER_TORNADO;
}

float AWeatherManager::GetNextTemperature()
{
	return 10.0f;
}

int AWeatherManager::GetNextWeatherMonth()
{
	return 1;
}

AWeatherManager::WEATHERTYPE AWeatherManager::GetNextNextWeather()
{
	return WEATHER_HEAT;
}

float AWeatherManager::GetNextNextTemperature()
{
	return 30.0f;
}

int AWeatherManager::GetNextNextWeatherMonth()
{
	return 11;
}

float AWeatherManager::GetWindMagAtPos(float, float)
{
	return jpog::test::g_fWind;
}

Toshi::TEmitter<AWeatherManager, AWeatherManager::AWeatherChangedEvent>& AWeatherManager::GetWeatherChangeEmitter()
{
	static Toshi::TEmitter<AWeatherManager, AWeatherChangedEvent> emitter(nullptr);
	return emitter;
}

const Toshi::TQuaternion& AWeatherManager::GetWindObjectFacing()
{
	return jpog::test::g_oWindFacing;
}

void AWeatherManager::CreateLightningAtPos(float x, float z)
{
	jpog::test::g_aLightning.emplace_back(x, z);
}

void AWeatherManager::CreateThunderFlash()
{
}

void AWeatherManager::SetAestheticsPaused(bool)
{
}

void AWeatherManager::SetScatteringNearFarOffset(float offset)
{
	sm_fScatteringNearFarOffset = offset;
}

void AWeatherManager::SetWeather(WEATHERTYPE weather)
{
	jpog::test::g_eWeather = weather;
}

void AWeatherManager::SetCheat(WEATHERCHEAT)
{
}

void AWeatherManager::SetWeatherProbability(WEATHERTYPE, WEATHERSEASON, signed char)
{
}

void AWeatherManager::LockCurrentWeatherType(bool)
{
}

const Toshi::TVector3& AWeatherManager::GetWindDir()
{
	return Toshi::TVector3::VEC_POSZ;
}

float AWeatherManager::GetWindStrengthAsMag()
{
	return jpog::test::g_fWind;
}

Toshi::TVector3 AWeatherManager::GetTornadoPos()
{
	return jpog::test::g_vTornado;
}

float AWeatherManager::GetCleanerSpeedModifier()
{
	return 1.0f;
}

void AWeatherManager::Render(Toshi::TPlane&, Toshi::TTerrainSection*)
{
}

void AWeatherManager::RenderSky()
{
}

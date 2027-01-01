// The environment and the ambient sounds for programs that test something else: they only remember what was asked for.
// AmbienceTests.cpp has the real ones.
#include "game/TestParkManagers.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_CLASS(AEnvironmentManager, TObject)

AEnvironmentManager::AEnvironmentManager() = default;

AEnvironmentManager::~AEnvironmentManager() = default;

void AEnvironmentManager::SetGlobalButterflyMag(float magnitude, float)
{
	jpog::test::g_fButterflies = magnitude;
}

void AEnvironmentManager::RecomputeTerrainScore(unsigned int, unsigned int)
{
}

void AEnvironmentManager::AddToTerrainScore(unsigned int, unsigned int, unsigned int, unsigned int, float)
{
}

void AEnvironmentManager::AddExcretement(AUnit*)
{
	++jpog::test::g_iExcrements;
}

void AEnvironmentManager::RemoveExcretement(AUnit*)
{
	--jpog::test::g_iExcrements;
}

JPOG_DEFINE_CLASS(AAmbientSoundManager, TObject)

AAmbientSoundManager::AAmbientSoundManager() = default;

AAmbientSoundManager::~AAmbientSoundManager() = default;

void AAmbientSoundManager::SetNewWeather(ESOUNDWEATHER weather, float)
{
	jpog::test::g_iAmbientWeather = weather;
}

void AEnvironmentManager::Render(Toshi::TTerrainSection*)
{
}

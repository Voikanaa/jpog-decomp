// The particles of buildings: SimJP.exe doesn't export these functions, so Unfinished.cpp can't have them. They need
// the particle system (AParticleSystem), which is not written yet. Compiled as Unfinished.cpp is.

#include "game/ABuildingParticles.h"
#include "game/ALensFlareGroupParticles.h"
#include "game/UnitLink.h"

#include <cstdio>
#include <cstdlib>

namespace
{

[[noreturn]] void NotWritten(const char* name)
{
	std::fprintf(stderr, "%s is not written yet\n", name);
	std::abort();
}

} // namespace

// Called when the game starts; the settings have no use without the rest.
void ABuildingParticles::LoadSettings()
{
}

ABuildingParticles::ABuildingParticles(ALocator&)
{
	NotWritten("ABuildingParticles::ABuildingParticles");
}

void ABuildingParticles::SetStartHealth(int)
{
	NotWritten("ABuildingParticles::SetStartHealth");
}

void ABuildingParticles::SetEndHealth(int)
{
	NotWritten("ABuildingParticles::SetEndHealth");
}

void ABuildingParticles::SetSettings(const Toshi::TCString&)
{
	NotWritten("ABuildingParticles::SetSettings");
}

void ABuildingParticles::SetLinkedToAestheticEffect()
{
	NotWritten("ABuildingParticles::SetLinkedToAestheticEffect");
}

void ABuildingParticles::Create(int)
{
	NotWritten("ABuildingParticles::Create");
}

void ABuildingParticles::Update(float)
{
	NotWritten("ABuildingParticles::Update");
}

void ABuildingParticles::SetHealth(int)
{
	NotWritten("ABuildingParticles::SetHealth");
}

void ABuildingParticles::SetAestheticEffectActive(bool)
{
	NotWritten("ABuildingParticles::SetAestheticEffectActive");
}

void ABuildingParticles::SetRender(bool)
{
	NotWritten("ABuildingParticles::SetRender");
}

// Buildings do without lens flares if there are none.
ALensFlareParticles* jpog::CreateLensFlares()
{
	return nullptr;
}

ALensFlareLocatorParticles* jpog::CreateLocatorLensFlares()
{
	return nullptr;
}

void jpog::StopLensFlares(ALensFlareParticles*)
{
	NotWritten("AParticleSystem::StopParticles");
}

signed char ALensFlareGroupParticles::Add(int, const Toshi::TVector3&, float)
{
	NotWritten("ALensFlareGroupParticles::Add");
}

void ALensFlareGroupParticles::Remove(int, signed char)
{
	NotWritten("ALensFlareGroupParticles::Remove");
}

// Unfinished functions that SimJP.exe doesn't export, so Unfinished.cpp can't have them. The particles need the
// particle system (AParticleSystem), which is not written yet. Compiled as Unfinished.cpp is.

#include "game/ABuildingParticles.h"
#include "game/AHatcheryComponent.h"
#include "game/ALensFlareGroupParticles.h"
#include "game/AMiniGameState.h"
#include "game/APhotoAlbum.h"
#include "game/ARopeParticles.h"
#include "game/AVisRideComponent.h"
#include "game/Ground.h"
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

ARopeParticles* jpog::CreateRope()
{
	return nullptr;
}

void jpog::StopRope(ARopeParticles*)
{
	NotWritten("AParticleSystem::StopParticles");
}

void ARopeParticles::SetRopeWidth(float)
{
	NotWritten("ARopeParticles::SetRopeWidth");
}

void ARopeParticles::ResetPoints()
{
	NotWritten("ARopeParticles::ResetPoints");
}

void ARopeParticles::AddPoint(const Toshi::TVector3&)
{
	NotWritten("ARopeParticles::AddPoint");
}

// Only for the looks.
void jpog::ShowTerraformParticles(const Toshi::TVector3&, float, bool)
{
}

void APhotoAnalyser::SetParam(const AParams&, AParams&)
{
	NotWritten("APhotoAnalyser::SetParam");
}

int AHatcheryComponent::GetSpeciesIndex() const
{
	NotWritten("AHatcheryComponent::GetSpeciesIndex");
}

int AHatcheryComponent::GetDinosaurCount() const
{
	NotWritten("AHatcheryComponent::GetDinosaurCount");
}

bool APhotoAlbum::APhoto::HasDinosaur(const Toshi::TCString&, int&)
{
	NotWritten("APhotoAlbum::APhoto::HasDinosaur");
}

void AVisRideComponent::SetAutoSpawn(bool)
{
	NotWritten("AVisRideComponent::SetAutoSpawn");
}

Toshi::TEmitter<AMiniGameState, AMiniGameState::MiniGameEvent>& AMiniGameState::GetMiniGameEvent()
{
	NotWritten("AMiniGameState::GetMiniGameEvent");
}

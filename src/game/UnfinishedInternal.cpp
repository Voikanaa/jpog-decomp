// Unfinished functions that SimJP.exe doesn't export, so Unfinished.cpp can't have them. Most effects
// of the particle system (AParticleSystem) are not written yet. Compiled as Unfinished.cpp is.

#include "game/AHatcheryComponent.h"
#include "game/ALensFlareGroupParticles.h"
#include "game/AMiniGameState.h"
#include "game/APhotoAlbum.h"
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

// Only for the looks.
void jpog::ShowTerraformParticles(const Toshi::TVector3&, float, bool)
{
}

int AHatcheryComponent::GetSpeciesIndex() const
{
	NotWritten("AHatcheryComponent::GetSpeciesIndex");
}

int AHatcheryComponent::GetDinosaurCount() const
{
	NotWritten("AHatcheryComponent::GetDinosaurCount");
}

void AVisRideComponent::SetAutoSpawn(bool)
{
	NotWritten("AVisRideComponent::SetAutoSpawn");
}

Toshi::TEmitter<AMiniGameState, AMiniGameState::MiniGameEvent>& AMiniGameState::GetMiniGameEvent()
{
	NotWritten("AMiniGameState::GetMiniGameEvent");
}

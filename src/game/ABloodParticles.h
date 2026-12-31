#pragma once

#include "game/ASplashParticles.h"

// Drops of blood (SimJP.exe; only the name is exported). The original's can also leave a mark on the ground, which
// isn't written: nothing is known to use it.
class ABloodParticles : public ASplashParticles
{
public:
	ABloodParticles();

protected:
	void FillVertices(const Particle& particle, Vertex* corners) override;
};

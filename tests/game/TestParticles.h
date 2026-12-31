#pragma once

#include "game/ASplashParticles.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace jpog::test
{

struct TestParticles
{
	std::unique_ptr<AParticles> particles;
	bool isStopped;

	const ASplashParticles& AsSplash() const { return dynamic_cast<const ASplashParticles&>(*particles); }
};

// None are created for a setting that is not here. Clear both at the end of a test.
inline std::map<std::string, AAnimParticleLibrary::AAnimParticleSetting> g_aParticleSettings;
inline std::vector<TestParticles> g_apParticles;
inline bool g_hasLensFlares = false; // whether CreateLensFlares creates any

} // namespace jpog::test

#include "game/TestParticles.h"

#include "game/AFireParticles.h"
#include "game/ALensFlareParticles.h"
#include "game/ASmokeParticles.h"
#include "game/UnitLink.h"
#include "toshi/kernel/strings/TCString.h"

using jpog::test::g_aParticleSettings;
using jpog::test::g_apParticles;
using Setting = AAnimParticleLibrary::AAnimParticleSetting;

namespace
{

template <class T> T* Create()
{
	if (g_aParticleSettings.empty())
		return nullptr;
	auto particles = std::make_unique<T>();
	T* created = particles.get();
	g_apParticles.push_back({std::move(particles), false});
	return created;
}

} // namespace

Setting* jpog::FindParticleSetting(const Toshi::TCString& name)
{
	const auto setting = g_aParticleSettings.find(name.GetString(0));
	return setting == g_aParticleSettings.end() ? nullptr : &setting->second;
}

ASplashParticles* jpog::CreateSplash(const Toshi::TVector3&, const Toshi::TVector3&, const Setting&, float)
{
	return Create<ASplashParticles>();
}

// Units do without them.
ALensFlareParticles* jpog::CreateLensFlares()
{
	if (!jpog::test::g_hasLensFlares)
		return nullptr;
	auto* created = new ALensFlareParticles();
	g_apParticles.push_back({std::unique_ptr<AParticles>(created), false});
	return created;
}

ALensFlareLocatorParticles* jpog::CreateLocatorLensFlares()
{
	return nullptr;
}

AFireParticles* jpog::CreateFire(const Toshi::TVector3&)
{
	return Create<AFireParticles>();
}

ASmokeParticles* jpog::CreateSmoke(const Toshi::TVector3&)
{
	return Create<ASmokeParticles>();
}

void jpog::StopParticles(AParticles* particles)
{
	for (jpog::test::TestParticles& test : g_apParticles)
		test.isStopped |= test.particles.get() == particles;
}

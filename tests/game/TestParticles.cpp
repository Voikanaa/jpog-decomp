#include "game/TestParticles.h"

#include "game/UnitLink.h"
#include "toshi/kernel/strings/TCString.h"

using jpog::test::g_aParticleSettings;
using jpog::test::g_apParticles;
using jpog::test::TestParticles;
using Setting = AAnimParticleLibrary::AAnimParticleSetting;

namespace
{

ASplashParticles* Create(const char* kind)
{
	if (g_aParticleSettings.empty())
		return nullptr;
	g_apParticles.push_back(std::make_unique<TestParticles>(kind));
	return g_apParticles.back().get();
}

} // namespace

Setting* jpog::FindParticleSetting(const Toshi::TCString& name)
{
	const auto setting = g_aParticleSettings.find(name.GetString(0));
	return setting == g_aParticleSettings.end() ? nullptr : &setting->second;
}

ASplashParticles* jpog::CreateSplash(const Toshi::TVector3&, const Toshi::TVector3&, const Setting&, float)
{
	return Create("splash");
}

ASplashParticles* jpog::CreateFire(const Toshi::TVector3&)
{
	return Create("fire");
}

ASplashParticles* jpog::CreateSmoke(const Toshi::TVector3&)
{
	return Create("smoke");
}

void jpog::StopParticles(ASplashParticles* particles)
{
	static_cast<TestParticles*>(particles)->m_bStopped = true;
}

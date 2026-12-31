#pragma once

#include "game/ASplashParticles.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace jpog::test
{

// Remembers how it was set up.
class TestParticles : public ASplashParticles
{
public:
	explicit TestParticles(const std::string& kind) : m_sKind(kind) {}

	void SetSetting(const AAnimParticleLibrary::AAnimParticleSetting& setting) override { m_pSetting = &setting; }
	void SetNumParticles(int count) override { m_iCount = count; }
	int GetNumParticles() const override { return m_iCount; }
	void SetMaterial(Material material) override { m_eMaterial = material; }
	void SetColours(const Toshi::TVector4&, const Toshi::TVector4&) override {}
	void SetLifeLostPerSecond(float life) override { m_fLifeLost = life; }
	void SetEmission(AAnimParticleLibrary::EmitSpeed speed, float seconds) override
	{
		m_eEmitSpeed = speed;
		m_fEmitTime = seconds;
	}
	void SetLifeLostRandom(float life) override { m_fLifeLostRandom = life; }
	void SetForceRandoms(float, float, float) override {}
	void SetOwner(AUnit* unit) override { m_pOwner = unit; }
	void SetLocator(ALocator* locator) override { m_pLocator = locator; }
	void SetLooping(bool isLooping) override { m_bLooping = isLooping; }
	void SetConstant(bool isConstant) override { m_bConstant = isConstant; }

	std::string m_sKind; // "splash", "fire" or "smoke"
	const AAnimParticleLibrary::AAnimParticleSetting* m_pSetting = nullptr;
	int m_iCount = -1;
	Material m_eMaterial = MATERIAL_SMOKE;
	float m_fLifeLost = 0.0f;
	float m_fLifeLostRandom = 0.0f;
	AAnimParticleLibrary::EmitSpeed m_eEmitSpeed = {};
	float m_fEmitTime = -1.0f;
	AUnit* m_pOwner = nullptr;
	ALocator* m_pLocator = nullptr;
	bool m_bLooping = false;
	bool m_bConstant = false;
	bool m_bStopped = false; // by the particle system
};

// None are created for a setting that is not here. Clear both at the end of a test.
inline std::map<std::string, AAnimParticleLibrary::AAnimParticleSetting> g_aParticleSettings;
inline std::vector<std::unique_ptr<TestParticles>> g_apParticles;

} // namespace jpog::test

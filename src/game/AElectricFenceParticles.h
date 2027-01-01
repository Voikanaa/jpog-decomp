#pragma once

#include "game/AParticles.h"

// Sparks along the wires of a section of an electric fence: two crossing pictures for each wire, all fences at the same
// time (SimJP.exe; only the name is exported).
class AElectricFenceParticles : public AParticles
{
public:
	AElectricFenceParticles() = default;

	void Initialize() override {}
	void Deinitialize() override;
	unsigned int GetVertsPerNumParticles(unsigned int count) override;
	unsigned int GetMinNumParticles() override;
	bool IsVisible() override;
	bool Update(float deltaTime) override;
	void Render() override;

	void SetFence(AParticleSystem::ELECTRICFENCE size, bool isAlongZ);

private:
	AParticleSystem::ELECTRICFENCE m_eSize = AParticleSystem::ELECTRICFENCE(0);
	bool m_bIsAlongZ = false;

	static bool m_bIsUpdated; // since the last was drawn
	static float m_fPhase;
	static unsigned int m_uiColour;
};

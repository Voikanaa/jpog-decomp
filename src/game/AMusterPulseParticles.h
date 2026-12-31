#pragma once

#include "game/AArrayParticles.h"

// The wave that a ranger sends out to drive dinosaurs away: a growing quarter of a ring on the ground (SimJP.exe; only
// the name is exported). The original's can also follow a locator of a unit, which nothing uses.
class AMusterPulseParticles : public AArrayParticles
{
public:
	void Initialize() override; // see Pulse
	unsigned int GetVertsPerNumParticles(unsigned int count) override;
	unsigned int GetMinNumParticles() override;
	float GetFadeFactor() override;
	bool IsVisible() override;
	bool Update(float deltaTime) override;
	void Render() override;

	// Starts it. The range is at most 40. Our name.
	void Pulse(const Toshi::TVector3& position, const Toshi::TVector3& direction, float range);

private:
	bool m_bHasStarted = false;
	Toshi::TVector3 m_vDirection;
	float m_fRange = 0.0f;
	float m_fTime = 0.0f;
	float m_fFadeFactor = 1.0f;
};

#pragma once

#include "game/AArrayParticles.h"

// Smoke that rises until it is stopped (SimJP.exe; only the name is exported).
class ASmokeParticles : public AArrayParticles
{
public:
	void Initialize() override;
	void Deinitialize() override;
	bool Update(float deltaTime) override;

	float GetRadius() const { return m_fRadius; }
	void SetRadius(float radius) { m_fRadius = radius; }

protected:
	void FillVertices(const Particle& particle, Vertex* corners) override;

private:
	float m_fRadius = 2.0f; // of the place where it starts
};

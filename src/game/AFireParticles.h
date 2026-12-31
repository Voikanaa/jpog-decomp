#pragma once

#include "game/AArrayParticles.h"
#include "toshi/kernel/math/TVector4.h"

// Fire that burns until it is stopped (SimJP.exe; only the name is exported).
class AFireParticles : public AArrayParticles
{
public:
	AFireParticles();

	void Initialize() override;
	bool Update(float deltaTime) override;

	void SetRadius(float radius) { m_fRadius = radius; }
	void SetSpeedFromSize(); // large fire rises faster
	// The alphas aren't used.
	void SetColours(const Toshi::TVector4& last, const Toshi::TVector4& first);

protected:
	void FillVertices(const Particle& particle, Vertex* corners) override;

private:
	float m_fRadius; // of the place where it starts
	float m_fRise;   // for each second
	Toshi::TVector4 m_vLastColour;
	Toshi::TVector4 m_vFirstColour;
};

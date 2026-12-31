#pragma once

#include "game/ASplashParticles.h"

// Sparks: each is stretched along the way it flies (SimJP.exe; only the name is exported).
class ASparkParticles : public ASplashParticles
{
public:
	ASparkParticles();

	void Deinitialize() override;

	// How far it reaches in front of and behind (negative) its position, and its width.
	void SetShape(float head, float tail, float width);

protected:
	void FillVertices(const Particle& particle, Vertex* corners) override;

private:
	void ResetSparks();

	float m_fHead;
	float m_fTail;
	float m_fWidth;
};

#include "game/ASparkParticles.h"

#include <cmath>

using Toshi::TVector3;

ASparkParticles::ASparkParticles()
{
	ResetSparks();
}

void ASparkParticles::Deinitialize()
{
	ASplashParticles::Deinitialize();
	ResetSparks();
}

void ASparkParticles::ResetSparks()
{
	SetShape(0.5f, -1.5f, 0.8f);
	SetLifeLostPerSecond(1.025f);
	SetRadius(0.38f);
	SetForce(11.43f);
	SetForceRandoms(3.7f, 0.0f, 0.0f);
}

void ASparkParticles::SetShape(float head, float tail, float width)
{
	m_fHead = head;
	m_fTail = tail;
	m_fWidth = width;
}

// A diamond.
void ASparkParticles::FillVertices(const Particle& particle, Vertex* corners)
{
	SetTexture(corners, FRAMES_1, 0);
	if (HasFlag(FLAG_CHANGES_COLOUR))
	{
		Toshi::TVector4 colour;
		colour.Lerp(m_vEndColour, m_vStartColour, particle.fLife);
		SetColour(corners, GetColour(colour.x, colour.y, colour.z, colour.w));
	}
	else
	{
		SetColour(corners, GetColour(m_vStartColour.x, m_vStartColour.y, m_vStartColour.z, m_vStartColour.w));
	}
	TVector3 direction = particle.vVelocity;
	direction.Normalise();
	TVector3 side = direction * (m_fWidth * 0.5f);
	side.CrossProduct(TVector3(side), TVector3::VEC_NEGY);
	TVector3 tail = direction * m_fTail;
	tail.y += std::fabs(direction.y); // shorter when it flies up
	corners[0].vPosition = direction * m_fHead + particle.vPosition;
	corners[1].vPosition = side + particle.vPosition;
	corners[2].vPosition = particle.vPosition - side;
	corners[3].vPosition = tail + particle.vPosition;
}

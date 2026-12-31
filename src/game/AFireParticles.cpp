#include "game/AFireParticles.h"

#include "game/ParkState.h"
#include "toshi/kernel/math/TRandom.h"

using Toshi::TVector3;
using Toshi::TVector4;

AFireParticles::AFireParticles()
    : m_fRadius(1.0f), m_fRise(8.0f), m_vLastColour(0.847058833f, 0.274509817f, 0.0274509806f, 0.1f),
      m_vFirstColour(0.97647059f, 0.737254918f, 0.243137255f, 0.3f)
{
	SetLifeLostPerSecond(1.2f); // until Deinitialize, after which it is 0.2
}

void AFireParticles::SetColours(const TVector4& last, const TVector4& first)
{
	m_vLastColour = last;
	m_vFirstColour = first;
}

void AFireParticles::SetSpeedFromSize()
{
	const float size = m_fEndSize + m_fStartSize;
	m_fRise = 0.4f + size;
	SetLifeLostPerSecond(size / 1.2f);
}

void AFireParticles::Initialize()
{
	Toshi::TRandom& random = jpog::GetGameRandom();
	for (int i = 0; i < m_uiNumParticles; ++i)
	{
		Particle& particle = m_aParticles[i];
		particle.vPosition = m_vPosition;
		particle.vPosition.x += random.GetFloat2() * m_fRadius;
		particle.vPosition.z += random.GetFloat2() * m_fRadius;
		particle.fLife = random.GetFloat();
	}
}

// Only those that are drawn move.
bool AFireParticles::Update(float deltaTime)
{
	Toshi::TRandom& random = jpog::GetGameRandom();
	for (int i = 0; i < m_uiNumVisible; ++i)
	{
		Particle& particle = m_aParticles[i];
		particle.fLife -= m_fLifeLostPerSecond * deltaTime;
		if (!(particle.fLife > 0.0f))
		{
			particle.fLife = 1.0f - random.GetFloat() * 0.5f;
			particle.vPosition = m_vPosition;
			particle.vPosition.x += random.GetFloat2() * m_fRadius;
			particle.vPosition.z += random.GetFloat2() * m_fRadius;
		}
		particle.vPosition.y -= deltaTime * m_fRise;
		const float alpha =
		    particle.fLife > 0.7f ? (0.3f - (1.0f - particle.fLife)) * 0.916666687f : particle.fLife * 0.25f + 0.1f;
		TVector4 colour;
		colour.Lerp(m_vLastColour, m_vFirstColour, particle.fLife);
		particle.uiColour = GetColour(colour.x, colour.y, colour.z, alpha);
	}
	return true;
}

// Gets smaller, unlike the others.
void AFireParticles::FillVertices(const Particle& particle, Vertex* corners)
{
	SetTexture(corners, FRAMES_1, 0);
	SetColour(corners, particle.uiColour);
	SetCorners(corners, particle.vPosition, m_fStartSize + (m_fEndSize - m_fStartSize) * particle.fLife);
}

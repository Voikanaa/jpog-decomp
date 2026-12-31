#include "game/ASmokeParticles.h"

#include "game/ParkState.h"
#include "toshi/kernel/math/TRandom.h"

using Toshi::TVector3;

namespace
{

constexpr float RISE = 6.0f; // for each second
constexpr float TURN = 0.5f;

} // namespace

void ASmokeParticles::Initialize()
{
	Toshi::TRandom& random = jpog::GetGameRandom();
	for (int i = 0; i < m_uiNumParticles; ++i)
	{
		Particle& particle = m_aParticles[i];
		particle.vPosition = m_vPosition;
		particle.vPosition.x += random.GetFloat2() * m_fRadius;
		particle.vPosition.z += random.GetFloat2() * m_fRadius;
		particle.vPosition.y -= random.GetFloat() * RISE * (1.0f / m_fLifeLostPerSecond);
		particle.fLife = random.GetFloat();
		particle.fTurn = random.GetFloat();
	}
}

// The other values stay.
void ASmokeParticles::Deinitialize()
{
	SetNumParticles(0);
}

bool ASmokeParticles::Update(float deltaTime)
{
	Toshi::TRandom& random = jpog::GetGameRandom();
	for (int i = 0; i < m_uiNumParticles; ++i)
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
		particle.vPosition.y -= RISE * deltaTime;
		particle.vPosition.x += random.GetFloat2() * deltaTime;
		particle.vPosition.z += random.GetFloat2() * deltaTime;
		const float grey = 0.25f * particle.fLife + 0.15f;
		const float alpha =
		    particle.fLife > 0.7f ? (0.3f - (1.0f - particle.fLife)) * 0.916666687f : 0.25f * particle.fLife + 0.1f;
		particle.uiColour = GetColour(grey, grey, grey, alpha);
		particle.fTurn += TURN * deltaTime;
		if (particle.fTurn > 1.0f)
			particle.fTurn -= 1.0f;
	}
	return true;
}

// The picture turns: each corner moves to the place of the next.
void ASmokeParticles::FillVertices(const Particle& particle, Vertex* corners)
{
	SetTexture(corners, FRAMES_1, 0);
	const float turn = particle.fTurn;
	corners[0].fV += turn;
	corners[1].fU += turn;
	corners[3].fV -= turn;
	corners[2].fU -= turn;
	SetColour(corners, particle.uiColour);
	SetCorners(corners, particle.vPosition, m_fStartSize + (1.0f - particle.fLife) * (m_fEndSize - m_fStartSize));
}

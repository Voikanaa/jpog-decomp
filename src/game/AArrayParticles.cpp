#include "game/AArrayParticles.h"

#include "toshi/kernel/math/TMath.h"

#include <algorithm>

using Toshi::TMath;

namespace
{

constexpr unsigned int BLOCK = 32;
constexpr unsigned int MAX_BLOCKS = 10;

} // namespace

AArrayParticles::AArrayParticles() : m_fLifeLostPerSecond(0.2f), m_fEndSize(10.0f), m_fStartSize(2.0f)
{
}

void AArrayParticles::Deinitialize()
{
	SetNumParticles(0);
	m_uiNumVisible = 0;
	m_fLifeLostPerSecond = 0.2f;
	m_fEndSize = 10.0f;
	m_fStartSize = 2.0f;
	m_iFrames = 0;
}

void AArrayParticles::SetNumParticles(unsigned int count)
{
	const unsigned int blocks = (count + BLOCK - 1) / BLOCK;
	if (blocks <= MAX_BLOCKS)
		m_aParticles.resize(static_cast<std::size_t>(blocks) * BLOCK);
	else
		count = static_cast<unsigned int>(m_aParticles.size());
	m_uiNumParticles = static_cast<unsigned short>(count);
	m_uiNumVisible = std::min(m_uiNumVisible, m_uiNumParticles);
}

void AArrayParticles::SetSize(float start, float end)
{
	m_fStartSize = start;
	m_fEndSize = end;
}

bool AArrayParticles::IsAnyVisible(float radius) const
{
	return std::any_of(m_aParticles.begin(), m_aParticles.begin() + m_uiNumParticles,
	                   [&](const Particle& particle) { return IsBallVisible(particle.vPosition, radius); });
}

void AArrayParticles::Render()
{
	DrawPictures(std::min(m_uiNumVisible, m_uiNumParticles),
	             [&](int index, Vertex* corners) { FillVertices(m_aParticles[index], corners); });
}

void AArrayParticles::FillVertices(const Particle& particle, Vertex* corners)
{
	int frame = 0;
	const Frames frames = GetFrame(m_iFrames, particle.fLife, frame);
	SetTexture(corners, frames, frame);
	SetColour(corners, particle.uiColour);
	SetCorners(corners, particle.vPosition, m_fStartSize + (1.0f - particle.fLife) * (m_fEndSize - m_fStartSize));
}

AArrayParticles::Frames AArrayParticles::GetFrame(int kind, float life, int& frame)
{
	const bool isAlive = life > 0.0f;
	switch (kind)
	{
	case FRAMES_3:
		frame = isAlive ? TMath::TruncToInt(life * 2.9f) : 0;
		return FRAMES_3;
	case FRAMES_4:
		frame = isAlive ? TMath::TruncToInt(life * 3.9f) : 0;
		return FRAMES_4;
	case FRAMES_16:
		frame = isAlive ? TMath::TruncToInt(life * 15.9f) : 0;
		return FRAMES_16;
	case FRAMES_49:
		frame = isAlive ? TMath::TruncToInt(std::min((1.0f - life) * 4.0f, 1.0f) * 10.0f) : 10;
		return FRAMES_49;
	default:
		return FRAMES_1;
	}
}

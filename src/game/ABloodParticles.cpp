#include "game/ABloodParticles.h"

using Toshi::TVector4;

ABloodParticles::ABloodParticles()
{
	SetLifeLostPerSecond(1.0f);
	SetColours(TVector4(0.784313738f, 0.168627456f, 0.168627456f, 0.3f), TVector4(0.56078434f, 0.0f, 0.0f, 0.0f));
}

// Always changes its colour, and doesn't fade in.
void ABloodParticles::FillVertices(const Particle& particle, Vertex* corners)
{
	SetTexture(corners, FRAMES_1, 0);
	TVector4 colour;
	colour.Lerp(m_vEndColour, m_vStartColour, particle.fLife);
	SetColour(corners, GetColour(colour.x, colour.y, colour.z, colour.w));
	SetCorners(corners, particle.vPosition, m_fStartSize + (1.0f - particle.fLife) * (m_fEndSize - m_fStartSize));
}

#include "game/AMusterPulseParticles.h"

#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TVector2.h"

#include <algorithm>
#include <cmath>

using Toshi::TMath;
using Toshi::TVector2;
using Toshi::TVector3;

namespace
{

constexpr float MAX_RANGE = 40.0f;
constexpr float SEEN_FROM = 160.0f; // so far away beyond its range
constexpr float FADE_IN_TIME = 0.1f;
constexpr float FADE_OUT_LIFE = 0.8f;
constexpr float TEXTURE_EDGE = 0.05f;

} // namespace

void AMusterPulseParticles::Initialize()
{
	SetNumParticles(2);
	SetMaterial(AParticleSystem::MATERIAL_WAVE);
	for (int i = 0; i < m_uiNumParticles; ++i)
	{
		m_aParticles[i].vPosition = m_vPosition;
		m_aParticles[i].fLife = static_cast<float>(i) * 0.7f + 1.0f;
		m_aParticles[i].uiColour = 0;
	}
	m_fTime = 0.0f;
}

unsigned int AMusterPulseParticles::GetVertsPerNumParticles(unsigned int count)
{
	return count * 4;
}

unsigned int AMusterPulseParticles::GetMinNumParticles()
{
	return m_uiNumParticles;
}

float AMusterPulseParticles::GetFadeFactor()
{
	return m_fFadeFactor;
}

bool AMusterPulseParticles::IsVisible()
{
	return true;
}

void AMusterPulseParticles::Pulse(const TVector3& position, const TVector3& direction, float range)
{
	TMath::Clip(range, 0.0f, MAX_RANGE);
	m_bHasStarted = true;
	m_fRange = range;
	SetSize(0.0f, range);
	m_vPosition = position;
	m_vDirection = direction;
	Initialize();
	m_fFadeFactor = 1.0f / ((m_fRange + SEEN_FROM) * (m_fRange + SEEN_FROM));
}

bool AMusterPulseParticles::Update(float deltaTime)
{
	m_fTime += deltaTime;
	int ended = 0;
	for (int i = 0; i < m_uiNumParticles; ++i)
	{
		Particle& wave = m_aParticles[i];
		if (wave.fLife < 0.0f)
		{
			wave.uiColour = 0;
			wave.fLife = 0.0f;
			++ended;
		}
		else
		{
			float alpha = 1.0f;
			if (m_fTime < FADE_IN_TIME)
				alpha = m_fTime / FADE_IN_TIME;
			else if (wave.fLife <= FADE_OUT_LIFE)
				alpha = wave.fLife / FADE_OUT_LIFE;
			wave.uiColour = GetColour(0.807843149f, 0.815686285f, 0.211764708f, alpha);
		}
		wave.fLife -= deltaTime;
	}
	return ended != m_uiNumParticles;
}

void AMusterPulseParticles::Render()
{
	if (!m_bHasStarted || m_uiNumParticles == 0 || m_uiNumVisible == 0)
		return;
	TVector2 direction(m_vDirection.x, m_vDirection.z);
	direction.Normalise();
	const double cosine = TVector2::DotProduct(TVector2::VEC_POSY, direction);
	const double sine = TVector2::CrossProduct(direction, TVector2::VEC_POSY);
	// The picture points between two axes.
	const float angle = TMath::HALF_PI / 2.0f + static_cast<float>(std::atan2(sine, cosine));
	const float size = (m_fEndSize - m_fStartSize) * m_fTime + m_fStartSize;
	DrawPictures(std::min(m_uiNumVisible, m_uiNumParticles),
	             [&](int index, Vertex* corners)
	             {
		             Particle& wave = m_aParticles[index];
		             wave.vPosition = m_vPosition;
		             for (int corner = 0; corner < 4; ++corner)
		             {
			             TVector3 offset(corner < 2 ? -size : 0.0f, 0.0f, corner % 2 == 0 ? 0.0f : size);
			             offset.RotateY(angle);
			             corners[corner].vPosition = wave.vPosition + offset;
			             corners[corner].fU = corner < 2 ? 1.0f - TEXTURE_EDGE : TEXTURE_EDGE;
			             corners[corner].fV = corner % 2 == 0 ? 1.0f - TEXTURE_EDGE : TEXTURE_EDGE;
		             }
		             SetColour(corners, wave.uiColour);
	             });
}

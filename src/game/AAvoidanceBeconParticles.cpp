#include "game/AAvoidanceBeconParticles.h"

#include "game/ASoundManager.h"

#include <algorithm>

using Toshi::TVector3;

namespace
{

constexpr int QUARTERS = 4; // pictures of a ring
constexpr float LIFE_BETWEEN_RINGS = 0.2f;
constexpr float FIRST_LIFE = 0.8f;
constexpr float RESTART_LIFE = -0.2f;
constexpr float VISIBLE_RADIUS = 7.0f;
constexpr int SOUND_PULSE = 0x2C6; // our name
constexpr float SOUND_PAUSE = 0.75f;

} // namespace

AAvoidanceBeconParticles::AAvoidanceBeconParticles()
    : m_uiFlags(FLAG_ACTIVE), m_bIsSplash(false), m_fSoundPause(0.0f), m_fTime(0.0f)
{
	m_fLifeLostPerSecond = 0.6f;
	SetSize(20.0f, 2.0f);
}

void AAvoidanceBeconParticles::Initialize()
{
	if (m_bIsSplash)
	{
		m_uiFlags = FLAG_ACTIVE;
		SetSize(5.0f, 0.5f);
	}
	else
	{
		SetSize(20.0f, 2.0f);
	}
	for (int i = 0; i < m_uiNumParticles; ++i)
	{
		m_aParticles[i].vPosition = m_vPosition;
		m_aParticles[i].fLife = static_cast<float>(i) * LIFE_BETWEEN_RINGS + FIRST_LIFE;
		m_aParticles[i].uiColour = 0;
	}
	m_fTime = 0.0f;
}

void AAvoidanceBeconParticles::Deinitialize()
{
	m_uiFlags &= ~FLAG_ACTIVE;
	m_bIsSplash = false;
	AArrayParticles::Deinitialize();
}

unsigned int AAvoidanceBeconParticles::GetVertsPerNumParticles(unsigned int count)
{
	return count * QUARTERS * 4;
}

unsigned int AAvoidanceBeconParticles::GetMinNumParticles()
{
	return m_uiNumParticles;
}

bool AAvoidanceBeconParticles::IsVisible()
{
	return IsBallVisible(m_vPosition, VISIBLE_RADIUS);
}

void AAvoidanceBeconParticles::StartPulsing()
{
	m_uiFlags = static_cast<unsigned char>((m_uiFlags & ~(FLAG_LAST | FLAG_END)) | FLAG_ACTIVE);
}

void AAvoidanceBeconParticles::StopPulsing()
{
	m_uiFlags |= FLAG_LAST;
}

void AAvoidanceBeconParticles::StopNow()
{
	m_uiFlags |= FLAG_LAST | FLAG_END;
}

float AAvoidanceBeconParticles::GetRingAlpha(float life) const
{
	// Quirk `beacon-fade`: appears in 0.1 s, and gets weaker in the first seconds. After that it depends on the life;
	// as in the original it jumps back at 0.7.
	if (m_fTime < 0.1f)
		return m_fTime / 0.1f;
	if (m_fTime < 0.333333343f)
		return 1.0f;
	if (m_fTime < 1.66666663f)
		return 1.0f - (m_fTime - 0.333333343f) / 1.33333325f;
	return life > 0.7f ? (0.3f - (1.0f - life)) * 0.916666687f : life * 0.25f + 0.1f;
}

bool AAvoidanceBeconParticles::Update(float deltaTime)
{
	if (!IsPulsing())
		return true;
	m_fTime += deltaTime;
	m_fSoundPause -= deltaTime;
	int ended = 0;
	for (int i = 0; i < m_uiNumParticles; ++i)
	{
		Particle& ring = m_aParticles[i];
		if ((m_uiFlags & FLAG_END) != 0)
			ring.fLife = RESTART_LIFE;
		else
			ring.fLife -= m_fLifeLostPerSecond * deltaTime;
		if (m_bIsSplash)
		{
			if (ring.fLife <= 0.0f)
				++ended;
			ring.uiColour = GetColour(1.0f, 1.0f, 1.0f, ring.fLife > 0.0f ? ring.fLife * 0.25f : 0.0f);
			continue;
		}
		if (ring.fLife <= RESTART_LIFE)
		{
			if ((m_uiFlags & FLAG_LAST) != 0)
			{
				ring.uiColour = 0;
				++ended;
				continue;
			}
			ring.fLife = 1.0f;
			if (m_fSoundPause <= 0.0f)
			{
				ASoundManager::GetInstance()->PlaySound3D(SOUND_PULSE, m_vPosition);
				m_fSoundPause = SOUND_PAUSE;
			}
		}
		ring.uiColour = GetColour(0.807843149f, 0.815686285f, 0.211764708f, GetRingAlpha(ring.fLife));
	}
	if (ended != m_uiNumParticles)
		return true;
	m_uiFlags &= ~FLAG_ACTIVE;
	return !m_bIsSplash; // a beacon's can start again
}

void AAvoidanceBeconParticles::Render()
{
	if (!IsPulsing())
		return;
	DrawPictures(std::min(m_uiNumVisible, m_uiNumParticles) * QUARTERS,
	             [&](int index, Vertex* corners)
	             {
		             const Particle& ring = m_aParticles[index / QUARTERS];
		             const int quarter = index % QUARTERS;
		             const float size = (m_fEndSize - m_fStartSize) * ring.fLife + m_fStartSize;
		             // The picture is a quarter of the ring, with the middle of the ring at its bottom left.
		             const float left = quarter % 2 == 0 ? -size : 0.0f;
		             const float back = quarter < 2 ? 0.0f : -size;
		             for (int corner = 0; corner < 4; ++corner)
		             {
			             const float x = corner < 2 ? left : left + size;
			             const float z = corner % 2 == 0 ? back : back + size;
			             corners[corner].vPosition = ring.vPosition + TVector3(x, 0.0f, z);
			             corners[corner].fU = x == 0.0f ? 0.0f : 1.0f;
			             corners[corner].fV = z == 0.0f ? 1.0f : 0.0f;
		             }
		             SetColour(corners, ring.uiColour);
	             });
}

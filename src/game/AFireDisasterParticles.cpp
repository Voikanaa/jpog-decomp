#include "game/AFireDisasterParticles.h"

#include "game/AParkManager.h"
#include "game/ATreeManager.h"
#include "game/ParkState.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"

#include <algorithm>
#include <cmath>

using Toshi::TMath;
using Toshi::TVector3;

namespace
{

constexpr int NUM_FIRES = 50;
constexpr std::size_t PARTICLES_PER_FIRE = 30;

} // namespace

AFireDisasterParticles::AFireDisasterParticles() : m_aFires(NUM_FIRES)
{
	m_fLifeLostPerSecond = 1.8f;
}

void AFireDisasterParticles::Initialize()
{
	for (Fire& fire : m_aFires)
		fire = {m_vPosition, false};
	m_aiVisible.clear();
	m_aiNew.clear();
	m_aiFireOfParticle.assign(NUM_FIRES * PARTICLES_PER_FIRE, 0);
	m_aParticles.resize(m_aiFireOfParticle.size());
	for (Particle& particle : m_aParticles)
		particle.vPosition = m_vPosition;
	m_fTime = 0.0f; // not in the original
}

void AFireDisasterParticles::Deinitialize()
{
	AArrayParticles::Deinitialize();
}

void AFireDisasterParticles::Spread(float deltaTime)
{
	constexpr float SPEED = 2.8f;
	constexpr float SEA_HEIGHT = -0.2f;
	constexpr float HEIGHT = -3.0f;
	const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	const float distance = SPEED * deltaTime;
	float angle = 0.0f;
	for (Fire& fire : m_aFires)
	{
		TVector3& position = fire.vPosition;
		const auto sine = static_cast<float>(std::sin(static_cast<double>(angle)));
		const auto cosine = static_cast<float>(std::cos(static_cast<double>(angle)));
		angle += TMath::PI * 2.0f / static_cast<float>(NUM_FIRES);
		const int x = TMath::TruncToInt(position.x);
		const int z = TMath::TruncToInt(position.z);
		const unsigned int content = terrain.GetUIFlags(x, z);
		float speed = 1.0f;
		if (content == ASimJPTerrain::s_uiWater)
			speed = 0.1f;
		else if (content == ASimJPTerrain::s_uiPaleoTree || content == ASimJPTerrain::s_uiModernTree)
		{
			AParkManager::GetTreeManager()->BurnTrees(x, z);
			speed = 2.0f;
		}
		if (position.y >= SEA_HEIGHT)
			continue;
		position.x += sine * distance * speed;
		position.z += speed * (distance * cosine);
		terrain.SafeGetHeight(position);
		position.y += HEIGHT;
	}
}

void AFireDisasterParticles::Place(unsigned int index, int fire)
{
	constexpr float RADIUS = 3.0f;
	Toshi::TRandom& random = jpog::GetGameRandom();
	m_aiFireOfParticle[index] = fire;
	TVector3& position = m_aParticles[index].vPosition;
	position = m_aFires[static_cast<std::size_t>(fire)].vPosition;
	position.x += random.GetFloat2() * RADIUS;
	position.z += random.GetFloat2() * RADIUS;
}

bool AFireDisasterParticles::Update(float deltaTime)
{
	constexpr float DURATION = 60.0f;
	constexpr float RISE = 8.0f;
	const TVector3 young(0.976470649f, 0.737254918f, 0.243137255f);
	const TVector3 old(0.847058833f, 0.274509817f, 0.0274509806f);
	m_fTime += deltaTime;
	Spread(deltaTime);
	if (m_fTime > DURATION)
		return false;
	m_uiNumParticles = static_cast<unsigned short>(m_aParticles.size());
	if (m_aiVisible.empty())
		return true;
	Toshi::TRandom& random = jpog::GetGameRandom();
	const auto getAny = [&](const std::vector<int>& fires)
	{ return fires[static_cast<std::size_t>(random.GetInt(static_cast<int>(fires.size())))]; };
	for (unsigned int i = 0; i < m_uiNumParticles; ++i)
	{
		Particle& particle = m_aParticles[i];
		particle.fLife -= m_fLifeLostPerSecond * deltaTime;
		if (!m_aFires[static_cast<std::size_t>(m_aiFireOfParticle[i])].bIsVisible)
		{
			if (m_aiNew.empty())
				particle.fLife = -1.0f;
			else
				Place(i, getAny(m_aiNew));
		}
		if (!(particle.fLife > 0.0f))
		{
			particle.fLife = 1.0f - random.GetFloat() * 0.5f;
			Place(i, getAny(m_aiVisible));
		}
		particle.vPosition.y -= RISE * deltaTime;
		const float life = particle.fLife;
		const float alpha = life > 0.7f ? (0.3f - (1.0f - life)) * 0.916666687f : life * 0.25f + 0.1f;
		TVector3 colour;
		colour.Lerp(young, old, life);
		particle.uiColour = GetColour(colour.x, colour.y, colour.z, alpha);
	}
	return true;
}

void AFireDisasterParticles::Render()
{
	constexpr std::size_t MAX_NEW = 20;
	if (m_uiNumVisible == 0)
		return;
	m_aiVisible.clear();
	m_aiNew.clear();
	for (int i = 0; i < NUM_FIRES; ++i)
	{
		Fire& fire = m_aFires[static_cast<std::size_t>(i)];
		const bool wasVisible = fire.bIsVisible;
		fire.bIsVisible = IsBallVisible(fire.vPosition, 4.0f);
		if (!fire.bIsVisible)
			continue;
		m_aiVisible.push_back(i);
		if (!wasVisible && m_aiNew.size() < MAX_NEW)
			m_aiNew.push_back(i);
	}
	if (m_aiVisible.empty())
		return;
	DrawPictures(std::min<int>(m_uiNumVisible, static_cast<int>(m_aParticles.size())),
	             [&](int index, Vertex* corners)
	             {
		             const Particle& particle = m_aParticles[static_cast<std::size_t>(index)];
		             SetTexture(corners, FRAMES_1, 0);
		             TurnTextureOver(corners);
		             SetColour(corners, particle.uiColour);
		             // They get smaller, unlike the others.
		             SetCorners(corners, particle.vPosition,
		                        m_fStartSize + (m_fEndSize - m_fStartSize) * particle.fLife);
	             });
}

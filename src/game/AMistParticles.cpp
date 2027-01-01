#include "game/AMistParticles.h"

#include "game/AParkManager.h"
#include "game/AWeatherManager.h"
#include "game/ParkState.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/terrain/THeightField.h"

using Toshi::TMath;
using Toshi::TVector3;

AMistParticles::AMistParticles() : m_vDirection(TVector3::VEC_NEGY)
{
	m_fLifeLostPerSecond = 1.0f / 120.0f;
	SetRadius(0.1f);
	m_vPosition = TVector3::VEC_ZERO;
}

void AMistParticles::Initialize()
{
	Toshi::TRandom& random = jpog::GetGameRandom();
	for (unsigned int i = 0; i < m_uiNumParticles; ++i)
	{
		Particle& particle = m_aParticles[i];
		particle.vPosition = m_vPosition;
		particle.vPosition.x += random.GetFloat2() * GetRadius();
		particle.vPosition.z += random.GetFloat2() * GetRadius();
		particle.fLife = 1.0f;
		particle.fTurn = random.GetFloat();
		particle.uiColour = 0;
		m_abHasStarted[i] = false;
	}
	m_uiNumStarted = 0;
	m_fTime = 0.0f;
	m_iNumAlive = m_uiNumParticles;
	if (m_uiNumParticles > 0)
		Start(0);
}

void AMistParticles::SetNumParticles(unsigned int count)
{
	ASmokeParticles::SetNumParticles(count);
	m_abHasStarted.resize(m_aParticles.size());
}

bool AMistParticles::IsVisible()
{
	return IsAnyVisible(7.0f);
}

void AMistParticles::SetMistColour(float red, float green, float blue)
{
	m_fRed = red;
	m_fGreen = green;
	m_fBlue = blue;
}

void AMistParticles::Start(unsigned int index)
{
	constexpr float SPEED = 1.266f;
	constexpr float SPREAD = 0.1f;
	Toshi::TRandom& random = jpog::GetGameRandom();
	TVector3& velocity = m_aParticles[index].vVelocity;
	velocity = m_vDirection * SPEED;
	m_abHasStarted[index] = true;
	velocity.x += random.GetFloat2() * SPREAD;
	velocity.z += random.GetFloat2() * SPREAD;
}

void AMistParticles::Move(Particle& particle, float deltaTime, const TVector3& step) const
{
	constexpr float SPEED = 2.9241f; // over the ground
	constexpr float HEIGHT = 1.3925f;
	constexpr float FALL = 0.3f;
	TVector3& position = particle.vPosition;
	position.x += particle.vVelocity.x * deltaTime * SPEED;
	position.z += particle.vVelocity.z * deltaTime * SPEED;
	position.y += particle.vVelocity.y * deltaTime;
	const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	terrain.ClampPositionToTerrain(position);
	const float ground = -terrain.GetHeightField()->GetHeight(position.x, position.z);
	if (HEIGHT + position.y > ground)
		position.y = ground - HEIGHT;
	if (particle.vVelocity.y < FALL)
		particle.vVelocity.y += deltaTime * FALL;
	position.x += step.x;
	position.z += step.z;
}

float AMistParticles::GetAlpha(float life) const
{
	const float alpha = life > 0.95f ? (1.0f - life) * 20.0f * 0.5f : (life + 0.3f) * 0.5f;
	return alpha * m_fAlpha;
}

bool AMistParticles::Update(float deltaTime)
{
	constexpr float WIND = 0.759f;
	constexpr float START_TIME = 1.443f; // from one to the next
	if (m_iNumAlive <= 0)
		return false;
	const float wind = AParkManager::GetWeatherManager()->GetWindStrengthAsMag() * WIND;
	TVector3 step(0.0f, 0.0f, 0.0f);
	if (wind >= TMath::FLOATEPSILON)
	{
		const TVector3& direction = AParkManager::GetWeatherManager()->GetWindDir();
		step = TVector3(deltaTime * direction.x * wind, 0.0f, deltaTime * direction.z * wind);
	}
	m_fTime = deltaTime + m_fTime;
	if (m_fTime > START_TIME)
	{
		m_fTime = 0.0f;
		if (m_uiNumStarted < m_uiNumParticles)
			Start(m_uiNumStarted++);
	}
	for (unsigned int i = 0; i < m_uiNumStarted; ++i)
	{
		Particle& particle = m_aParticles[i];
		if (!(particle.fLife > 0.0f) && m_abHasStarted[i])
		{
			--m_iNumAlive;
			m_abHasStarted[i] = false;
		}
		if (!m_abHasStarted[i])
		{
			particle.uiColour = 0;
			continue;
		}
		particle.fLife -= deltaTime * m_fLifeLostPerSecond;
		Move(particle, deltaTime, step);
		const float light = particle.fLife * 0.25f + 0.5f;
		particle.uiColour = GetColour(m_fRed * light, m_fGreen * light, m_fBlue * light, GetAlpha(particle.fLife));
	}
	return true;
}

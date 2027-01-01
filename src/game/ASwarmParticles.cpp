#include "game/ASwarmParticles.h"

#include "game/ParkState.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"

#include <algorithm>
#include <cmath>

using Toshi::TMath;
using Toshi::TVector3;

ASwarmParticles::ASwarmParticles()
    : m_fMinSpeed(0.4f), m_fMaxSpeed(1.4f), m_fSpeedUp(0.1f), m_fSlowDown(0.2f), m_fTurnSpeed(0.45f), m_fHeight(-7.0f),
      m_fHeightRange(0.0f), m_fVelocityRange(3.0f), m_fFallRange(1.0f), m_fMinFall(0.0f), m_fTime(0.0f),
      m_fStartRadius(10.0f), m_fRadius(10.0f), m_vDirection(TVector3::VEC_NEGZ * 2.0f)
{
}

void ASwarmParticles::Initialize()
{
	Place(0, m_uiNumParticles);
	m_fTime = 0.0f;
}

void ASwarmParticles::Deinitialize()
{
	SetNumParticles(0);
}

void ASwarmParticles::SetNumParticles(unsigned int count)
{
	const unsigned int oldCount = m_uiNumParticles;
	AArrayParticles::SetNumParticles(count);
	Place(oldCount, m_uiNumParticles);
}

void ASwarmParticles::SetHeight(float height, float range)
{
	m_fHeight = height;
	m_fHeightRange = range;
}

void ASwarmParticles::Place(unsigned int first, unsigned int end)
{
	Toshi::TRandom& random = jpog::GetGameRandom();
	for (unsigned int i = first; i < end; ++i)
	{
		Particle& particle = m_aParticles[i];
		particle.vPosition = m_vPosition;
		particle.vPosition.y = random.GetFloat2() * m_fHeightRange + m_fHeight;
		particle.vPosition.x += random.GetFloat2() * m_fStartRadius;
		particle.vPosition.z += random.GetFloat2() * m_fStartRadius;
		particle.fLife = random.GetFloat();
		particle.vVelocity = m_vDirection;
		particle.vVelocity.x += random.GetFloat2() * m_fVelocityRange;
		particle.vVelocity.y -= random.GetFloat() * m_fFallRange + m_fMinFall;
		particle.vVelocity.z += random.GetFloat2() * m_fVelocityRange;
	}
}

bool ASwarmParticles::IsVisible()
{
	return IsBallVisible(m_vPosition, m_fRadius + 1.5f);
}

bool ASwarmParticles::Update(float deltaTime)
{
	Toshi::TRandom& random = jpog::GetGameRandom();
	m_fTime += deltaTime;
	for (unsigned int i = 0; i < m_uiNumVisible; ++i)
	{
		TVector3& position = m_aParticles[i].vPosition;
		TVector3& velocity = m_aParticles[i].vVelocity;
		position.Add(velocity * deltaTime);
		const double wave = std::sin(static_cast<double>(static_cast<float>(i) * m_fTime * 0.01f));
		position.y = static_cast<float>(wave) * 4.5f - 6.0f + m_vPosition.y;
		if (random.GetInt(m_uiNumParticles) == static_cast<int>(i))
			velocity.RotateY((random.GetFloat() * 0.1f + 0.1f) * TMath::PI);

		// The speeds change a bit each time, but only if both directions are slow or fast.
		if (IsFarAway(position, m_fRadius))
		{
			TurnBack(position, velocity, i, TMath::PI * deltaTime * m_fTurnSpeed);
			if (TMath::Abs(velocity.x) < m_fMinSpeed && TMath::Abs(velocity.z) < m_fMinSpeed)
			{
				velocity.x += m_fSpeedUp * deltaTime * velocity.x;
				velocity.z += m_fSpeedUp * deltaTime * velocity.z;
			}
		}
		else if (TMath::Abs(velocity.x) > m_fMaxSpeed && TMath::Abs(velocity.z) > m_fMaxSpeed)
		{
			velocity.x -= m_fSlowDown * deltaTime * velocity.x;
			velocity.z -= m_fSlowDown * deltaTime * velocity.z;
		}
	}
	return true;
}

void ASwarmParticles::Render()
{
	DrawPictures(std::min(m_uiNumVisible, m_uiNumParticles),
	             [&](int index, Vertex* corners)
	             {
		             SetTexture(corners, static_cast<Frames>(m_iFrames), 0);
		             SetColour(corners, GetColour(0.0f, 0.0f, 0.0f, 1.0f));
		             SetCorners(corners, m_aParticles[index].vPosition, m_fStartSize);
	             });
}

bool ASwarmParticles::IsFarAway(const TVector3& position, float radius) const
{
	TVector3 distance = position;
	distance.Subtract(m_vPosition);
	const float limit = radius * 1.5f;
	return limit * limit < distance.MagnitudeSq();
}

void ASwarmParticles::TurnBack(const TVector3& position, TVector3& velocity, unsigned int index, float angle) const
{
	const auto leaves = [](float place, float centre, float speed)
	{ return (place < centre && speed < 0.0f) || (place > centre && speed > 0.0f); };
	if (leaves(position.x, m_vPosition.x, velocity.x) || leaves(position.z, m_vPosition.z, velocity.z))
		velocity.RotateY(index % 2 != 0 ? angle : -angle);
}

bool ASwarmParticles::IsAnyVisible(float radius) const
{
	return std::any_of(m_aParticles.begin(), m_aParticles.begin() + m_uiNumParticles,
	                   [&](const Particle& particle) { return IsBallVisible(particle.vPosition, radius); });
}

void ASwarmParticles::Accelerate(TVector3& velocity, float factor)
{
	constexpr float SLOW = 5.0f;
	constexpr float FAST = 15.0f;
	if (TMath::Abs(velocity.x) < SLOW)
	{
		velocity.x *= factor;
		if (TMath::Abs(velocity.z) < FAST)
			velocity.z *= factor;
	}
	else if (TMath::Abs(velocity.z) < SLOW)
	{
		velocity.z *= factor;
		if (TMath::Abs(velocity.x) < FAST)
			velocity.x *= factor;
	}
}

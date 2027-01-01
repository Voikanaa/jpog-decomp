#include "game/AFishParticles.h"

#include "game/AAnimatableObject.h"
#include "game/AModel.h"
#include "game/AParkManager.h"
#include "game/ParkState.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/terrain/THeightField.h"

#include <algorithm>

using Toshi::TMath;
using Toshi::TVector3;

namespace
{

constexpr float RADIUS = 8.0f;
constexpr float DEPTH = 0.7f;
constexpr float MIN_DEPTH = 0.2f;
constexpr float SPEED = 4.6f;

} // namespace

AFishParticles::AFishParticles()
{
	m_eMesh = AParticleSystem::MESH_FISH;
}

void AFishParticles::Initialize()
{
	if (m_eMesh == AParticleSystem::MESH_FISH)
		PlaceFish(0, m_uiNumParticles);
	m_uiNumVisible = 0;
}

void AFishParticles::SetNumParticles(unsigned int count)
{
	const unsigned int oldCount = m_uiNumParticles;
	AFlyingModelParticles::SetNumParticles(count);
	PlaceFish(oldCount, m_uiNumParticles);
}

void AFishParticles::PlaceFish(unsigned int first, unsigned int end)
{
	Toshi::TRandom& random = jpog::GetGameRandom();
	for (unsigned int i = first; i < end; ++i)
	{
		Particle& particle = m_aParticles[i];
		particle.vPosition = m_vPosition;
		particle.vPosition.y = std::max(random.GetFloat2() + DEPTH, MIN_DEPTH);
		particle.vPosition.x += random.GetFloat2() * RADIUS;
		particle.vPosition.z += random.GetFloat2() * RADIUS;
		particle.fLife = random.GetFloat();
		particle.vVelocity.x = random.GetFloat2() * SPEED;
		particle.vVelocity.z = random.GetFloat2() * SPEED;
	}
}

bool AFishParticles::IsVisible()
{
	return IsBallVisible(m_vPosition, RADIUS + 3.0f);
}

bool AFishParticles::Update(float deltaTime)
{
	constexpr float TOP = 0.25f; // under the water
	constexpr float BOTTOM = 0.1f;
	constexpr float TURN_SPEED = 0.45f;
	constexpr float MIN_SPEED = 0.4f;
	constexpr float MAX_SPEED = 2.7f;
	Toshi::TRandom& random = jpog::GetGameRandom();
	if (m_uiNumVisible > m_oModels.Count())
		TakeModels();
	Model* model = m_oModels.Begin();
	for (unsigned int i = 0; i < m_uiNumVisible; ++i)
	{
		TVector3& position = m_aParticles[i].vPosition;
		TVector3& velocity = m_aParticles[i].vVelocity;
		position.Add(velocity * deltaTime);
		const auto x = static_cast<unsigned int>(static_cast<int>(position.x));
		const auto z = static_cast<unsigned int>(static_cast<int>(position.z));
		const float ground = -AParkManager::GetTerrain()->GetHeightField()->GetHeight(x, z) - BOTTOM;
		if (position.y < TOP)
		{
			position.y = TOP;
			if (position.y > ground) // the water isn't deep enough here
			{
				float& speed = velocity.x > velocity.z ? velocity.x : velocity.z;
				speed = -speed;
			}
		}
		position.y = std::min(position.y, ground);

		// Counts the time until the next turn in a value of the model that it doesn't use.
		AModelInstanceData* instance = model != m_oModels.End() ? model->m_pObject->GetModelInstance() : nullptr;
		if (instance != nullptr)
		{
			if (instance->m_fSeekSpeed < 0.0f && random.GetInt(m_uiNumParticles) == static_cast<int>(i))
			{
				const float angle = random.GetFloat2() * 0.3f * TMath::PI;
				instance->m_fSeekSpeed = random.GetFloat() * 3.0f;
				velocity.RotateY(angle);
			}
			instance->m_fSeekSpeed -= deltaTime;
		}

		if (IsFarAway(position, RADIUS))
			TurnBack(position, velocity, i, TMath::PI * deltaTime * TURN_SPEED);
		if (TMath::Abs(velocity.x) < MIN_SPEED && TMath::Abs(velocity.z) < MIN_SPEED)
		{
			const float part = deltaTime * 0.2f;
			velocity.x += velocity.x * part;
			velocity.z += velocity.z * part;
		}
		else if (TMath::Abs(velocity.x) > MAX_SPEED && TMath::Abs(velocity.z) > MAX_SPEED)
		{
			const float part = deltaTime * 0.4f;
			velocity.x -= velocity.x * part;
			velocity.z -= velocity.z * part;
		}
		model = MoveModel(model, deltaTime, m_aParticles[i], velocity);
	}
	return true;
}

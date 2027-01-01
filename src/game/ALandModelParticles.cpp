#include "game/ALandModelParticles.h"

#include "game/AAnimatableObject.h"
#include "game/AParkManager.h"
#include "game/ARoadPoint.h"
#include "game/ParkState.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"

#include <cmath>

using Toshi::TVector3;

ALandModelParticles::ALandModelParticles() : m_pRoad(nullptr), m_iRoadX(0), m_iRoadZ(0), m_bIsSeen(false)
{
	m_eMesh = AParticleSystem::MESH_OBJECT_01;
}

void ALandModelParticles::SetRoad(const ARoadPoint* road)
{
	m_pRoad = road;
	m_iRoadX = road->GetPosition().m_sX;
	m_iRoadZ = road->GetPosition().m_sZ;
}

bool ALandModelParticles::IsOnRoad() const
{
	return AParkManager::GetTerrain()->IsRoad(static_cast<unsigned int>(m_iRoadX), static_cast<unsigned int>(m_iRoadZ));
}

void ALandModelParticles::Initialize()
{
	FreeModels();
	m_bIsSeen = true;
	m_fTime = 0.0f;
	m_uiNumVisible = m_uiNumParticles;
	TakeModels();
	if (m_pRoad == nullptr)
		return;
	if (!IsOnRoad())
	{
		m_pRoad = nullptr;
		return;
	}
	m_vPosition = TVector3(static_cast<float>(m_iRoadX), 0.0f, static_cast<float>(m_iRoadZ));
	if (!m_pRoad->IsIntersection())
		PlaceRats();
}

void ALandModelParticles::PlaceRats()
{
	constexpr float DISTANCE = 4.0f;
	Toshi::TRandom& random = jpog::GetGameRandom();
	// The original's list of directions isn't const.
	auto& road = const_cast<ARoadPoint&>(*m_pRoad);
	const bool isPosX = road.DoesConnectionExist(ARoadPoint::CONNECTION_POS_X);
	const bool isNegX = road.DoesConnectionExist(ARoadPoint::CONNECTION_NEG_X);
	const bool isPosZ = road.DoesConnectionExist(ARoadPoint::CONNECTION_POS_Z);
	const bool isNegZ = road.DoesConnectionExist(ARoadPoint::CONNECTION_NEG_Z);
	const float diagonal = std::sqrt(2.0f);
	TVector3 along(0.0f, 0.0f, 0.0f); // the road
	TVector3 velocity(0.0f, 0.0f, 0.0f);
	TVector3 start = m_vPosition;
	const float side = random.GetInt(2) == 0 ? 1.0f : -1.0f;
	if (isPosZ && isNegZ)
	{
		along.z = 1.0f;
		velocity.x = side;
		start.x -= side * DISTANCE;
	}
	else if (isNegX && isPosX)
	{
		along.x = 1.0f;
		velocity.z = side;
		start.z -= side * DISTANCE;
	}
	else if (isNegX && (isNegZ || isPosZ))
	{
		along = TVector3(diagonal, 0.0f, -diagonal);
		velocity = TVector3(side * diagonal, 0.0f, side * diagonal);
		start.x -= side * DISTANCE;
		start.z -= side * DISTANCE;
	}
	else
	{
		along = TVector3(diagonal, 0.0f, diagonal);
		velocity = TVector3(side * diagonal, 0.0f, -side * diagonal);
		// Quirk `land-model-side`: the original starts at the same side for both directions.
		start.x -= DISTANCE;
		start.z += DISTANCE;
	}

	Model* model = m_oModels.Begin();
	for (unsigned int i = 0; i < m_uiNumParticles; ++i)
	{
		Particle& particle = m_aParticles[i];
		particle.vPosition = start;
		particle.vPosition.Add(along * (random.GetFloat2() * DISTANCE));
		particle.vVelocity = velocity;
		particle.vVelocity.RotateY(random.GetFloat2() * 0.7f);
		particle.vVelocity.Multiply(random.GetFloat() * 6.0f);
		if (model != m_oModels.End())
		{
			model->m_pObject->SetTranslateDirect(particle.vPosition);
			model = model->Next();
		}
	}
}

void ALandModelParticles::Deinitialize()
{
	AFlyingModelParticles::Deinitialize();
	m_pRoad = nullptr;
}

unsigned int ALandModelParticles::GetMinNumParticles()
{
	return m_uiNumParticles;
}

bool ALandModelParticles::IsVisible()
{
	return m_bIsSeen;
}

bool ALandModelParticles::Update(float deltaTime)
{
	constexpr float WATER = -0.5f;
	constexpr float ROAD_HEIGHT = 2.0f; // above the ground, so that they don't turn
	constexpr float MIN_TIME = 1.0f;
	ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	m_fTime += deltaTime;
	if (m_uiNumVisible > m_oModels.Count())
		TakeModels();
	const bool isCrossing = m_pRoad != nullptr;
	if (isCrossing && !IsOnRoad())
	{
		m_pRoad = nullptr;
		return false;
	}
	bool isAnyOnRoad = m_fTime < MIN_TIME;
	Model* model = m_oModels.Begin();
	for (unsigned int i = 0; i < m_uiNumParticles; ++i)
	{
		TVector3& position = m_aParticles[i].vPosition;
		TVector3& velocity = m_aParticles[i].vVelocity;
		position.Add(velocity * deltaTime);
		terrain.SafeGetHeight(position);
		if (isCrossing)
			position.y -= ROAD_HEIGHT;
		if (position.y > WATER)
			velocity.RotateY(deltaTime);
		Accelerate(velocity, isCrossing ? 2.0f : 1.2f);
		if (isCrossing && !isAnyOnRoad)
			isAnyOnRoad = terrain.IsRoad(static_cast<unsigned int>(static_cast<int>(position.x)),
			                             static_cast<unsigned int>(static_cast<int>(position.z)));
		model = MoveModel(model, deltaTime, m_aParticles[i], velocity);
	}
	if (isCrossing)
		return isAnyOnRoad;
	m_bIsSeen = IsAnyVisible(2.5f);
	return m_bIsSeen;
}

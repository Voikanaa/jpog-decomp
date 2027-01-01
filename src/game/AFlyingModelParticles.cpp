#include "game/AFlyingModelParticles.h"

#include "game/AAnimatableObject.h"
#include "game/AAnimationRef.h"
#include "game/AAnimationStates.h"
#include "game/ASoundManager.h"
#include "game/ParkState.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"

using Toshi::TMath;
using Toshi::TVector3;

AFlyingModelParticles::AFlyingModelParticles()
    : m_eMesh(AParticleSystem::MESH_BIRD), m_bIsFlock(false), m_bIsSeen(false), m_fAcceleration(1.2f)
{
}

AFlyingModelParticles::~AFlyingModelParticles() = default;

void AFlyingModelParticles::Initialize()
{
	constexpr int SOUND_BIRDS = 0x2C7; // our name
	FreeModels();
	m_bIsSeen = true;
	m_fTime = 0.0f;
	SetFarDistance(110.0f);
	if (m_eMesh == AParticleSystem::MESH_BIRD)
	{
		if (ASoundManager* sounds = ASoundManager::GetInstance())
			sounds->PlaySound(SOUND_BIRDS);
		if (m_bIsFlock)
			PlaceFlock();
		else
		{
			m_fAcceleration = 1.2f;
			m_fRadius = 10.0f;
			m_fStartRadius = 10.0f;
			m_fHeight = m_vPosition.y;
			m_fHeightRange = 1.0f;
			m_fVelocityRange = 3.0f;
			m_fFallRange = 2.0f;
			m_fMinFall = 3.0f;
			ASwarmParticles::Initialize();
		}
	}
	m_uiNumVisible = 0;
}

void AFlyingModelParticles::PlaceFlock()
{
	constexpr float ROW_LENGTH = 1.5f;
	constexpr float ROW_WIDTH = 0.6f;
	constexpr float HEIGHT = -30.0f;
	Toshi::TRandom& random = jpog::GetGameRandom();
	TVector3 side = m_vDirection;
	side.RotateY(TMath::HALF_PI);
	m_fAcceleration = 1.07f;
	int row = 0;
	bool isOtherSide = false;
	for (unsigned int i = 0; i < m_uiNumParticles; ++i)
	{
		Particle& particle = m_aParticles[i];
		TVector3& position = particle.vPosition;
		position = m_vPosition - m_vDirection * (static_cast<float>(row) * ROW_LENGTH);
		position.y = HEIGHT;
		const TVector3 offset = side * static_cast<float>(row) * ROW_WIDTH;
		if (isOtherSide)
			position.Add(offset);
		else
			position.Subtract(offset);
		position.x += random.GetFloat2();
		position.y += random.GetFloat2() * 0.5f;
		position.z += random.GetFloat2();
		particle.fLife = random.GetFloat();
		particle.vVelocity = m_vDirection * 1.275f;
		const bool isRowFull = isOtherSide || row == 0; // the first one has one bird
		if (isRowFull)
			++row;
		isOtherSide = !isRowFull;
	}
}

void AFlyingModelParticles::Deinitialize()
{
	ASwarmParticles::Deinitialize();
	FreeModels();
	m_bIsFlock = false;
}

unsigned int AFlyingModelParticles::GetVertsPerNumParticles(unsigned int)
{
	return 0;
}

AFlyingModelParticles::MESH AFlyingModelParticles::GetMeshType()
{
	return m_eMesh;
}

unsigned int AFlyingModelParticles::GetMinNumParticles()
{
	return m_eMesh == AParticleSystem::MESH_BIRD ? m_uiNumParticles : 0;
}

void AFlyingModelParticles::SetNumVisibleParticles(unsigned int count)
{
	if (count == m_uiNumVisible)
		return;
	m_uiNumVisible = static_cast<unsigned short>(count);
	if (m_bIsFlock)
		return; // the next update takes more
	while (static_cast<int>(count) < m_oModels.Count())
	{
		Model* model = m_oModels.Last();
		m_oModels.Remove(model);
		AParticleSystem::GetInstance()->FreeExclusiveAnimatableMesh(model);
	}
	TakeModels();
}

float AFlyingModelParticles::GetFadeFactor()
{
	return m_fFadeFactor;
}

bool AFlyingModelParticles::IsVisible()
{
	return m_eMesh == AParticleSystem::MESH_BIRD && m_bIsSeen;
}

void AFlyingModelParticles::TakeModels()
{
	using Ref = AAnimationRef;
	while (m_oModels.Count() < m_uiNumVisible)
	{
		Model* model = AParticleSystem::GetInstance()->GetExclusiveAnimatableMesh(m_eMesh);
		if (model == nullptr)
			break;
		m_oModels.InsertTail(model);
		// Birds don't all flap at the same time.
		const float speed = m_eMesh == AParticleSystem::MESH_OBJECT_01
		                        ? Ref::DEFAULT_ANIM_SPEED
		                        : jpog::GetGameRandom().GetFloat2() * 0.2f + 1.0f;
		model->m_pObject->PlayAnimExplicit(OBJECT_ANIM_SPCL, "fly_lp", Ref::DEFAULT_ANIM_WEIGHT, speed, -1.0f,
		                                   Ref::DEFAULT_NOTIFY_MODE, Ref::DEFAULT_ANIM_PRIORITY,
		                                   Ref::DEFAULT_ANIM_BLENDIN_DURATION, Ref::DEFAULT_ANIM_BLENDOUT_DURATION,
		                                   Ref::DEFAULT_ANIM_START, Ref::DEFAULT_ANIM_END);
	}
	m_uiNumVisible = static_cast<unsigned short>(m_oModels.Count());
}

void AFlyingModelParticles::FreeModels()
{
	AParticleSystem::GetInstance()->FreeExclusiveAnimatableMeshList(m_oModels);
}

AFlyingModelParticles::Model* AFlyingModelParticles::MoveModel(Model* model, float deltaTime, const Particle& particle,
                                                               const TVector3& direction)
{
	if (model == m_oModels.End())
		return model;
	model->m_pObject->Update(deltaTime, nullptr, particle.vPosition, direction, 1.0f, 1.0f, 0.001f, 2.0f);
	return model->Next();
}

void AFlyingModelParticles::Circle(float deltaTime)
{
	constexpr float MIN_RADIUS = 10.0f;
	constexpr float MAX_RADIUS = 30.0f;
	constexpr float SPEED = 6.0f;
	Model* model = m_oModels.Begin();
	for (unsigned int i = 0; i < m_uiNumParticles; ++i)
	{
		Particle& particle = m_aParticles[i];
		const auto group = static_cast<float>(i % 8);
		TVector3 inwards = m_vPosition;
		inwards.Subtract(particle.vPosition);
		inwards.RotateY(group * (TMath::PI / 5.0f) * deltaTime);
		const float distance = inwards.Magnitude();
		inwards.Divide(distance);
		particle.vVelocity.CrossProduct(inwards, TVector3::VEC_NEGY);
		particle.vVelocity.y = 0.0f;
		particle.vPosition.Add(particle.vVelocity * ((group / 16.0f + SPEED) * deltaTime));
		if (distance > MAX_RADIUS)
			particle.vPosition.Add(inwards * (SPEED * deltaTime));
		else if (distance < MIN_RADIUS)
			particle.vPosition.Subtract(inwards * (SPEED * deltaTime));
		model = MoveModel(model, deltaTime, particle, particle.vVelocity);
	}
}

bool AFlyingModelParticles::Update(float deltaTime)
{
	m_fTime += deltaTime;
	if (m_uiNumVisible > m_oModels.Count())
		TakeModels();
	if (m_eMesh != AParticleSystem::MESH_BIRD)
		return false;
	if (m_bIsCircling)
	{
		Circle(deltaTime);
		return true;
	}
	const bool isSeen = FlyAway(deltaTime);
	if (!isSeen)
		FreeModels();
	return isSeen;
}

bool AFlyingModelParticles::FlyAway(float deltaTime)
{
	constexpr float MIN_TIME = 5.0f;
	Model* model = m_oModels.Begin();
	for (unsigned int i = 0; i < m_uiNumParticles; ++i)
	{
		Particle& particle = m_aParticles[i];
		particle.vPosition.Add(particle.vVelocity * deltaTime);
		Accelerate(particle.vVelocity, m_fAcceleration);
		TVector3 direction = particle.vVelocity;
		direction.Normalise();
		model = MoveModel(model, deltaTime, particle, direction);
	}
	if (m_uiNumParticles > 0)
		m_vPosition = m_aParticles[0].vPosition;
	if (m_fTime < MIN_TIME)
		return true;
	m_bIsSeen = IsAnyVisible(1.0f);
	return m_bIsSeen;
}

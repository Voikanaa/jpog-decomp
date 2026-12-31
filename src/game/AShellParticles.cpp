#include "game/AShellParticles.h"

#include "game/AAnimatableObject.h"
#include "game/AParkManager.h"
#include "game/ParkState.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/kernel/math/TVector2.h"

using Toshi::TVector3;

namespace
{

constexpr float GRAVITY = 9.8f;
constexpr float TURN = 0.7f; // for each update
constexpr float RANDOM_FORCE = 0.125f;

} // namespace

float AShellParticles::m_fWeight = 0.1f;

AShellParticles::AShellParticles()
    : m_eMesh(AParticleSystem::MESH_GUNSHELL), m_fAngle(0.0f), m_fEjectionForce(0.1f * 5.5f)
{
}

AShellParticles::~AShellParticles() = default;

void AShellParticles::Initialize()
{
	const auto random = static_cast<float>((static_cast<double>(jpog::GetGameRandom().GetFloat()) - 1.0) *
	                                       static_cast<double>(RANDOM_FORCE));
	m_fAngle += random;
	m_vForceDirection.x += random;
	m_vForceDirection.z += random;
	m_vForceDirection.y += random;
	m_vVelocity = m_vForceDirection * m_fEjectionForce;
	m_vShellPosition = m_vPosition;
	Toshi::TVector2 side;
	side.SetXZFromVector3(m_vVelocity);
	side.SetPerpendicular();
	m_vSpinAxis = side.GetVector3XZ();
	SetModel(AParticleSystem::MESH_GUNSHELL); // so the model that CreateShell gets is never used
}

bool AShellParticles::Update(float deltaTime)
{
	TVector3 ground = m_vShellPosition;
	AParkManager::GetTerrain()->SafeGetHeight(ground);
	if (m_vShellPosition.y > ground.y)
		return false;
	if (GRAVITY > m_vVelocity.y)
		m_vVelocity.y = static_cast<float>(static_cast<double>(deltaTime) * static_cast<double>(GRAVITY) *
		                                       static_cast<double>(m_fWeight) +
		                                   static_cast<double>(m_vVelocity.y));
	m_vShellPosition.Add(m_vVelocity);
	m_fAngle += TURN;
	if (m_fAngle > Toshi::TMath::TWO_PI)
		m_fAngle = 0.0f;
	return true;
}

void AShellParticles::Render()
{
	AAnimatableObject* model = AParticleSystem::GetInstance()->GetAnimatableMesh(m_eMesh);
	if (model == nullptr)
		return;
	model->SetTranslateDirect(m_vShellPosition);
	model->SetQuatDirect(Toshi::TQuaternion(m_vSpinAxis, m_fAngle));
}

AShellParticles::MESH AShellParticles::GetMeshType()
{
	return m_eMesh;
}

void AShellParticles::SetEjectionForce(const float& force)
{
	m_fEjectionForce = force;
}

void AShellParticles::SetForceDir(const TVector3& direction)
{
	m_vForceDirection = direction;
}

void AShellParticles::SetModel(MESH mesh)
{
	m_eMesh = mesh;
}

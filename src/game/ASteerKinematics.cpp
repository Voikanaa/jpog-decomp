#include "game/ASteerKinematics.h"

#include "game/ASteer.h"
#include "game/ASteerTraits.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TVector3;

JPOG_DEFINE_ABSTRACT_CLASS(ASteerKinematics, TObject)
JPOG_DEFINE_CLASS(ASteerKinematicsSimple2D, ASteerKinematics)

const float ASteerKinematicsSimple2D::scm_fMaxDTime = 0.2f;
const float ASteerKinematicsSimple2D::scm_fDefaultSpeedRatio = 0.5f;

ASteerKinematics::ASteerKinematics() : m_pTraits(nullptr)
{
}

ASteerKinematics::~ASteerKinematics() = default;

bool ASteerKinematics::Serialise(ASaveData&)
{
	return true;
}

bool ASteerKinematics::Deserialise(ASaveData&, const ASteerTraits& traits)
{
	m_pTraits = &traits;
	return true;
}

bool ASteerKinematics::Create(ASteer& steer)
{
	m_pTraits = &steer.GetTraits();
	return true;
}

bool ASteerKinematics::Create(const TVector3&, const TVector3&, const ASteerTraits& traits, float)
{
	m_pTraits = &traits;
	return true;
}

const TVector3& ASteerKinematics::GetPosition()
{
	return TVector3::VEC_ZERO;
}

TVector3 ASteerKinematics::GetVelocity()
{
	return TVector3::VEC_ZERO;
}

const TVector3& ASteerKinematics::GetFacingDir()
{
	return TVector3::VEC_POSX;
}

const TVector3& ASteerKinematics::GetMovementDir()
{
	return TVector3::VEC_POSX;
}

float ASteerKinematics::GetSpeed()
{
	return 0.0f;
}

float ASteerKinematics::GetDesiredSpeed()
{
	return 0.0f;
}

float ASteerKinematics::GetAngularVelocity()
{
	return 0.0f;
}

const TVector3& ASteerKinematics::GetSeekTarget()
{
	return GetPosition();
}

bool ASteerKinematics::IsFacingAtDesiredFacing()
{
	return true;
}

void ASteerKinematics::ReconstructExactPosition(TVector3& position)
{
	position = GetPosition();
}

void ASteerKinematics::ReconstructExactFacing(TVector3& facing)
{
	facing = GetFacingDir();
}

void ASteerKinematics::Halt()
{
}

void ASteerKinematics::Update(float, AKinematicsObstructionArray*)
{
}

bool ASteerKinematics::Seek(const TVector3&)
{
	return true;
}

bool ASteerKinematics::SeekFacing(const TVector3&, const TVector3&, float, float)
{
	return true;
}

bool ASteerKinematics::SetPosition(const TVector3&)
{
	return false;
}

void ASteerKinematics::SetFacing(const TVector3&)
{
}

void ASteerKinematics::SetSpeed(float)
{
}

void ASteerKinematics::SetDesiredSpeed(float)
{
}

void ASteerKinematics::SetDesiredMovementDir(const TVector3&)
{
}

void ASteerKinematics::SetLockToGround(bool)
{
}

void ASteerKinematics::SetPinnedPosition(bool)
{
}

void ASteerKinematics::SetMaxTurnRate(float)
{
}

float ASteerKinematics::GetMaxTurnRate()
{
	return m_pTraits->m_fMaxTurnRate;
}

bool ASteerKinematics::SetSeekOffset(float)
{
	return false;
}

void ASteerKinematics::SetSeekConstant(const TVector3&)
{
}

void ASteerKinematics::CancelSeekConstant()
{
}

bool ASteerKinematics::IsSeekingConstant()
{
	return false;
}

const ASteerTraits& ASteerKinematics::GetTraits()
{
	return *m_pTraits;
}

float ASteerKinematics::GetSpeedRatio()
{
	return m_pTraits->m_fMaxSpeed > 0.0f ? GetSpeed() / m_pTraits->m_fMaxSpeed : 0.0f;
}

float ASteerKinematics::GetSpeedFromModifier(float modifier)
{
	return modifier * m_pTraits->m_fMaxSpeed;
}

void ASteerKinematics::SetFullSpeed()
{
	SetDesiredSpeed(m_pTraits->m_fMaxSpeed);
}

ASteerKinematicsSimple2D::ASteerKinematicsSimple2D()
    : m_fRemainingDistance(0.0f), m_fSpeed(0.0f), m_oPosition(TVector3::VEC_ZERO), m_oTarget(TVector3::VEC_ZERO)
{
}

ASteerKinematicsSimple2D::~ASteerKinematicsSimple2D() = default;

bool ASteerKinematicsSimple2D::Create(ASteer& steer)
{
	ASteerKinematics::Create(steer);
	ASteerKinematics* other = steer.GetSteerKinematics();
	if (other == nullptr)
	{
		m_fRemainingDistance = 0.0f;
		m_fSpeed = steer.GetSpeed();
		m_oPosition = m_oTarget = steer.ASteer::GetPosition();
	}
	else if (other->IsExactly(GetClass()))
	{
		const auto& simple = *static_cast<ASteerKinematicsSimple2D*>(other);
		m_fRemainingDistance = simple.m_fRemainingDistance;
		m_fSpeed = simple.m_fSpeed;
		m_oPosition = simple.m_oPosition;
		m_oTarget = simple.m_oTarget;
	}
	else
	{
		m_fSpeed = other->GetDesiredSpeed();
		m_oPosition = other->GetPosition();
		if (other->IsSeekingConstant())
		{
			SetSeekConstant(other->GetSeekTarget());
		}
		else
		{
			m_oTarget = m_oPosition;
			m_fRemainingDistance = 0.0f;
		}
	}
	return true;
}

bool ASteerKinematicsSimple2D::Create(const TVector3& position, const TVector3& facing, const ASteerTraits& traits,
                                      float speed)
{
	ASteerKinematics::Create(position, facing, traits, speed);
	m_fRemainingDistance = 0.0f;
	m_fSpeed = speed;
	m_oPosition = m_oTarget = position;
	return true;
}

const TVector3& ASteerKinematicsSimple2D::GetPosition()
{
	return m_oPosition;
}

TVector3 ASteerKinematicsSimple2D::GetVelocity()
{
	return TVector3::VEC_ZERO;
}

const TVector3& ASteerKinematicsSimple2D::GetFacingDir()
{
	return TVector3::VEC_POSX;
}

const TVector3& ASteerKinematicsSimple2D::GetMovementDir()
{
	return TVector3::VEC_POSX;
}

float ASteerKinematicsSimple2D::GetSpeed()
{
	return m_fSpeed;
}

float ASteerKinematicsSimple2D::GetDesiredSpeed()
{
	return m_fSpeed;
}

float ASteerKinematicsSimple2D::GetAngularVelocity()
{
	return 0.0f;
}

const TVector3& ASteerKinematicsSimple2D::GetSeekTarget()
{
	return m_oTarget;
}

void ASteerKinematicsSimple2D::ReconstructExactPosition(TVector3& position)
{
	position = m_oPosition - m_oTarget;
	position.Normalise();
	position.Multiply(m_fRemainingDistance);
	position.Add(m_oTarget);
}

void ASteerKinematicsSimple2D::ReconstructExactFacing(TVector3& facing)
{
	facing = m_oTarget - m_oPosition;
	facing.Normalise();
}

void ASteerKinematicsSimple2D::Halt()
{
}

void ASteerKinematicsSimple2D::Update(float time, AKinematicsObstructionArray*)
{
	if (!(m_fRemainingDistance > 0.0f))
		return;
	m_fRemainingDistance -= m_fSpeed * time;
	if (m_fRemainingDistance <= 0.0f)
		m_oPosition = m_oTarget;
}

bool ASteerKinematicsSimple2D::Seek(const TVector3& target)
{
	m_oTarget = target;
	m_oPosition = target;
	return true;
}

bool ASteerKinematicsSimple2D::SeekFacing(const TVector3& target, const TVector3&, float, float)
{
	return Seek(target);
}

bool ASteerKinematicsSimple2D::SetPosition(const TVector3& position)
{
	m_oPosition = position;
	m_oTarget = position;
	m_fRemainingDistance = 0.0f;
	return true;
}

void ASteerKinematicsSimple2D::SetFacing(const TVector3&)
{
}

void ASteerKinematicsSimple2D::SetSpeed(float speed)
{
	m_fSpeed = speed;
}

void ASteerKinematicsSimple2D::SetDesiredSpeed(float speed)
{
	m_fSpeed = speed;
}

void ASteerKinematicsSimple2D::SetDesiredMovementDir(const TVector3&)
{
}

void ASteerKinematicsSimple2D::SetSeekConstant(const TVector3& target)
{
	m_oTarget = target;
	m_fRemainingDistance = (m_oTarget - m_oPosition).Magnitude();
}

void ASteerKinematicsSimple2D::CancelSeekConstant()
{
	m_fRemainingDistance = 0.0f;
}

bool ASteerKinematicsSimple2D::IsSeekingConstant()
{
	return m_fRemainingDistance > 0.0f;
}

ASteerFacing* ASteerKinematicsSimple2D::GetFacing()
{
	return nullptr;
}

void ASteerKinematicsSimple2D::ProcessMovementToTarget(float)
{
}

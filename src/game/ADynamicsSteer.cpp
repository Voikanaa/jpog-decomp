#include "game/ADynamicsSteer.h"

#include "game/AUnit.h"
#include "game/ParkState.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TQuaternion;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(ADynamicsSteer, ASteer)

namespace
{

constexpr float MIN_SPEED_SQ = 0.01f;
constexpr float RATIO = 0.3f;
constexpr float RATIO_RANDOM = 0.3f;
constexpr float BOUNCE_FACTOR = 0.3f; // its random part is 0 in the original

} // namespace

ADynamicsSteer::ADynamicsSteer() : m_bSwitchesAtRest(false), m_vOffset(TVector3::VEC_ZERO)
{
}

ADynamicsSteer::~ADynamicsSteer() = default;

void ADynamicsSteer::SetPosition(TVector3& position)
{
	m_oDynamics.SetCurrentPosition(position);
}

void ADynamicsSteer::GetPosition(TVector3& position)
{
	TVector3 offset;
	TQuaternion::RotateVector(offset, m_oDynamics.CurrentOrientation(), m_vOffset);
	position = m_oDynamics.CurrentPosition();
	position.Subtract(offset);
}

TVector3 ADynamicsSteer::GetPosition()
{
	TVector3 position;
	GetPosition(position);
	return position;
}

void ADynamicsSteer::GetFacingDir(TVector3& direction)
{
	direction = TVector3::VEC_POSX;
}

TVector3 ADynamicsSteer::GetFacingDir()
{
	return TVector3::VEC_POSX;
}

float ADynamicsSteer::GetSpeed()
{
	return 0.0f;
}

float ADynamicsSteer::GetSpeedRatio()
{
	return 0.0f;
}

float ADynamicsSteer::GetAngularVelocity()
{
	return 0.0f;
}

bool ADynamicsSteer::HasQuaternionOrientation()
{
	return true;
}

void ADynamicsSteer::GetOrientation(TQuaternion& orientation)
{
	orientation = m_oDynamics.CurrentOrientation();
}

void ADynamicsSteer::SetVelocity(const TVector3& velocity)
{
	if (velocity.MagnitudeSq() > MIN_SPEED_SQ)
		m_oDynamics.StartTumbleEffect(velocity);
}

void ADynamicsSteer::SetFacingDir(TVector3&)
{
}

void ADynamicsSteer::SetPositionOffset(const TVector3& offset)
{
	m_vOffset = offset;
}

bool ADynamicsSteer::Imp_Update(float time)
{
	if (m_bSwitchesAtRest && IsAtRest())
		GetParentUnit().SwitchToDefaultSteering(); // deletes this
	else
		m_oDynamics.OnUpdate(time);
	return true;
}

bool ADynamicsSteer::Imp_Create(ASteer& other, int)
{
	m_oDynamics.SetCurrentPosition(other.GetPosition());
	m_oDynamics.UseIntegration_Euler();
	SetRandomRatios();
	return true;
}

bool ADynamicsSteer::Imp_Create(const ASteerTraits&, const TVector3& position, int)
{
	m_oDynamics.SetCurrentPosition(position);
	m_oDynamics.UseIntegration_Euler();
	SetRandomRatios();
	return true;
}

void ADynamicsSteer::SetRandomRatios()
{
	Toshi::TRandom& random = jpog::GetGameRandom();
	SetRollSpeedRatio(random.GetFloat() * RATIO_RANDOM + RATIO);
	SetYawSpeedRatio(random.GetFloat() * RATIO_RANDOM + RATIO);
	random.GetFloat(); // for the bounce factor
	SetBounceFactor(BOUNCE_FACTOR);
}

bool ADynamicsSteer::IsAtRest()
{
	return m_oDynamics.IsAtRest();
}

void ADynamicsSteer::SetFriction(float friction)
{
	m_oDynamics.SetFriction(friction);
}

void ADynamicsSteer::SetBounceFactor(float factor)
{
	m_oDynamics.SetBounceFactor(factor);
}

void ADynamicsSteer::SetYawSpeedRatio(float ratio)
{
	m_oDynamics.SetYawSpeedToVelocityRatio(ratio);
}

void ADynamicsSteer::SetRollSpeedRatio(float ratio)
{
	m_oDynamics.SetRollSpeedToVelocityRatio(ratio);
}

void ADynamicsSteer::SetYawSpeedBase(float speed)
{
	m_oDynamics.SetYawSpeedBase(speed);
}

void ADynamicsSteer::SetRollSpeedBase(float speed)
{
	m_oDynamics.SetRollSpeedBase(speed);
}

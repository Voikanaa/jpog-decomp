#include "game/ADynamics.h"

#include "game/AParkManager.h"
#include "game/AParticleSystem.h"
#include "game/ASaveData.h"
#include "game/ASplashParticles.h"
#include "game/AUnitManager.h"
#include "game/UnitLink.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"
#include "toshi/terrain/THeightField.h"

#include <cmath>

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TQuaternion;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(ADynamics, TObject)

float ADynamics::m_fMinimumIntegrationTime = 0.02f;
float ADynamics::m_fVelocityThreshold = 0.07f;
const float ADynamics::ms_cfAtRestTolerance = 1.0f;

namespace
{

constexpr float GRAVITY = 9.8f;
constexpr float CONTACT_DISTANCE = 0.2f; // this close to the ground it rolls
constexpr float DUST_SPEED = 2.0f;
constexpr int MAX_TRIES = 10;

// Back to the other end once it leaves the circle.
void WrapAngle(float& angle)
{
	if (!(angle >= 0.0f))
		angle = TMath::TWO_PI;
	else if (angle > TMath::TWO_PI)
		angle = 0.0f;
}

} // namespace

ADynamics::ADynamics()
    : m_uiFlags(0), m_eEffectState(EFFECT_NONE), m_vVelocity(TVector3::VEC_ZERO), m_fYaw(0.0f), m_fRoll(0.0f),
      m_qOrientation(TQuaternion::IDENTITY), m_vPosition(TVector3::VEC_ZERO),
      m_vNextPosition(TVector3::VEC_ZERO), // undefined in the original
      m_fRadius(0.0f), m_fBounceFactor(0.0f), m_fSpeedKept(0.7f), m_fRollSpeedBase(0.0f), m_fYawSpeedBase(0.0f),
      m_fRollSpeedRatio(0.0f), m_fYawSpeedRatio(0.0f), m_bIsAtRest(false)
{
}

ADynamics::~ADynamics() = default;

void ADynamics::Initialise()
{
}

// The speed bases aren't saved.
bool ADynamics::Serialise(ASaveData& data)
{
	AUnitManager::GetUnitManager()->SerialiseUnitProxy(data, m_pUnit);
	data.PutValue("Flags", m_uiFlags);
	data.PutValue("EffectState", m_eEffectState);
	data.PutValue("Velocity", m_vVelocity);
	data.PutValue("Yaw", m_fYaw);
	data.PutValue("Roll", m_fRoll);
	data.PutValue("Orientation", m_qOrientation);
	data.PutValue("Pos", m_vPosition);
	data.PutValue("NextPos", m_vNextPosition);
	data.PutValue("Radius", m_fRadius);
	data.PutValue("BounceFactor", m_fBounceFactor);
	data.PutValue("Friction", m_fSpeedKept);
	data.PutValue("RollSpeedToVelocityRatio", m_fRollSpeedRatio);
	data.PutValue("YawSpeedToVelocityRatio", m_fYawSpeedRatio);
	data.PutValue("AtRest", m_bIsAtRest);
	return true;
}

bool ADynamics::Deserialise(ASaveData& data)
{
	AUnitManager::GetUnitManager()->DeserialiseUnitProxy(data, m_pUnit);
	data.GetValue("Flags", m_uiFlags);
	data.GetValue("EffectState", m_eEffectState);
	data.GetValue("Velocity", m_vVelocity);
	data.GetValue("Yaw", m_fYaw);
	data.GetValue("Roll", m_fRoll);
	data.GetValue("Orientation", m_qOrientation);
	data.GetValue("Pos", m_vPosition);
	data.GetValue("NextPos", m_vNextPosition);
	data.GetValue("Radius", m_fRadius);
	data.GetValue("BounceFactor", m_fBounceFactor);
	data.GetValue("Friction", m_fSpeedKept);
	data.GetValue("RollSpeedToVelocityRatio", m_fRollSpeedRatio);
	data.GetValue("YawSpeedToVelocityRatio", m_fYawSpeedRatio);
	data.GetValue("AtRest", m_bIsAtRest);
	return true;
}

// Halves the step until it doesn't end in the ground.
bool ADynamics::OnUpdate(float deltaTime)
{
	if (m_eEffectState != EFFECT_TUMBLE)
		return false;
	bool isLastTry = false;
	bool isAtRest = false;
	float step = deltaTime;
	UpdateTumbleEffect_Integrate(step);
	for (int tries = 0; !UpdateTumbleEffect(step, isAtRest, isLastTry); ++tries)
	{
		step *= 0.5f;
		UpdateTumbleEffect_Integrate(step);
		if (tries > MAX_TRIES || step <= m_fMinimumIntegrationTime)
			isLastTry = true;
	}
	return isAtRest;
}

bool ADynamics::UpdateTumbleEffect(float deltaTime, bool& isAtRest, bool& isLastTry)
{
	isAtRest = false;
	const Toshi::THeightField& field = *AParkManager::GetTerrain()->GetHeightField();
	const TVector3& next = m_vNextPosition;
	const bool isOnMap = next.x > 0.0f && next.z > 0.0f && next.x < static_cast<float>(field.GetFieldSizeX()) &&
	                     next.z < static_cast<float>(field.GetFieldSizeZ());
	if (!isOnMap)
	{
		isAtRest = true;
		m_bIsAtRest = true;
		return true;
	}
	const TVector3 ground(next.x, -field.GetHeight(next.x, next.z), next.z);
	if (!(std::fabs(m_vVelocity.x) > m_fVelocityThreshold) && !(std::fabs(m_vVelocity.z) > m_fVelocityThreshold))
	{
		isAtRest = true;
		m_bIsAtRest = true;
		return true;
	}
	const float bottom = next.y + m_fRadius;
	if (bottom > ground.y && !isLastTry)
		return false;

	TVector3 besideX = ground + TVector3::VEC_POSX;
	TVector3 besideZ = ground + TVector3::VEC_POSZ;
	besideX.y = -field.GetHeight(besideX.x, besideX.z);
	besideZ.y = -field.GetHeight(besideZ.x, besideZ.z);
	TVector3 normal;
	normal.CrossProduct(ground - besideX, ground - besideZ);
	normal.Normalise();

	if (bottom > ground.y - CONTACT_DISTANCE)
	{
		if (TVector3::DotProduct(normal, m_vVelocity) < 0.0f)
		{
			if (std::fabs(m_vVelocity.y) > DUST_SPEED && (m_uiFlags & FLAG_DUST) != 0)
				Effect_EmitDust(m_vNextPosition);
			m_vVelocity.Add(normal * ((m_fBounceFactor + 1.0f) * m_vVelocity.y));
		}
		m_vVelocity.x *= m_fSpeedKept;
		m_vVelocity.z *= m_fSpeedKept;
	}
	else
		m_vVelocity.y += GRAVITY * deltaTime;

	m_fRoll += (m_vVelocity.x * m_fRollSpeedRatio + m_fRollSpeedBase) * deltaTime;
	m_fYaw += (m_fRollSpeedBase + m_vVelocity.z * m_fYawSpeedRatio) * deltaTime;
	WrapAngle(m_fRoll);
	WrapAngle(m_fYaw);
	TVector3 side;
	side.CrossProduct(m_vVelocity, normal);
	side.Normalise();
	TVector3 forwards = m_vVelocity;
	forwards.Normalise();
	m_qOrientation.RotateAroundAxis(forwards, m_fYaw);
	m_qOrientation.RotateAroundAxis(side, m_fRoll);
	m_vPosition = m_vNextPosition;
	return true;
}

bool ADynamics::UpdateTumbleEffect_Integrate(float deltaTime)
{
	if ((m_uiFlags & FLAG_EULER) != 0)
		m_vNextPosition = m_vPosition + m_vVelocity * deltaTime;
	return true;
}

void ADynamics::Effect_EmitDust(const TVector3& position)
{
	const AAnimParticleLibrary::AAnimParticleSetting* setting = jpog::FindParticleSetting("Small_Impact");
	if (setting == nullptr)
		return;
	ASplashParticles* dust = jpog::CreateSplash(position, TVector3::VEC_NEGY, *setting, 0.0f);
	if (dust == nullptr)
		return;
	dust->SetSetting(*setting);
	dust->SetMaterial(AParticleSystem::MATERIAL_SMOKE);
}

void ADynamics::StartTumbleEffect(const TVector3& velocity)
{
	m_vVelocity = velocity;
	m_eEffectState = EFFECT_TUMBLE;
}

void ADynamics::TumbleEffect_EmitDust(bool isOn)
{
	if (isOn)
		m_uiFlags |= FLAG_DUST;
	else
		m_uiFlags &= ~FLAG_DUST;
}

void ADynamics::UseIntegration_Euler()
{
	m_uiFlags = (m_uiFlags & ~FLAG_RUNGE_KUTTA) | FLAG_EULER;
}

void ADynamics::UseIntegration_RungeKutter()
{
	m_uiFlags = (m_uiFlags & ~FLAG_EULER) | FLAG_RUNGE_KUTTA;
}

void ADynamics::SetCurrentPosition(const TVector3& position)
{
	m_vPosition = position;
}

void ADynamics::SetCurrentOrientation(const TQuaternion& orientation)
{
	m_qOrientation = orientation;
}

void ADynamics::SetCurrentVelocity(const TVector3& velocity)
{
	m_vVelocity = velocity;
}

void ADynamics::SetEuler(const float& yaw, const float& roll)
{
	m_fYaw = yaw;
	m_fRoll = roll;
}

void ADynamics::SetFriction(const float& friction)
{
	m_fSpeedKept = 1.0f - friction;
}

void ADynamics::SetCollisionRadius(const float& radius)
{
	m_fRadius = radius;
}

void ADynamics::SetBounceFactor(const float& factor)
{
	m_fBounceFactor = factor;
}

void ADynamics::SetYawSpeedBase(const float& speed)
{
	m_fYawSpeedBase = speed;
}

void ADynamics::SetYawSpeedToVelocityRatio(const float& ratio)
{
	m_fYawSpeedRatio = ratio;
}

void ADynamics::SetRollSpeedBase(const float& speed)
{
	m_fRollSpeedBase = speed;
}

void ADynamics::SetRollSpeedToVelocityRatio(const float& ratio)
{
	m_fRollSpeedRatio = ratio;
}

const TVector3& ADynamics::CurrentPosition()
{
	return m_vPosition;
}

const TQuaternion& ADynamics::CurrentOrientation()
{
	return m_qOrientation;
}

bool ADynamics::IsAtRest()
{
	return m_bIsAtRest;
}

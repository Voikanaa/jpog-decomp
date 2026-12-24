#include "game/ASteerKinematics2D.h"

#include "game/AKinematicsObstruction.h"
#include "game/ASaveData.h"
#include "game/ASteer.h"
#include "game/ASteerTraits.h"
#include "game/Ground.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <cmath>

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(ASteerKinematics2D, ASteerKinematics)

const float ASteerKinematics2D::scm_fConsistantTimeDelta = 1.0f / 30.0f;
const float ASteerKinematics2D::scm_fSplitTimeDelta = 0.01f;
const float ASteerKinematics2D::scm_fMinTimeDelta = 0.0001f;
const float ASteerKinematics2D::scm_fSeekConstantMovementThreshold = 0.99f;

ASteerKinematics2D::ASteerKinematics2D()
    : m_oFacing(TVector3::VEC_POSX), m_fSpeed(0.0f), m_fDesiredSpeed(0.0f), m_fRemainingDelta(0.0f),
      m_uiFlags(FLAG_LOCKTOGROUND), m_fSeekOffset(0.0f), m_oSeekTarget(TVector3::VEC_ZERO)
{
}

ASteerKinematics2D::~ASteerKinematics2D() = default;

bool ASteerKinematics2D::Serialise(ASaveData& data)
{
	ASteerKinematics::Serialise(data);
	data.PutValue("Position", m_oPosition);
	data.PutValue("Facing", m_oFacing);
	data.PutValue("Speed", m_fSpeed);
	data.PutValue("DesiredSpeed", m_fDesiredSpeed);
	data.PutValue("DesiredFacing", m_oDesiredFacing);
	data.PutValue("RemainingDelta", m_fRemainingDelta);
	data.PutValue("Flags", m_uiFlags);
	data.PutValue("SeekOffset", m_fSeekOffset);
	data.PutValue("SeekTarget", m_oSeekTarget);
	return true;
}

bool ASteerKinematics2D::Deserialise(ASaveData& data, const ASteerTraits& steerTraits)
{
	ASteerKinematics::Deserialise(data, steerTraits);
	data.GetValue("Position", m_oPosition);
	data.GetValue("Facing", m_oFacing);
	data.GetValue("Speed", m_fSpeed);
	data.GetValue("DesiredSpeed", m_fDesiredSpeed);
	data.GetValue("DesiredFacing", m_oDesiredFacing);
	data.GetValue("RemainingDelta", m_fRemainingDelta);
	data.GetValue("Flags", m_uiFlags);
	data.GetValue("SeekOffset", m_fSeekOffset);
	data.GetValue("SeekTarget", m_oSeekTarget);
	return true;
}

bool ASteerKinematics2D::Create(const TVector3& position, const TVector3& facing, const ASteerTraits& traits,
                                float speed)
{
	ASteerKinematics::Create(position, facing, traits, speed);
	m_oFacing = facing;
	m_oDesiredFacing = facing;
	m_oPosition = position;
	m_fSpeed = speed;
	m_fDesiredSpeed = speed;
	m_fRemainingDelta = 0.0f;
	m_uiFlags = FLAG_LOCKTOGROUND;
	m_fSeekOffset = 0.0f;
	m_oSeekTarget = position;
	return true;
}

bool ASteerKinematics2D::Create(ASteer& steer)
{
	ASteerKinematics::Create(steer);
	ASteerKinematics* kinematics = steer.GetSteerKinematics();
	if (kinematics == nullptr)
	{
		m_oFacing = steer.GetFacingDir();
		m_oDesiredFacing = steer.GetFacingDir();
		m_oPosition = steer.GetPosition();
		m_fSpeed = steer.GetSpeed();
		m_fDesiredSpeed = steer.GetSpeed();
		m_fRemainingDelta = 0.0f;
		m_uiFlags = FLAG_LOCKTOGROUND;
		m_fSeekOffset = 0.0f;
		m_oSeekTarget = m_oPosition;
	}
	else if (kinematics->GetClass().IsExactly(GetClass()))
	{
		const auto& other = static_cast<const ASteerKinematics2D&>(*kinematics);
		m_oFacing = other.m_oFacing;
		m_oDesiredFacing = other.m_oDesiredFacing;
		m_oPosition = other.m_oPosition;
		m_fSpeed = other.m_fSpeed;
		m_fDesiredSpeed = other.m_fDesiredSpeed;
		m_fRemainingDelta = other.m_fRemainingDelta;
		m_uiFlags = other.m_uiFlags;
		m_fSeekOffset = other.m_fSeekOffset;
		m_oSeekTarget = other.m_oSeekTarget;
	}
	else
	{
		kinematics->ReconstructExactFacing(m_oFacing);
		m_oDesiredFacing = m_oFacing;
		kinematics->ReconstructExactPosition(m_oPosition);
		m_fSpeed = kinematics->GetSpeed();
		m_fDesiredSpeed = kinematics->GetDesiredSpeed();
		m_fRemainingDelta = 0.0f;
		m_fSeekOffset = 0.0f;
		m_oSeekTarget = kinematics->GetSeekTarget();
		m_uiFlags = FLAG_LOCKTOGROUND;
		if (kinematics->IsSeekingConstant())
			m_uiFlags |= FLAG_SEEKCONSTANT;
	}
	return true;
}

const TVector3& ASteerKinematics2D::GetPosition()
{
	return m_oPosition;
}

TVector3 ASteerKinematics2D::GetVelocity()
{
	return m_oFacing * m_fSpeed;
}

const TVector3& ASteerKinematics2D::GetFacingDir()
{
	return m_oFacing;
}

const TVector3& ASteerKinematics2D::GetMovementDir()
{
	return m_oFacing;
}

float ASteerKinematics2D::GetSpeed()
{
	return m_fSpeed;
}

float ASteerKinematics2D::GetDesiredSpeed()
{
	return m_fDesiredSpeed;
}

float ASteerKinematics2D::GetAngularVelocity()
{
	return 0.0f;
}

const TVector3& ASteerKinematics2D::GetSeekTarget()
{
	return m_oSeekTarget;
}

bool ASteerKinematics2D::IsFacingAtDesiredFacing()
{
	return m_oDesiredFacing.DotProduct(m_oFacing) > 0.95f;
}

void ASteerKinematics2D::Halt()
{
	m_fSpeed = 0.0f;
}

void ASteerKinematics2D::Update(float time, AKinematicsObstructionArray* obstructions)
{
	const TVector3 oldPosition = m_oPosition;
	if ((m_uiFlags & FLAG_PINNED) != 0)
	{
		if ((m_uiFlags & FLAG_LOCKTOGROUND) != 0)
			jpog::PutOnGround(m_oPosition);
		return;
	}

	const ASteerTraits& traits = GetTraits();
	if ((m_uiFlags & FLAG_SEEKCONSTANT) != 0)
	{
		const TVector3 difference = m_oSeekTarget - m_oPosition;
		TVector3 direction(difference.x, 0.0f, difference.z);
		const float distanceSquared = direction.MagnitudeSq();
		if (distanceSquared < traits.m_fGoalToleranceSquared)
		{
			m_uiFlags &= ~FLAG_SEEKCONSTANT;
		}
		else
		{
			direction.Divide(std::sqrt(distanceSquared));
			m_oDesiredFacing = direction;
		}
	}

	// Moves in steps of a 30th of a second.
	m_fRemainingDelta += time;
	for (;;)
	{
		float remaining = m_fRemainingDelta;
		float step = scm_fConsistantTimeDelta;
		if (remaining > scm_fConsistantTimeDelta && remaining < scm_fSplitTimeDelta + scm_fConsistantTimeDelta)
			step = remaining * 0.5f;
		else if (remaining < scm_fConsistantTimeDelta)
			step = remaining;
		if (step < scm_fMinTimeDelta)
		{
			m_fRemainingDelta = 0.0f;
			break;
		}
		m_fRemainingDelta = remaining - step;

		if (!m_oFacing.IsEqual(m_oDesiredFacing))
		{
			const float angle = step * traits.m_fMaxTurnRate;
			const float cosine = static_cast<float>(std::cos(static_cast<double>(angle)));
			if (m_oFacing.x * m_oDesiredFacing.x + m_oFacing.z * m_oDesiredFacing.z >= cosine)
			{
				m_oFacing = m_oDesiredFacing;
			}
			else
			{
				float sine = static_cast<float>(std::sin(static_cast<double>(angle)));
				if (m_oFacing.x * m_oDesiredFacing.z - m_oFacing.z * m_oDesiredFacing.x < 0.0f)
					sine = -sine;
				const float x = cosine * m_oFacing.x - sine * m_oFacing.z;
				m_oFacing.z = sine * m_oFacing.x + m_oFacing.z * cosine;
				m_oFacing.x = x;
			}
		}

		// The original speeds up and slows down at the same rate.
		const float change = traits.m_fMaxForce / traits.m_fMass * step;
		if (m_fDesiredSpeed > m_fSpeed)
			m_fSpeed = std::min(m_fSpeed + change, m_fDesiredSpeed);
		else
			m_fSpeed = std::max(m_fSpeed - change, m_fDesiredSpeed);
		const float distance = m_fSpeed * step;
		m_oPosition.x += m_oFacing.x * distance;
		m_oPosition.z += m_oFacing.z * distance;
	}

	const float lengthSquared = m_oFacing.x * m_oFacing.x + m_oFacing.z * m_oFacing.z;
	if (lengthSquared > 1.05f)
	{
		const float scale = 1.0f / std::sqrt(lengthSquared);
		m_oFacing.x *= scale;
		m_oFacing.z *= scale;
	}
	if ((m_uiFlags & FLAG_LOCKTOGROUND) != 0)
		m_oPosition.y = -jpog::GetGroundHeight(m_oPosition.x, m_oPosition.z);
	if (obstructions != nullptr)
		obstructions->AffectUnit(oldPosition, m_oPosition, m_oFacing);
}

bool ASteerKinematics2D::Seek(const TVector3& target)
{
	const TVector3 difference = target - m_oPosition;
	TVector3 direction(difference.x, 0.0f, difference.z);
	const float distanceSquared = direction.MagnitudeSq();
	if (distanceSquared < m_fSeekOffset * m_fSeekOffset + GetTraits().m_fGoalToleranceSquared)
		return true;
	direction.Divide(std::sqrt(distanceSquared));
	m_oDesiredFacing = direction;
	return false;
}

bool ASteerKinematics2D::SeekFacing(const TVector3& target, const TVector3&, float toleranceSquared,
                                    float minimumSquared)
{
	const TVector3 difference = target - m_oPosition;
	TVector3 direction(difference.x, 0.0f, difference.z);
	const float distanceSquared = direction.MagnitudeSq();
	if (minimumSquared <= distanceSquared)
	{
		direction.Divide(std::sqrt(distanceSquared));
		m_oDesiredFacing = direction;
	}
	return distanceSquared <= toleranceSquared;
}

bool ASteerKinematics2D::SetPosition(const TVector3& position)
{
	m_oPosition = position;
	return true;
}

void ASteerKinematics2D::SetFacing(const TVector3& facing)
{
	m_oFacing = facing;
	m_oDesiredFacing = facing;
}

void ASteerKinematics2D::SetSpeed(float speed)
{
	m_fSpeed = speed;
	m_fDesiredSpeed = speed;
}

void ASteerKinematics2D::SetDesiredSpeed(float desiredSpeed)
{
	m_fDesiredSpeed = desiredSpeed;
}

void ASteerKinematics2D::SetDesiredMovementDir(const TVector3& desiredMovementDir)
{
	m_oDesiredFacing = desiredMovementDir;
}

void ASteerKinematics2D::SetLockToGround(bool isLocked)
{
	if (isLocked)
		m_uiFlags |= FLAG_LOCKTOGROUND;
	else
		m_uiFlags &= ~FLAG_LOCKTOGROUND;
}

void ASteerKinematics2D::SetPinnedPosition(bool isPinned)
{
	if (isPinned)
		m_uiFlags |= FLAG_PINNED;
	else
		m_uiFlags &= ~FLAG_PINNED;
}

bool ASteerKinematics2D::SetSeekOffset(float seekOffset)
{
	m_fSeekOffset = seekOffset;
	return true;
}

void ASteerKinematics2D::SetSeekConstant(const TVector3& target)
{
	const TVector3 difference = target - m_oPosition;
	TVector3 direction(difference.x, 0.0f, difference.z);
	if (std::fabs(m_fSeekOffset) > 0.0001f && m_fSeekOffset * 2.0f * m_fSeekOffset < direction.MagnitudeSq())
	{
		TVector3 side;
		side.CrossProduct(direction, TVector3::VEC_POSY);
		side.Normalise();
		side.Multiply(m_fSeekOffset);
		direction.Add(side);
		m_oSeekTarget = m_oPosition + direction;
	}
	else
	{
		m_oSeekTarget = target;
	}
	direction.Normalise();
	m_oDesiredFacing = direction;
	m_uiFlags |= FLAG_SEEKCONSTANT;
}

void ASteerKinematics2D::CancelSeekConstant()
{
	m_uiFlags &= ~FLAG_SEEKCONSTANT;
}

bool ASteerKinematics2D::IsSeekingConstant()
{
	return (m_uiFlags & FLAG_SEEKCONSTANT) != 0;
}

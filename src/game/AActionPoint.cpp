#include "game/AActionPoint.h"

using Toshi::TQuaternion;
using Toshi::TVector3;

namespace
{

unsigned int ActionBit(OBJECT_ANIM_STATES action)
{
	return 1U << (static_cast<unsigned int>(action) & 31);
}

} // namespace

AActionPoint::AActionPoint(float maxApproachAngle, const TVector3& relativePos, const TQuaternion& approach)
    : m_uiActions(0), m_fMaxApproachAngle(maxApproachAngle), m_oRelativePos(relativePos), m_oApproach(approach)
{
}

AActionPoint::AActionPoint(const AActionPoint& other)
    : TNode(), m_uiActions(other.m_uiActions), m_fMaxApproachAngle(other.m_fMaxApproachAngle),
      m_oRelativePos(other.m_oRelativePos), m_oApproach(other.m_oApproach)
{
}

AActionPoint& AActionPoint::operator=(const AActionPoint& other)
{
	m_uiActions = other.m_uiActions;
	m_fMaxApproachAngle = other.m_fMaxApproachAngle;
	m_oRelativePos = other.m_oRelativePos;
	m_oApproach = other.m_oApproach;
	return *this;
}

AActionPoint::~AActionPoint() = default;

void AActionPoint::SetAction(OBJECT_ANIM_STATES action, bool valid)
{
	if (valid)
		m_uiActions |= ActionBit(action);
}

bool AActionPoint::IsActionValid(OBJECT_ANIM_STATES action) const
{
	return (m_uiActions & ActionBit(action)) != 0;
}

float AActionPoint::GetMaxApproachAngle() const
{
	return m_fMaxApproachAngle;
}

void AActionPoint::GetApproachDirection(TVector3& direction) const
{
	TQuaternion::RotateVector(direction, m_oApproach, TQuaternion::VEC3_ZERO_ROTATION);
}

const TVector3& AActionPoint::GetRelativePos() const
{
	return m_oRelativePos;
}

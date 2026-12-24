#include "game/ASteerKinematicsBuilding.h"

using Toshi::TVector3;

void ASteerKinematicsBuilding::Imp_SetLockToGround(bool lockToGround)
{
	m_bLockToGround = lockToGround;
}

float ASteerKinematicsBuilding::Imp_GetAngularVelocity() const
{
	return 0.0f;
}

ASteerFacing* ASteerKinematicsBuilding::Imp_GetFacing()
{
	return nullptr;
}

const TVector3& ASteerKinematicsBuilding::Imp_GetPosition() const
{
	return m_oPosition;
}

float ASteerKinematicsBuilding::Imp_GetSpeed() const
{
	return m_fSpeed;
}
